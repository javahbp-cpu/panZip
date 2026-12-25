#pragma once
#include "core.hpp"
#include "extras.hpp"

namespace archiveSearch {
// 不保留整个压缩包目录。操作前重新读目录并核对原包和命中项。
struct Source{P file;U bytes;fs::file_time_type modified;};
struct Hit{
 shared_ptr<const Source> source;
 S name;
 U size;
 int index;
 bool encrypted;
};
struct Stats{
 atomic_uint scanned=0,skipped=0,locked=0;
 bool limited=false;
};
inline bool candidate(const P& path){
 auto ext=lower(path.extension().wstring());
 return ext==L".zip"||ext==L".7z"||ext==L".rar"||ext==L".zipx"||ext==L".tar"||ext==L".jar"||ext==L".apk";
}
// 固实 7Z 和 RAR 内的文本一次解码，整组校验成功后再返回命中项。
inline vector<bool> matching(const Archive& a,const S& term,Stats& stats){
 vector<bool> selected(a.files.size()),hits(a.files.size());
 unique_ptr<ZipReader> zip;
 for(size_t i=0;i<a.files.size();++i){
  checkpoint();auto& e=a.files[i];
  if(e.dir||e.link||!e.size||!textFile(lower(P(e.name).extension().wstring())))continue;
  if(e.enc||e.size>(2u<<20)){++stats.skipped;continue;}
  if(a.seven||a.rar){selected[i]=true;continue;}
  try{
   if(a.fast){
    if(!zip)zip=make_unique<ZipReader>(a.file);
    string bytes(reinterpret_cast<const char*>(zip->read(e)),size_t(e.size));
    hits[i]=lower(decodeText(bytes)).find(term)!=S::npos;
   }else{
    Preview p;preview(a,e,p);hits[i]=lower(std::move(p.text)).find(term)!=S::npos;
   }
  }catch(const bad_alloc&){throw;}
  catch(...){checkpoint();++stats.skipped;}
 }
 if(a.seven||a.rar){
  ifstream source(a.file,ios::binary);check(bool(source),L"无法读取压缩包。");
  string bytes;
  auto match=[&](size_t i,const unsigned char* data,size_t n){
   bytes.append(reinterpret_cast<const char*>(data),n);
   if(bytes.size()==a.files[i].size){
    hits[i]=lower(decodeText(bytes)).find(term)!=S::npos;
    bytes.clear();
   }
  };
  if(a.seven)fengzip::seven::extract(source,*a.seven,selected,match,checkpoint);
  else try{fengzip::rar::extract(source,*a.rar,selected,match,checkpoint);}
  catch(const fengzip::rar::Unsupported&){
   // 未支持的旧过滤器按原方式逐项预览，不保留只校验了一半的结果。
   for(size_t i=0;i<selected.size();++i)if(selected[i]){
    checkpoint();Preview p;preview(a,a.files[i],p);
    hits[i]=lower(std::move(p.text)).find(term)!=S::npos;
   }
  }
 }
 return hits;
}
inline void scan(const P& folder,S term,bool recursive,Stats& stats,const function<void(Hit)>& emit,bool content=false){
 auto first=term.find_first_not_of(L" \t");
 check(first!=S::npos,L"请输入文件名或扩展名。");
 term=lower(term.substr(first,term.find_last_not_of(L" \t")-first+1));
 check(!folder.empty()&&folder.is_absolute()&&fs::is_directory(folder),L"请选择有效的搜索文件夹。");
 auto attrs=GetFileAttributesW(folder.c_str());
 check(attrs!=INVALID_FILE_ATTRIBUTES&&!(attrs&FILE_ATTRIBUTE_REPARSE_POINT),L"请选择实际文件夹，不要选择目录链接。");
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
   Archive a;
   try{a=inspect(file);}
   catch(const bad_alloc&){throw;}
   catch(...){checkpoint();++stats.skipped;continue;}
   if(a.locked){++stats.locked;continue;}
   vector<bool> hits;
   if(content){
    try{hits=matching(a,term,stats);}
    catch(const bad_alloc&){throw;}
    catch(...){checkpoint();++stats.skipped;continue;}
   }
   shared_ptr<const Source> source;
   for(size_t i=0;i<a.files.size();++i){
    checkpoint();
    const auto& e=a.files[i];
    if(e.dir||e.link)continue;
    auto pos=e.name.find_last_of(L"\\/");
    if(content?!hits[i]:lower(e.name.substr(pos==S::npos?0:pos+1)).find(term)==S::npos)continue;
    // 限制结果行数和路径占用，防止宽泛搜索挤占过多内存。
    chars+=e.name.size()+(source?0:file.native().size());
    if(count>=10000||chars>8*1024*1024){stats.limited=true;return;}
    if(!source)source=make_shared<Source>(Source{file,a.diskSize,a.modified});
    emit({source,e.name,e.size,(int)i,e.enc});++count;
   }
  }while(FindNextFileW(find.h,&data));
  if(GetLastError()!=ERROR_NO_MORE_FILES)++stats.skipped;
 }
}
inline Archive reopen(const Hit& hit){
 const auto& src=*hit.source;
 constexpr auto changed=L"压缩包已变化，请重新搜索。";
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
 // 兼容引擎按名称提取，重名时不能保证只返回所选项。
 if(a.fast||a.seven||a.rar)return;
 auto name=lower(hit.name);
 for(size_t i=0;i<a.files.size();++i)
  if(i!=size_t(hit.index)&&lower(a.files[i].name)==name)throw S(L"包内存在重名项，请打开原包核对。");
}
} // namespace archiveSearch
