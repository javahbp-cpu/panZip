#pragma once
namespace rarWin {
inline Archive inspect(const P& path,int cp){
 Archive a;a.file=path;a.diskSize=fs::file_size(path);a.modified=fs::last_write_time(path);
 ifstream in(path,ios::binary);check(bool(in),L"无法读取 RAR 文件。");
 auto index=make_shared<fengzip::rar::Archive>(fengzip::rar::inspect(in,a.diskSize,checkpoint));
 a.bytes=index->total;a.cp=cp;
 set<S> names;
 for(auto& f:index->files){
  checkpoint();Entry e;
  if(f.unicode.empty()){
   // RAR5 和带 Unicode 标记的旧包固定按 Unicode 读取。
   UINT encoding=f.legacyEncoding?(cp?UINT(cp):936u):CP_UTF8;
   fengzip::rar::support(MultiByteToWideChar(encoding,MB_ERR_INVALID_CHARS,f.name.data(),int(f.name.size()),nullptr,0)>0);
   e.name=decode(f.name,encoding);
  }else e.name.assign(f.unicode.begin(),f.unicode.end());
  replace(e.name.begin(),e.name.end(),L'/',L'\\');
  check(safePath(e.name)&&names.insert(lower(e.name)).second,L"RAR 内含不安全或重复的路径。");
  e.dir=f.directory;e.size=f.size;e.packed=f.packed;e.offset=f.offset;e.crc=f.crc;e.hasCrc=!f.directory;
  if(!f.directory)e.method=f.method?(index->five?L"RAR5":L"RAR3"):L"Store";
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
 }
 a.rar=std::move(index);return a;
}
} // namespace rarWin
