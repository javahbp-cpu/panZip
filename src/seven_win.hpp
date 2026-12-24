#pragma once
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
 return a;
}
void extract(const Archive& a,const vector<const Entry*>& entries,const P& root,bool testing,string* preview=nullptr){
 ifstream in(a.file,ios::binary);check(bool(in),L"无法打开 7Z 文件。");
 vector<bool> selected(a.files.size());
 for(auto e:entries){
  checkpoint();selected[size_t(e-a.files.data())]=true;
  if(!testing)fs::create_directories(e->dir?root/e->name:(root/e->name).parent_path());
 }
 Handle dest;size_t active=SIZE_MAX;
 auto close=[&]{
  if(dest.h&&dest.h!=INVALID_HANDLE_VALUE){
   auto stamp=a.seven->files[active].mtime;
   FILETIME ft{DWORD(stamp),DWORD(stamp>>32)};
   if(stamp)SetFileTime(dest,nullptr,nullptr,&ft);
   dest.close();
  }
 };
 auto open=[&](size_t i){
  close();active=i;
  dest.h=CreateFileW((root/a.files[i].name).c_str(),GENERIC_WRITE|FILE_WRITE_ATTRIBUTES,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
  check(dest.h!=INVALID_HANDLE_VALUE,L"无法创建文件："+a.files[i].name);
 };
 workers=1;
 if(!testing)for(auto e:entries)if(!e->dir&&!e->size){checkpoint();open(size_t(e-a.files.data()));close();}
 sz::extract(in,*a.seven,selected,[&](size_t i,const sz::Byte* data,size_t n){
  if(preview)preview->append(reinterpret_cast<const char*>(data),n);
  else if(!testing){
   if(active!=i||!dest.h)open(i);
   DWORD count=0;
   check(WriteFile(dest,data,DWORD(n),&count,nullptr)&&count==n,L"无法写入解压文件，请检查剩余空间。");
  }
  if(!preview)doneBytes+=n;
 },checkpoint);
 close();
}
} // namespace sevenWin
