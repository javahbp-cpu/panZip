#pragma once
#include "deflate_writer.hpp"
namespace zipWriter {
inline string commentBytes(const S& text){
 if(text.empty())return {};
 auto bytes=utf8(text);
 check(bytes.size()<=UINT16_MAX,L"注释过长，请将 UTF-8 内容缩短到 65,535 字节以内。");
 check(zipDirectory::strictName(bytes,CP_UTF8)==text&&text.front()!=0xfeff&&
       none_of(text.begin(),text.end(),[](wchar_t c){return c<32&&c!=L'\r'&&c!=L'\n'&&c!=L'\t';}),
       L"注释中有无法保存的字符，请检查后重试。");
 return bytes;
}
// 内置 ZIP 和兼容引擎生成的 ZIPX 均以同一条 EOCD 结束。只修改尚未发布的新文件。
inline void appendComment(const P& file,const string& bytes){
 constexpr auto error=L"无法写入压缩包注释，未保存压缩包。";
 Handle h(CreateFileW(file.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 BY_HANDLE_FILE_INFORMATION info{};
 check(h.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(h,&info)&&info.nNumberOfLinks==1&&
       !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),error);
 unsigned char end[22];LARGE_INTEGER at{};at.QuadPart=-22;
 check(SetFilePointerEx(h,at,nullptr,FILE_END),error);
 readExact(h,end,sizeof(end));
 check(zipDirectory::dword(end)==0x06054b50&&!zipDirectory::word(end+20)&&bytes.size()<=UINT16_MAX,error);
 at.QuadPart=-2;WORD length=WORD(bytes.size());DWORD written=0;
 check(SetFilePointerEx(h,at,nullptr,FILE_END)&&
       WriteFile(h,&length,sizeof(length),&written,nullptr)&&written==sizeof(length)&&
       WriteFile(h,bytes.data(),length,&written,nullptr)&&written==length,error);
}
// 小文件按批并行，大文件分块压缩，按需要写入 ZIP64 字段。
constexpr U streamAt=32ull<<20;
struct File{
 P path;string name,data;U size=0,packed=0,offset=0;DWORD crc=0,attr=0;
 WORD date=0,time=0,method=0;FILETIME stamp{};
};
inline bool collect(const vector<P>& files,vector<File>& items,fengzip::DirectoryBudget* budget=nullptr){
 if(files.empty())return true;
 // 从目录根开始使用扩展路径，保证深层子文件枚举和相对路径计算使用同一前缀。
 auto parent=extendedPath(files.front()).parent_path();
 set<S> seen;
 auto add=[&](const P& path){
  checkpoint();
  WIN32_FILE_ATTRIBUTE_DATA info{};
  check(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&info)&&
        !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT),L"无法读取文件或文件为链接。");
  File f;f.path=path;f.attr=info.dwFileAttributes;
  bool dir=(f.attr&FILE_ATTRIBUTE_DIRECTORY)!=0;
  if(!dir){
   f.size=U(info.nFileSizeHigh)<<32|info.nFileSizeLow;
  }
  auto name=path.lexically_relative(parent).wstring();
  if(budget)check(budget->take(name.size()),L"添加的项目或路径过多，请分批添加。");
  check(safePath(name)&&seen.insert(lower(name)).second,L"压缩路径无效或有重名项目。");
  replace(name.begin(),name.end(),L'\\',L'/');
  f.name=utf8(name)+(dir?"/":"");
  if(f.name.size()>65535)return false;
  f.stamp=info.ftLastWriteTime;
  FILETIME local{};
  if(!FileTimeToLocalFileTime(&f.stamp,&local)||!FileTimeToDosDateTime(&local,&f.date,&f.time))f.date=33;
  items.push_back(std::move(f));return true;
 };
 for(auto& source:files){
  auto file=extendedPath(source);
  if(!add(file))return false;
  if(items.back().attr&FILE_ATTRIBUTE_DIRECTORY)
   for(auto& item:fs::recursive_directory_iterator(file))if(!add(item.path()))return false;
 }
 return true;
}
inline void open(Handle& input,const File& f){
 input.h=CreateFileW(f.path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                          FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr);
 BY_HANDLE_FILE_INFORMATION info{};
 check(input.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(input,&info)&&
       !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&
       (U(info.nFileSizeHigh)<<32|info.nFileSizeLow)==f.size&&!CompareFileTime(&info.ftLastWriteTime,&f.stamp),
       L"源文件已改变或被占用，请重试。");
}
template<class Consumer> void stream(const File& f,Consumer consume){
 Handle input;open(input,f);
 vector<unsigned char> buf(size_t(min<U>(f.size,512u<<10)));
 for(U left=f.size;left;){
  checkpoint();auto n=DWORD(min<U>(left,buf.size()));
  readExact(input,buf.data(),n);consume(buf.data(),n);left-=n;
 }
}
inline void compress(File& f,libdeflate_compressor* encoder){
 if(f.attr&FILE_ATTRIBUTE_DIRECTORY)return;
 Handle input;open(input,f);
 if(!f.size)return;
 string raw(f.size,0);readExact(input,raw.data(),DWORD(f.size));
 f.crc=libdeflate_crc32(0,raw.data(),f.size);
 if(encoder){
  f.data.resize(f.size);
  auto n=libdeflate_deflate_compress(encoder,raw.data(),f.size,f.data.data(),f.size);
  if(n&&n<f.size){f.method=8;f.packed=DWORD(n);return;}
 }
 f.data=std::move(raw);f.packed=f.size;
}
struct Records{
 ostream& out;
 void word(unsigned v){out.put(char(v));out.put(char(v>>8));}
 void dword(U v){word(unsigned(v));word(unsigned(v>>16));}
 void qword(U v){dword(v);dword(v>>32);}
 U header(const File& f,bool central){
  // 回填本地头前必须为最坏的 Stored 分块开销留出 ZIP64 空间。
  bool big=!central&&(f.size>=UINT32_MAX||(f.method==8&&f.size+128*(1+f.size/deflateWrite::chunk)>=UINT32_MAX));
  bool raw=big||f.size>=UINT32_MAX,packed=big||f.packed>=UINT32_MAX,offset=central&&f.offset>=UINT32_MAX;
  unsigned extra=(raw+packed+offset)*8;
  unsigned version=extra?45:20;
  if(central){dword(0x02014b50);word(version);}else dword(0x04034b50);
  word(version);word(0x800);word(f.method);word(f.time);word(f.date);
  dword(f.crc);dword(packed?UINT32_MAX:f.packed);dword(raw?UINT32_MAX:f.size);
  word(unsigned(f.name.size()));word(extra?extra+4:0);
  if(central){word(0);word(0);word(0);dword(f.attr);dword(offset?UINT32_MAX:f.offset);}
  out.write(f.name.data(),f.name.size());
  if(extra){
   word(1);word(extra);
   if(raw)qword(f.size);
   if(packed)qword(f.packed);
   if(offset)qword(f.offset);
  }
  return (central?46:30)+f.name.size()+(extra?extra+4:0);
 }
 void finish(const vector<File>& items,U position){
  auto offset=position;
  for(auto& f:items){checkpoint();position+=header(f,true);}
  U length=position-offset,count=items.size();
  if(count>=UINT16_MAX||offset>=UINT32_MAX||length>=UINT32_MAX||
     any_of(items.begin(),items.end(),[](const File& f){return f.size>=UINT32_MAX||f.packed>=UINT32_MAX;})){
   dword(0x06064b50);qword(44);word(45);word(45);dword(0);dword(0);
   qword(count);qword(count);qword(length);qword(offset);
   dword(0x07064b50);dword(0);qword(position);dword(1);
  }
  unsigned legacy=unsigned(min<U>(count,UINT16_MAX));
  dword(0x06054b50);word(0);word(0);word(legacy);word(legacy);
  dword(min<U>(length,UINT32_MAX));dword(min<U>(offset,UINT32_MAX));word(0);
 }
};
inline bool create(const vector<P>& files,const P& target,unsigned level){
 vector<File> items;
 if(!collect(files,items))return false;
 ofstream out(target,ios::binary);out.exceptions(ios::badbit|ios::failbit);
 Records records{out};
 U position=0;
 // 一批最多缓存 64 MiB 原始数据及其压缩结果，避免并发数乘以最大文件大小。
 for(size_t first=0,last=0;first<items.size();first=last){
  if(items[first].size>streamAt){
   auto& f=items[first];f.method=level?8:0;f.offset=position;
   auto length=records.header(f,false);
   auto write=[&](const unsigned char* bytes,DWORD n){
    out.write(reinterpret_cast<const char*>(bytes),n);f.packed+=n;
   };
   if(level){
    deflateWrite::Stream deflate(level,write);
    stream(f,[&](auto data,DWORD n){deflate.feed(data,n);});
    deflate.finish();f.crc=deflate.crc;
   }else stream(f,[&](auto data,DWORD n){f.crc=libdeflate_crc32(f.crc,data,n);write(data,n);});
   position+=length+f.packed;
   out.seekp(streamoff(f.offset));check(records.header(f,false)==length,L"ZIP64 文件头长度不一致。");
   out.seekp(streamoff(position));++last;continue;
  }
  U size=0;
  while(last<items.size()&&items[last].size<=streamAt&&last-first<2048&&size+items[last].size<=(64u<<20))size+=items[last++].size;
  atomic_size_t pos=first;
  atomic_bool failed=false;
  mutex guard;exception_ptr error;
  auto work=[&]{
   try{
    unique_ptr<libdeflate_compressor,decltype(&libdeflate_free_compressor)> encoder(
     level?libdeflate_alloc_compressor(level):nullptr,libdeflate_free_compressor);
    check(!level||encoder!=nullptr,L"内存不足。");
    while(!failed){
     checkpoint();auto i=pos++;if(i>=last)break;
     compress(items[i],encoder.get());
    }
   }catch(...){lock_guard lock(guard);if(!failed.exchange(true))error=current_exception();}
  };
  unsigned count=min(16u,fengzip::workerCount(last-first,1u<<20));
  vector<jthread> pool;
  for(unsigned j=1;j<count;j++)pool.emplace_back(work);
  work();pool.clear();if(error)rethrow_exception(error);
  for(size_t j=first;j<last;j++){
   checkpoint();auto& f=items[j];f.offset=position;position+=records.header(f,false)+f.packed;
   out.write(f.data.data(),f.packed);string{}.swap(f.data);
  }
 }
 records.finish(items,position);
 out.close();return true;
}
} // namespace zipWriter
