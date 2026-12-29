#pragma once
#include "core.hpp"
#include "extras.hpp"
#include "search_index.hpp"

namespace archiveSearch {
// 不保留整个压缩包目录。操作前重新读目录并核对原包和命中项。
struct Source{P file;U bytes;fs::file_time_type modified;fileIdentity::Stamp stamp;bool indexed=false;};
struct Hit{
 shared_ptr<const Source> source;
 S name;
 U size;
 int index;
 bool encrypted,nameClash=false;
};
struct Stats{
 atomic_uint scanned=0,skipped=0,locked=0,reused=0;
 unsigned indexed=0;bool indexError=false,indexFull=false;
 bool limited=false;
};
inline bool candidate(const P& path){
 auto ext=lower(path.extension().wstring());
 return layered(path)||ext==L".zip"||ext==L".7z"||ext==L".rar"||ext==L".zipx"||ext==L".tar"||ext==L".jar"||ext==L".apk";
}
// 固实 7Z 和 RAR 内的文本一次解码，整组校验成功后再返回命中项。
inline vector<bool> matching(const Archive& a,const S& term,Stats& stats){
 ArchiveLock lock(a);
 vector<bool> selected(a.files.size()),hits(a.files.size());
 unique_ptr<ZipReader> zip;
 const bool indexed=zipSelection::candidate(a);
 for(size_t i=0;i<a.files.size();++i){
  checkpoint();auto& e=a.files[i];
  if(e.dir||e.link||!e.size||!textFile(lower(P(e.name).extension().wstring())))continue;
  if(e.enc||e.size>(2u<<20)){++stats.skipped;continue;}
  if(a.seven||a.rar||a.tar){selected[i]=true;continue;}
  try{
   if(a.fast||(indexed&&zipSelection::byOffset(e))){
    if(!zip)zip=make_unique<ZipReader>(a.file);
    auto bytes=zip->value(e);
    hits[i]=containsNoCase(decodeText(bytes),term);
   }else{
    Preview p;preview(a,e,p);hits[i]=containsNoCase(p.text,term);
   }
  }catch(const bad_alloc&){throw;}
  catch(...){checkpoint();++stats.skipped;}
 }
 if(a.seven||a.rar||a.tar){
  string bytes;
  auto match=[&](size_t i,const unsigned char* data,size_t n){
   bytes.append(reinterpret_cast<const char*>(data),n);
   if(bytes.size()==a.files[i].size){
    hits[i]=containsNoCase(decodeText(bytes),term);
    bytes.clear();
   }
  };
  if(a.tar){
   vector<const Entry*> items;
   for(size_t i=0;i<selected.size();i++)if(selected[i])items.push_back(&a.files[i]);
   if(!items.empty())tarStream::extract(a,items,{},true,nullptr,match);
   return hits;
  }
  ifstream source(a.file,ios::binary);check(bool(source),L"无法读取压缩包。");
  if(a.seven)fengzip::seven::extract(source,*a.seven,selected,match,checkpoint);
  else rarWin::extract(source,a,selected,match);
 }
 return hits;
}
inline void scan(const P& folder,S term,bool recursive,Stats& stats,const function<void(Hit)>& emit,bool content=false,bool cache=false,IndexSession* session=nullptr){
 auto first=term.find_first_not_of(L" \t");
 check(first!=S::npos,L"请输入文件名或扩展名。");
 term=term.substr(first,term.find_last_not_of(L" \t")-first+1);
 check(!folder.empty()&&folder.is_absolute()&&fs::is_directory(folder),L"请选择有效的搜索文件夹。");
 auto attrs=GetFileAttributesW(folder.c_str());
 check(attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&FILE_ATTRIBUTE_REPARSE_POINT),L"请选择实际文件夹，不要选择目录链接。");
 safeRoot(folder);
 NameIndex index;
 if(cache&&!content)index.begin(folder,recursive,session);
 size_t count=0,chars=0;
 vector<P> pending{folder};
 while(!pending.empty()){
  checkpoint();
  P dir=std::move(pending.back());pending.pop_back();
  auto flags=GetFileAttributesW(dir.c_str());
  if(flags==INVALID_FILE_ATTRIBUTES||(flags&FILE_ATTRIBUTE_REPARSE_POINT)){++stats.skipped;continue;}
  WIN32_FIND_DATAW data{};
  struct Find{HANDLE h;~Find(){if(h!=INVALID_HANDLE_VALUE)FindClose(h);}} find{FindFirstFileW((dir/L"*").c_str(),&data)};
  if(find.h==INVALID_HANDLE_VALUE){
   if(GetLastError()!=ERROR_FILE_NOT_FOUND){
    check(dir!=folder,L"无法读取此文件夹，请检查权限。");
    ++stats.skipped;
   }
   continue;
  }
  do{
   checkpoint();
   if(data.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE))continue;
   if(data.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){
    if(recursive&&wcscmp(data.cFileName,L".")&&wcscmp(data.cFileName,L".."))pending.push_back(dir/data.cFileName);
    continue;
   }
   if(!candidate(data.cFileName)||menu::part(data.cFileName).number>1)continue;
   auto file=dir/data.cFileName;
   ++stats.scanned;
   // 索引只在有读取权限、能锁定原文件并获得稳定身份信息时生效。
   Handle lock;fileIdentity::Stamp stamp;
   if(index.active&&!menu::part(file).number){
    lock.h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
    if(lock.h!=INVALID_HANDLE_VALUE)try{stamp=fileIdentity::info(lock,false);}catch(const S&){lock.close();}
   }
   shared_ptr<const Source> source;
   Archive a;
   auto visit=[&](const S& name,U size,int id,bool encrypted){
    if(!content){
     auto pos=name.find_last_of(L"\\/");
     if(!containsNoCase(wstring_view(name).substr(pos==S::npos?0:pos+1),term))return true;
    }
    chars+=name.size()+(source?0:file.native().size());
    if(count>=10000||chars>8*1024*1024){stats.limited=true;return false;}
    if(!source){
     auto modified=stamp.file?fs::last_write_time(file):a.modified;
     // 未启用索引的命中也必须绑定读取目录时的原包，防止同名等长替换。
     auto identity=!stamp.file&&a.sourceStamp&&a.file==file?*a.sourceStamp:stamp;
     source=make_shared<Source>(Source{file,stamp.file?stamp.size:a.diskSize,modified,identity,a.files.empty()});
    }
    emit({source,name,size,id,encrypted,!source->indexed&&a.files.at(id).nameClash});++count;
    return true;
   };
   if(index.lookup(file,stamp,visit)){
    ++stats.reused;
    if(stats.limited)return;
    continue;
   }
   try{a=inspect(file);}
   catch(const bad_alloc&){throw;}
   catch(...){checkpoint();++stats.skipped;continue;}
   if(a.locked){++stats.locked;continue;}
   index.remember(a,stamp);
   vector<bool> hits;
   if(content){
    try{hits=matching(a,term,stats);}
    catch(const bad_alloc&){throw;}
    catch(...){checkpoint();++stats.skipped;continue;}
   }
   for(size_t i=0;i<a.files.size();++i){
    checkpoint();const auto& e=a.files[i];
    if(e.dir||e.link||(content&&!hits[i]))continue;
    if(!visit(e.name,e.size,int(i),e.enc))return;
   }
  }while(FindNextFileW(find.h,&data));
  if(GetLastError()!=ERROR_NO_MORE_FILES)++stats.skipped;
 }
 index.finish();stats.indexed=index.saved;stats.indexError=index.broken;stats.indexFull=index.full;
}
inline Archive reopen(const Hit& hit){
 const auto& src=*hit.source;
 constexpr auto changed=L"压缩包已变化，请重新搜索。";
 safeRoot(src.file.parent_path());
 Handle lock;
 if(src.stamp.file){
  lock.h=fileIdentity::open(src.file);
  check(lock.h!=INVALID_HANDLE_VALUE&&src.stamp.same(fileIdentity::info(lock,false)),changed);
 }
 auto attrs=GetFileAttributesW(src.file.c_str());
 check(attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&FILE_ATTRIBUTE_REPARSE_POINT)&&
       fs::file_size(src.file)==src.bytes&&fs::last_write_time(src.file)==src.modified,changed);
 auto a=inspect(src.file);
 check(a.diskSize==src.bytes&&a.modified==src.modified&&size_t(hit.index)<a.files.size(),changed);
 const auto& e=a.files[hit.index];
 check(!e.dir&&!e.link&&e.name==hit.name&&e.size==hit.size&&e.enc==hit.encrypted,changed);
 return a;
}
inline void uniqueEntry(const Archive& a,const Hit& hit){
 // 原生流式解码器由条目序号定位，不需要兼容引擎的同名筛选。
 if(a.seven||a.tar||a.rar)return;
 const auto& e=a.files.at(hit.index);
 if(e.nameClash&&(!zipSelection::candidate(a)||!zipSelection::byOffset(e)))zipSelection::checkNames(a,{&e});
}
} // namespace archiveSearch
