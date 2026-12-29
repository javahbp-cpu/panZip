#pragma once
namespace nativeRead {
constexpr U maxDecodedBytes=32ull<<30;
struct AsarQuota{
 U entries=0,pathUnits=0,bytes=0;
 void add(U units,U size){
  check(entries<200000,L"ASAR 条目超过 20 万。");
  check(units<=(16ull<<20)-pathUnits,L"ASAR 完整路径总长超过 16 Mi 个 UTF-16 单元。");
  check(size<=maxDecodedBytes,L"ASAR 单文件超过 32 GiB。");
  check(size<=maxDecodedBytes-bytes,L"ASAR 累计解压大小超过 32 GiB。");
  ++entries;pathUnits+=units;bytes+=size;
 }
};
}

#ifndef PANZIP_ASAR_QUOTA_ONLY
#include <charconv>
#include <brotli/decode.h>
#include <lz4frame.h>
#include <yyjson.h>

namespace nativeRead {
// ASAR 在原文件中按范围读取。流式格式只缓存解码数据，不再构造中间 ZIP。
U number(yyjson_val* v){
 if(yyjson_is_uint(v))return yyjson_get_uint(v);
 check(yyjson_is_str(v),L"ASAR 缺少数值字段。");
 const char* s=yyjson_get_str(v);auto end=s+yyjson_get_len(v);U n=0;
 auto result=from_chars(s,end,n);
 check(result.ec==errc{}&&result.ptr==end,L"ASAR 数值无效。");return n;
}
S member(string_view text,bool encoded=false){
 check(!text.empty()&&text.size()<1024,L"无效归档名称。");
 // UU / XX 没有编码标志。先按 ZIP 的规则识别 UTF-8 和 GBK，再兼容旧的 Latin-1 名称。
 S name=encoded?zipDirectory::fileName(text,false,{}):decode(string(text));
 if(encoded&&name.empty())name=decode(string(text),28591);
 // GBK 双字节字符的尾字节可能是 0x5c，必须解码后再检查分隔符。
 check(name.find(L'\\')==S::npos&&safePath(name),L"不安全的归档路径。");return name;
}
void parseAsar(Archive& a,ifstream& in){
 uint32_t h[4]={};in.read((char*)h,sizeof(h));
 check(in&&h[0]==4&&h[3]>=2&&h[3]<=(32u<<20)&&h[1]>=h[3]+8&&h[2]==h[1]-4&&U(h[1])+8<=a.diskSize,L"ASAR 文件头损坏。");
 const U base=8ull+h[1];
 string data(h[3],0);in.read(data.data(),data.size());check(bool(in),L"ASAR 目录不完整。");
 unique_ptr<yyjson_doc,decltype(&yyjson_doc_free)> doc(yyjson_read(data.data(),data.size(),0),yyjson_doc_free);
 check(doc!=nullptr,L"ASAR 目录解析失败。");
 set<S> names;AsarQuota quota;
 function<void(yyjson_val*,S,int)> visit=[&](yyjson_val* files,S prefix,int depth){
  check(depth<=100&&yyjson_is_obj(files),L"ASAR 目录无效或过深。");
  yyjson_val *k,*v;size_t i,maxCount;
  yyjson_obj_foreach(files,i,maxCount,k,v){
   checkpoint();
   check(yyjson_is_obj(v)&&!yyjson_obj_get(v,"link")&&!yyjson_is_true(yyjson_obj_get(v,"unpacked")),L"不支持外置文件或符号链接。");
   Entry e;e.name=prefix+member({yyjson_get_str(k),yyjson_get_len(k)});e.method=L"ASAR";
   check(e.name.size()<=30000,L"ASAR 路径重复或过长。");
   auto children=yyjson_obj_get(v,"files");
   e.dir=children!=nullptr;
   if(!e.dir)e.size=e.packed=number(yyjson_obj_get(v,"size"));
   // Windows 的完整路径按 UTF-16 单元计数。共享数据范围的文件也逐项累计大小。
   quota.add(e.name.size(),e.size);
   check(names.insert(lower(e.name)).second,L"ASAR 路径重复或过长。");
   if(children){
    a.files.push_back(e);visit(children,e.name+L"\\",depth+1);
   }else{
    auto offset=yyjson_obj_get(v,"offset");
    U off=!e.size&&!offset?0:number(offset);
    check(off<=a.diskSize-base&&e.size<=a.diskSize-base-off&&e.size<=UINT64_MAX-a.bytes,L"ASAR 内容越界。");
    e.offset=base+off;a.bytes=quota.bytes;a.files.push_back(std::move(e));
   }
  }
 };
 visit(yyjson_obj_get(yyjson_doc_get_root(doc.get()),"files"),L"",0);
}
struct Sink{
 Archive& a;ofstream out;Handle cache;U limit=maxDecodedBytes,refresh=0;
 Sink(Archive& archive,const P& root):a(archive){
  a.tarFile=root/L"stream.bin";
  cache.h=CreateFileW(a.tarFile.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
  check(cache.h!=INVALID_HANDLE_VALUE,L"无法创建解码缓存。");
 }
 explicit Sink(Archive& archive):a(archive){
  a.inner=make_shared<Stage>(fs::temp_directory_path(),0,true);a.tarFile=a.inner->path/L"stream.bin";
  out.exceptions(ios::badbit|ios::failbit);out.open(a.tarFile,ios::binary);
 }
 void write(const void* data,size_t n){
  // 缓存可能写很久，定期复核临时盘，避免其他任务用掉最初的剩余空间。
  if(n&&a.bytes>=refresh){
   U available=fs::space(a.tarFile.parent_path()).available;
   U spare=available>512ull<<20?available-(512ull<<20):0;
   limit=min(limit,a.bytes+min(spare,maxDecodedBytes-a.bytes));
   refresh=a.bytes+(64ull<<20);
  }
  check(n<=limit-a.bytes,L"超过临时磁盘可用容量或 32 GiB 限制。");
  if(cache.h){
   DWORD written=0;
   check(WriteFile(cache,data,DWORD(n),&written,nullptr)&&written==n,L"写入解码缓存失败。");
  }else out.write((const char*)data,n);
  a.bytes+=n;
 }
};
void streamInfo(Archive& a,bool br){
 Entry e;e.name=a.file.stem().wstring();check(safePath(e.name),L"无效输出名称。");
 e.method=br?L"Brotli":L"LZ4";e.offset=0;e.size=a.bytes;e.packed=a.diskSize;a.files.push_back(e);
}
void readStream(Archive& a,ifstream& in,bool br,Sink& sink){
 // 按上游的主版本 8 位、次版本 12 位、修订号 12 位检查实际链接的解码器。
 if(br)check(BrotliDecoderVersion()>=0x01002001u,L"Brotli 解码器版本过旧，请更新 panZip。");
 unique_ptr<BrotliDecoderState,decltype(&BrotliDecoderDestroyInstance)> decoder(
  br?BrotliDecoderCreateInstance(nullptr,nullptr,nullptr):nullptr,BrotliDecoderDestroyInstance);
 LZ4F_dctx* ctx=nullptr;
 if(br)check(decoder!=nullptr,L"解码器初始化失败。");
 else check(!LZ4F_isError(LZ4F_createDecompressionContext(&ctx,LZ4F_VERSION)),L"LZ4 初始化失败。");
 unique_ptr<LZ4F_dctx,decltype(&LZ4F_freeDecompressionContext)> frame(ctx,LZ4F_freeDecompressionContext);
 vector<uint8_t> src(131072),dst(131072);size_t left=0;const uint8_t* next=src.data();
 bool complete=false;
 for(;;){
  checkpoint();
  if(!left&&in){in.read((char*)src.data(),src.size());left=in.gcount();next=src.data();}
  check(!in.bad(),L"读取压缩流失败。");
  if(!left&&complete)break;
  check(!(br&&complete),L"压缩流存在多余内容。");
  size_t before=left,written=dst.size();
  if(br){
   uint8_t* output=dst.data();auto status=BrotliDecoderDecompressStream(decoder.get(),&left,&next,&written,&output,nullptr);
   check(status!=BROTLI_DECODER_RESULT_ERROR,L"Brotli 解码失败。");
   complete=status==BROTLI_DECODER_RESULT_SUCCESS;written=dst.size()-written;
  }else{
   size_t used=left;auto result=LZ4F_decompress(frame.get(),dst.data(),&written,next,&used,nullptr);
   check(!LZ4F_isError(result),L"LZ4 数据或校验值错误。");
   next+=used;left-=used;complete=result==0;
  }
  check(left<before||written||(complete&&!left),L"压缩流被截断或解码未前进。");sink.write(dst.data(),written);
 }
 streamInfo(a,br);
}
unsigned digit(unsigned char ch,bool xx){
 if(xx){
  constexpr string_view alphabet="+-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
  auto idx=alphabet.find(char(ch));check(idx!=string_view::npos,L"XXE 编码异常。");return unsigned(idx);
 }
 check(ch>=32&&ch<=96,L"UUE 编码异常。");return (ch-32)&63;
}
void readUue(Archive& a,ifstream& in,bool xx,Sink& sink){
 string line;set<S> names;Entry e;bool active=false;
 fengzip::DirectoryBudget budget{200000,16ull<<20};
 auto nextLine=[&]{
  line.clear();char ch;size_t bytes=0;
  while(in.get(ch)){
   if(ch=='\n')break;
   check(++bytes<=65536,L"编码行过长。");if(ch!='\r')line+=ch;
  }
  return !line.empty()||bool(in);
 };
 while(nextLine()){
  checkpoint();
  if(!active){
   if(!line.starts_with("begin "))continue;
   auto i=line.find(' ',6);if((i!=9&&i!=10)||line.find_first_not_of("01234567",6)!=i)continue;
   e=Entry{};e.name=member(string_view(line).substr(i+1),true);e.offset=a.bytes;e.method=xx?L"XXE":L"UUE";
   check(budget.take(e.name.size()),L"编码文件条目过多或名称总长超出限制。");
   check(names.insert(lower(e.name)).second,L"编码文件重名。");active=true;continue;
  }
  if(line=="end"){e.size=a.bytes-e.offset;e.packed=e.size;a.files.push_back(e);active=false;continue;}
  if(line.empty())continue;
  unsigned n=digit(line[0],xx),bits=0,acc=0,count=0;unsigned char data[64];
  for(size_t i=1;i<line.size()&&count<n;i++){
   acc=(acc<<6)|digit(line[i],xx);bits+=6;
   if(bits>=8){bits-=8;data[count++]=static_cast<unsigned char>(acc>>bits);}
  }
  check(count==n,L"编码行被截断。");sink.write(data,n);
 }
 check(!active&&!a.files.empty()&&!in.bad(),L"未发现完整的编码文件。");
}
void cacheStream(Archive& a,bool br);
Archive inspect(const P& file,const S& ext){
 Archive a;a.file=file;a.native=true;a.diskSize=fs::file_size(file);a.modified=fs::last_write_time(file);
 ifstream in(file,ios::binary);check(bool(in),L"无法打开文件。");
 if(ext==L".asar")parseAsar(a,in);
 else if(decodeJob::enabled&&(ext==L".br"||ext==L".lz4"))cacheStream(a,ext==L".br");
 else{
  Sink sink(a);
  if(ext==L".br"||ext==L".lz4")readStream(a,in,ext==L".br",sink);
  else readUue(a,in,ext==L".xxe",sink);
  sink.out.close();
 }
 return a;
}
void extract(const Archive& a,const vector<const Entry*>& files,const P& dest,bool test,outputFiles::SpaceGuard* space=nullptr){
 ifstream in(a.src(),ios::binary);in.exceptions(ios::badbit|ios::failbit);vector<char> buf(256*1024);
 workers=1;
 for(auto e:files){
  checkpoint();if(space)space->admit();auto path=dest/e->name;
  if(!test)fs::create_directories(e->dir?path:path.parent_path());
  if(e->dir)continue;
  ofstream out;
  if(!test){
   check(!fs::exists(path),L"输出文件重名。");out.exceptions(ios::badbit|ios::failbit);out.open(path,ios::binary);
  }
  in.seekg(streamoff(e->offset));
  for(U left=e->size;left;){
   checkpoint();auto n=min<U>(left,buf.size());in.read(buf.data(),n);
   if(!test){if(space)space->admit(n);out.write(buf.data(),n);}
   doneBytes+=n;left-=n;
  }
  if(!test)out.close();
 }
}
} // namespace nativeRead
#endif
