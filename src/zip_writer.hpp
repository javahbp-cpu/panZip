#pragma once
namespace zipWriter {
// 普通 ZIP 按文件并行压缩，按输入顺序写盘。超出标准 ZIP 范围交给兼容引擎。
struct File{
 P path;string name,data;DWORD size=0,crc=0,packed=0,offset=0,attr=0;
 WORD date=0,time=0,method=0;FILETIME stamp{};
};
inline bool collect(const vector<P>& files,vector<File>& items){
 U bound=22;set<S> seen;
 auto add=[&](const P& path){
  checkpoint();
  WIN32_FILE_ATTRIBUTE_DATA info{};
  check(GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&info)&&
        !(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT),L"无法读取文件或文件为链接。");
  File f;f.path=path;f.attr=info.dwFileAttributes;
  bool dir=(f.attr&FILE_ATTRIBUTE_DIRECTORY)!=0;
  if(!dir){
   if(info.nFileSizeHigh||info.nFileSizeLow>(32u<<20))return false;
   f.size=info.nFileSizeLow;
  }
  auto name=path.lexically_relative(files.front().parent_path()).wstring();
  check(safePath(name)&&seen.insert(lower(name)).second,L"压缩路径无效或有重名项目。");
  replace(name.begin(),name.end(),L'\\',L'/');
  f.name=utf8(name)+(dir?"/":"");
  if(f.name.size()>65535||items.size()>=65534)return false;
  bound+=76+2*f.name.size()+f.size;
  if(bound>=UINT32_MAX)return false;
  f.stamp=info.ftLastWriteTime;
  FILETIME local{};
  if(!FileTimeToLocalFileTime(&f.stamp,&local)||!FileTimeToDosDateTime(&local,&f.date,&f.time))return false;
  items.push_back(std::move(f));return true;
 };
 for(auto& file:files){
  if(!add(file))return false;
  if(items.back().attr&FILE_ATTRIBUTE_DIRECTORY)
   for(auto& item:fs::recursive_directory_iterator(file))if(!add(item.path()))return false;
 }
 return true;
}
inline void compress(File& f,libdeflate_compressor* encoder){
 if(f.attr&FILE_ATTRIBUTE_DIRECTORY)return;
 Handle input(CreateFileW(f.path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                          FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
 BY_HANDLE_FILE_INFORMATION info{};
 check(input.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(input,&info)&&
       !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&
       !info.nFileSizeHigh&&info.nFileSizeLow==f.size&&!CompareFileTime(&info.ftLastWriteTime,&f.stamp),
       L"源文件已改变或被占用，请重试。");
 if(!f.size)return;
 string raw(f.size,0);readExact(input,raw.data(),f.size);
 f.crc=libdeflate_crc32(0,raw.data(),f.size);
 if(encoder){
  f.data.resize(f.size);
  auto n=libdeflate_deflate_compress(encoder,raw.data(),f.size,f.data.data(),f.size);
  if(n&&n<f.size){f.method=8;f.packed=DWORD(n);return;}
 }
 f.data=std::move(raw);f.packed=f.size;
}
inline bool create(const vector<P>& files,const P& target,unsigned level){
 vector<File> items;
 if(!collect(files,items))return false;
 ofstream out(target,ios::binary);out.exceptions(ios::badbit|ios::failbit);
 auto word=[&](unsigned v){out.put(char(v));out.put(char(v>>8));};
 auto dword=[&](U v){word(unsigned(v));word(unsigned(v>>16));};
 auto header=[&](const File& f,bool central){
  if(central){dword(0x02014b50);word(20);}else dword(0x04034b50);
  word(20);word(0x800);word(f.method);word(f.time);word(f.date);
  dword(f.crc);dword(f.packed);dword(f.size);word(unsigned(f.name.size()));word(0);
  if(central){word(0);word(0);word(0);dword(f.attr);dword(f.offset);}
  out.write(f.name.data(),f.name.size());
 };
 // 一批最多缓存 64 MiB 原始数据及其压缩结果，避免并发数乘以最大文件大小。
 for(size_t first=0,last=0;first<items.size();first=last){
  U size=0;
  while(last<items.size()&&last-first<2048&&size+items[last].size<=(64u<<20))size+=items[last++].size;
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
   checkpoint();auto& f=items[j];f.offset=DWORD(out.tellp());header(f,false);
   out.write(f.data.data(),f.packed);string{}.swap(f.data);
  }
 }
 auto offset=out.tellp();
 for(auto& f:items){checkpoint();header(f,true);}
 auto length=out.tellp()-offset;
 dword(0x06054b50);word(0);word(0);word(unsigned(items.size()));word(unsigned(items.size()));
 dword(length);dword(U(offset));word(0);out.close();return true;
}
} // namespace zipWriter
