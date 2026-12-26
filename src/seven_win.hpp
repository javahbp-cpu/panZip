#pragma once
#include <condition_variable>
namespace sevenWin {
namespace sz=fengzip::seven;
Archive inspect(const P& path){
 Archive a;a.file=path;a.diskSize=fs::file_size(path);a.modified=fs::last_write_time(path);
 ifstream in(path,ios::binary);
 check(bool(in),L"无法读取 7Z 文件。");
 a.seven=make_shared<sz::Archive>(sz::inspect(in));
 a.bytes=a.seven->total;set<S> names;
 for(const auto& file:a.seven->files){
  checkpoint();
  Entry e;e.name.assign(file.name.begin(),file.name.end());
  replace(e.name.begin(),e.name.end(),L'/',L'\\');
  check(safePath(e.name)&&names.insert(lower(e.name)).second,L"7Z 内含不安全或重复的路径。");
  e.dir=file.directory;e.size=file.size;e.packed=file.packed;
  e.hasCrc=file.crc.has_value();e.crc=file.crc.value_or(0);
  e.method=file.codec==sz::Lzma2?L"LZMA2":file.codec==sz::Lzma?L"LZMA":file.codec==sz::Bcj2?L"BCJ2":L"Copy";
  if(file.mtime){
   FILETIME ft{DWORD(file.mtime),DWORD(file.mtime>>32)},local;SYSTEMTIME time{};
   if(FileTimeToLocalFileTime(&ft,&local)&&FileTimeToSystemTime(&local,&time)){
    wchar_t text[40];
    swprintf(text,40,L"%04u-%02u-%02u %02u:%02u:%02u",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond);
    e.stamp=text;
   }
  }
  a.files.push_back(std::move(e));
 }
 // 固实组的压缩大小属于整组，不能把组内后续文件显示成 0 B。
 for(auto& group:a.seven->folders)if(group.parts.size()>1)
  for(auto& part:group.parts)a.files.at(part.file).sharedPacked=true;
 return a;
}
// 大块按原顺序解码，另一线程同时做逐文件 CRC 和写盘。队列固定 2 MiB。
void pipeline(const sz::Producer& produce,const sz::Sink& consume){
 constexpr size_t chunk=256u<<10,slots=8;
 auto buffer=make_unique_for_overwrite<sz::Byte[]>(chunk*slots);
 array<size_t,slots> sizes{};
 mutex guard;condition_variable ready,space;
 size_t sent=0,taken=0;bool finished=false;exception_ptr error;
 jthread writer([&]{
  try{
   for(;;){
    unique_lock lock(guard);
    ready.wait(lock,[&]{return finished||taken!=sent;});
    if(taken==sent)return;
    size_t slot=taken%slots;
    lock.unlock();
    consume(buffer.get()+slot*chunk,sizes[slot]);
    lock.lock();++taken;lock.unlock();space.notify_one();
   }
  }catch(...){
   lock_guard lock(guard);error=current_exception();space.notify_one();
  }
 });
 size_t used=0;
 auto publish=[&]{
  {lock_guard lock(guard);sizes[sent%slots]=used;++sent;used=0;}
  ready.notify_one();
 };
 auto stop=[&]{
  {lock_guard lock(guard);finished=true;}
  ready.notify_one();writer.join();
 };
 try{
  produce([&](const sz::Byte* data,size_t n){
   checkpoint();
   while(n){
    if(!used){
     unique_lock lock(guard);space.wait(lock,[&]{return error||sent-taken<slots;});
     if(error)rethrow_exception(error);
    }
    size_t len=min(n,chunk-used);
    memcpy(buffer.get()+sent%slots*chunk+used,data,len);
    used+=len;data+=len;n-=len;
    if(used==chunk)publish();
   }
  });
  if(used)publish();
 }catch(...){stop();throw;}
 stop();if(error)rethrow_exception(error);
}
} // namespace sevenWin
// 两种流式解码器共享文件创建、时间戳、选中提取及内存预览。
void streamExtract(const Archive& a,const vector<const Entry*>& entries,const P& root,bool testing,string* preview=nullptr){
 ifstream in(a.file,ios::binary);check(bool(in),L"无法打开压缩包。");
 vector<bool> selected(a.files.size());
 set<P> dirs;P lastDir;
 for(auto e:entries){
  checkpoint();selected[size_t(e-a.files.data())]=true;
  if(!testing){
   P dir=e->dir?root/e->name:(root/e->name).parent_path();
   if(dir!=lastDir){dirs.insert(dir);lastDir=std::move(dir);}
  }
 }
 for(const auto& dir:dirs){checkpoint();fs::create_directories(dir);}
 Handle dest;size_t active=SIZE_MAX;
 auto close=[&]{
  if(dest.h&&dest.h!=INVALID_HANDLE_VALUE){
   auto stamp=a.rar?a.rar->files[active].mtime:a.seven->files[active].mtime;
   FILETIME ft{DWORD(stamp),DWORD(stamp>>32)};
   if(stamp)SetFileTime(dest,nullptr,nullptr,&ft);
   dest.close();
  }
 };
 auto open=[&](size_t i){
  close();active=i;
  DWORD flags=a.files[i].size>=(1u<<20)?FILE_FLAG_SEQUENTIAL_SCAN:FILE_ATTRIBUTE_NORMAL;
  dest.h=CreateFileW((root/a.files[i].name).c_str(),GENERIC_WRITE|FILE_WRITE_ATTRIBUTES,0,nullptr,CREATE_NEW,flags,nullptr);
  check(dest.h!=INVALID_HANDLE_VALUE,L"无法创建文件："+a.files[i].name);
 };
 workers=1;
 if(!testing)for(auto e:entries)if(!e->dir&&!e->size){checkpoint();open(size_t(e-a.files.data()));close();}
 auto write=[&](size_t i,const unsigned char* data,size_t n){
  if(preview)preview->append(reinterpret_cast<const char*>(data),n);
  else if(!testing){
   if(active!=i||!dest.h)open(i);
   DWORD count=0;
   check(WriteFile(dest,data,DWORD(n),&count,nullptr)&&count==n,L"无法写入解压文件，请检查剩余空间。");
  }
  if(!preview)doneBytes+=n;
 };
 if(a.rar)rarWin::extract(in,a,selected,write);
 else fengzip::seven::extract(in,*a.seven,selected,write,checkpoint,preview?fengzip::seven::Pipeline{}:sevenWin::pipeline);
 close();
}
