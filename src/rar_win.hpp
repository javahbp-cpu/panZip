#pragma once
#include "rar_crypto.hpp"
namespace rarWin {
inline P volumeName(const P& first,size_t i){
 if(!i)return first;
 auto part=menu::part(first);
 if(part.number)return first.parent_path()/part.name(unsigned(i+1));
 // 老式命名从 .rar 接到 .r00，.r99 之后是 .s00。
 --i;check(i<900,L"RAR 分卷编号超出范围。");
 P p=first;return p.replace_extension(S(1,wchar_t(L'r'+i/100))+to_wstring(100+i%100).substr(1));
}
inline void regular(const P& file){
 if(decodeIO::channel){decodeIO::volume(file);return;}
 DWORD attrs=GetFileAttributesW(file.c_str());
 check(attrs!=INVALID_FILE_ATTRIBUTES,L"缺少 RAR 分卷或无法读取："+file.filename().wstring());
 check(!(attrs&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),L"RAR 分卷不能是文件夹或链接。");
}
inline Archive inspect(const P& path,int cp,Key key,unsigned parts,BrowsePage* page=nullptr){
 Archive a;a.file=path;a.cp=cp;a.key=key;
 auto index=make_shared<fengzip::rar::Archive>();
 auto append=[&](fengzip::rar::Item& f){
  checkpoint();Entry e;e.enc=f.crypt.enabled;
  if(f.unicode.empty()){
   // RAR5 和带 Unicode 标记的旧包固定按 Unicode 读取。
   UINT encoding=f.legacyEncoding?(cp?UINT(cp):936u):CP_UTF8;
   if(f.legacyEncoding&&!cp&&zipDirectory::fourByteName(f.name))encoding=54936;
   e.name=zipDirectory::strictName(f.name,encoding);
   fengzip::rar::support(!e.name.empty());
  }else e.name.assign(f.unicode.begin(),f.unicode.end());
  replace(e.name.begin(),e.name.end(),L'/',L'\\');
  check(safePath(e.name),L"RAR 内含不安全的路径。");
  e.dir=f.directory;e.size=f.size;e.packed=f.packed;e.offset=f.offset;e.crc=f.crc;e.hasCrc=f.hasCrc&&!f.directory;
  if(!f.directory)e.method=f.method?(index->five?L"RAR5":f.version<20?L"RAR1":f.version<29?L"RAR2":L"RAR3"):L"Store";
  FILETIME local{},utc{DWORD(f.mtime),DWORD(f.mtime>>32)};
  SYSTEMTIME time{};
  if(f.dos){
   time.wYear=WORD(1980+(f.dos>>25));time.wMonth=WORD((f.dos>>21)&15);time.wDay=WORD((f.dos>>16)&31);
   time.wHour=WORD((f.dos>>11)&31);time.wMinute=WORD((f.dos>>5)&63);time.wSecond=WORD((f.dos&31)*2);
   if(SystemTimeToFileTime(&time,&local)&&LocalFileTimeToFileTime(&local,&utc))
    f.mtime=U(utc.dwLowDateTime)|(U(utc.dwHighDateTime)<<32);
  }
  if(f.mtime&&FileTimeToLocalFileTime(&utc,&local)&&FileTimeToSystemTime(&local,&time)){
   wchar_t text[40];
   swprintf(text,40,L"%04u-%02u-%02u %02u:%02u:%02u",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond);
   e.stamp=text;
  }
  a.files.push_back(std::move(e));
 };
 auto poll=[&]{
  checkpoint();
  // 分卷的最后一项还可能追加数据，等下一项出现后才把已完整的首屏交给窗口。
  if(page&&a.files.empty()&&index->files.size()>BrowsePage::rows){
   for(size_t i=0;i<BrowsePage::rows;i++)append(index->files[i]);
   page->offer(a);
  }
 };
 auto open=rarCrypto::session(key);
 try{
  do{
   auto file=volumeName(path,index->volumes);regular(file);
   auto [size,modified]=decodeIO::info(file);
   if(!index->volumes){a.diskSize=size;a.modified=modified;}
   a.rarVolumes.emplace_back(size,modified);
   decodeIO::Stream in(file);check(bool(in),L"无法读取 RAR 文件。");
   fengzip::rar::appendVolume(*index,in,size,poll,open);
  }while(index->more);
  if(parts)check(parts>1&&parts==index->volumes,L"RAR 分卷数与目录不符，请检查分卷是否齐全。");
 }catch(const fengzip::rar::Locked&){a.files.clear();a.locked=true;return a;}
 catch(const fengzip::rar::Invalid&){
  if(index->headerEncrypted)throw S(L"RAR 密码不正确或加密目录已损坏。");
  throw;
 }
 a.bytes=index->total;
 a.files.reserve(index->files.size());
 for(size_t i=a.files.size();i<index->files.size();++i)append(index->files[i]);
 archiveNames::inspect(a,true,L"RAR 内含重复的路径。");
 a.rar=std::move(index);return a;
}
// 单卷、非固实 RAR5 的各文件互不依赖。按原始顺序分段，避免逐文件抢任务和来回寻道。
inline vector<vector<bool>> groups(const fengzip::rar::Archive& a,const vector<bool>& selected,U available){
 fengzip::rar::require(selected.size()==a.files.size());
 if(!a.five||a.volumes!=1||a.headerEncrypted||a.total<(4u<<20))return {};
 U total=0,largest=0,longest=0;
 size_t files=0;
 for(size_t i=0;i<a.files.size();++i){
  checkpoint();
  const auto& f=a.files[i];
  if(!selected[i]||f.directory)continue;
  if(f.solid||f.crypt.enabled||!f.parts.empty())return {};
  if(!f.method||!f.size)continue;
  total+=f.size;++files;longest=max(longest,f.size);
  // 字典按页分配，另留空间给过滤器、输入缓冲与页表。
  largest=max<U>(largest,min<U>(f.size,f.dictionary)+(12u<<20));
 }
 auto count=streamWorkers(files,total,longest,largest,available);
 if(count<2)return {};
 vector<vector<bool>> result;
 U bytes=0;
 for(size_t i=0;i<a.files.size();++i){
  const auto& f=a.files[i];
  if(!selected[i]||f.directory)continue;
  // 先除再乘，避免超大 RAR 声明的长度乘以线程数时溢出。
  auto k=result.size();
  if(k<count&&bytes>=total/count*k+(total%count*k+count-1)/count)
   result.emplace_back(a.files.size(),false);
  result.back()[i]=true;
  if(f.method)bytes+=f.size;
 }
 return result;
}
inline void extract(istream& first,const Archive& a,const vector<bool>& selected,const fengzip::rar::Writer& write,
                    const fengzip::rar::Poll& poll=checkpoint){
 decodeIO::Stream next;size_t active=SIZE_MAX;
 auto volume=[&](size_t i)->istream&{
  if(active!=i){
   auto file=volumeName(a.file,i);regular(file);
   auto [size,modified]=a.rarVolumes.at(i);
   check(decodeIO::info(file)==make_pair(size,modified),L"RAR 分卷已变化，请重新打开。");
   if(i){next.open(file);check(bool(next),L"无法读取 RAR 分卷。");}
   active=i;
  }
  if(i)return next;
  return first;
 };
 try{
  auto beforeGrow=[&]{
   poll();
   MEMORYSTATUSEX mem{};mem.dwLength=sizeof(mem);
   if(GlobalMemoryStatusEx(&mem)){
    auto reserve=min<U>(mem.ullTotalPhys/8,512ull<<20);
    check(mem.ullAvailPhys>reserve&&mem.ullAvailPageFile>(16ull<<20),L"可用内存不足，无法继续扩大 RAR 字典。");
   }
  };
  fengzip::rar::extract(first,*a.rar,selected,write,poll,rarCrypto::session(a.key),volume,beforeGrow);
 }catch(const fengzip::rar::Unsupported&){throw;}
 catch(const std::runtime_error&){
  if(a.key&&!a.rar->five)throw S(L"RAR 密码不正确或数据损坏。");
  throw;
 }
}
} // namespace rarWin
