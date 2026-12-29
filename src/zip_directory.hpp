#pragma once
// 普通 ZIP 直接读中央目录。支持单卷 ZIP64 的计数、长度与偏移。未知额外字段、特殊编码等仍交给原有兼容路径。
namespace zipDirectory {
inline unsigned word(const unsigned char* p){return unsigned(p[0])|(unsigned(p[1])<<8);}
inline DWORD dword(const unsigned char* p){return word(p)|(DWORD(word(p+2))<<16);}
inline U qword(const unsigned char* p){return dword(p)|(U(dword(p+4))<<32);}
inline S strictName(string_view text,UINT cp){
 int n=MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),nullptr,0);
 if(n<=0)return {};
 S name(n,0);
 if(MultiByteToWideChar(cp,MB_ERR_INVALID_CHARS,text.data(),int(text.size()),name.data(),n)!=n)return {};
 return name;
}
// 老 ZIP 常省略 UTF-8 标志。逐项识别，避免一项 GBK 改变同包内其他文件名。
inline S fileName(string_view raw,bool utf,string_view unicode){
 if(!utf&&!unicode.empty()){
  auto name=strictName(unicode,CP_UTF8);
  if(!name.empty())return name;
 }
 auto name=strictName(raw,CP_UTF8);
 if(utf||!name.empty())return name;
 name=strictName(raw,936);
 if(none_of(name.begin(),name.end(),[](wchar_t c){return c>=0x4e00&&c<=0x9fff;}))return {};
 // 拒绝替换字符和有损映射。不确定时仍让兼容引擎处理。
 string roundtrip(raw.size(),0);BOOL used=FALSE;
 auto n=WideCharToMultiByte(936,WC_NO_BEST_FIT_CHARS,name.data(),int(name.size()),
                            roundtrip.data(),int(roundtrip.size()),nullptr,&used);
 if(used||n!=int(raw.size())||roundtrip!=raw)return {};
 return name;
}
inline optional<Archive> read(const P& file,BrowsePage* page=nullptr){
 Archive a;a.file=file;a.diskSize=fs::file_size(file);a.modified=fs::last_write_time(file);
 if(a.diskSize<22||a.diskSize>INT64_MAX)return {};
 ifstream in(file,ios::binary);
 unsigned char end[22];
 if(!in.seekg(streamoff(a.diskSize-22)).read(reinterpret_cast<char*>(end),22)||
    dword(end)!=0x06054b50||dword(end+4)||word(end+20))return {};
 U count=word(end+10),offset=dword(end+16),bytes=dword(end+12);
 U limit=a.diskSize-22;
 if(word(end+8)!=count)return {};
 if(count==UINT16_MAX||offset==UINT32_MAX||bytes==UINT32_MAX||offset+bytes!=limit){
  // 分卷仍交给兼容引擎。普通字段未使用哨兵时必须与 ZIP64 记录一致。
  unsigned char record[76];
  if(limit<sizeof(record))return {};
  limit-=sizeof(record);
  if(!in.seekg(streamoff(limit)).read(reinterpret_cast<char*>(record),sizeof(record))||
     dword(record)!=0x06064b50||qword(record+4)!=44||qword(record+16)||
     qword(record+24)!=qword(record+32)||dword(record+56)!=0x07064b50||
     dword(record+60)||qword(record+64)!=limit||dword(record+72)!=1)return {};
  if((count!=UINT16_MAX&&count!=qword(record+32))||
     (bytes!=UINT32_MAX&&bytes!=qword(record+40))||
     (offset!=UINT32_MAX&&offset!=qword(record+48)))return {};
  count=qword(record+32);bytes=qword(record+40);offset=qword(record+48);
 }
 if(!count||bytes>limit||offset!=limit-bytes)return {};
 check(count<=fengzip::zipEntries&&bytes<=fengzip::zipDirectoryBytes,L"ZIP 条目过多或中央目录过大。");
 if(bytes<46*count)return {};
 auto buf=make_unique_for_overwrite<unsigned char[]>(size_t(bytes));
 if(!in.seekg(streamoff(offset)))return {};
 // 大目录先读一小段，首屏交给窗口后再分块读完。普通解压和测试仍一次读全。
 size_t loaded=0;
 bool first=page&&count>BrowsePage::rows;
 auto ensure=[&](size_t end){
  if(end>bytes)return false;
  if(end<=loaded)return true;
  size_t chunk=first?64u<<10:page?1u<<20:size_t(bytes);
  size_t next=min(size_t(bytes),max(end,loaded+chunk));
  if(!in.read(reinterpret_cast<char*>(buf.get()+loaded),streamsize(next-loaded)))return false;
  loaded=next;return true;
 };
 a.files.reserve(count);vector<pair<DWORD,unsigned>> names;S folded;names.reserve(count);size_t pos=0;
 for(unsigned i=0;i<count;++i){
  checkpoint();
  if(!ensure(pos+46))return {};
  auto p=buf.get()+pos;
  unsigned flags=word(p+8),method=word(p+10),n=word(p+28),extra=word(p+30);
  if(dword(p)!=0x02014b50||(flags&~0x80eu)||(method!=0&&method!=8)||!n||
     !ensure(pos+46+n+extra)||word(p+32)||word(p+34))return {};
  Entry e;e.offset=dword(p+42);e.packed=dword(p+20);e.size=dword(p+24);
  string_view raw(reinterpret_cast<const char*>(p+46),n),unicode;
  bool needs64=e.size==UINT32_MAX||e.packed==UINT32_MAX||e.offset==UINT32_MAX;
  for(unsigned j=0;j<extra;){
   if(extra-j<4)return {};
   auto field=p+46+n+j;
   unsigned id=word(field),len=word(field+2);
   if(len>extra-j-4)return {};
   if(id==1&&needs64){
    // 扩展字段只包含超出 32 位的项目，顺序固定。
    unsigned used=0;
    for(auto value:{&e.size,&e.packed,&e.offset})if(*value==UINT32_MAX){
     if(len-used<8)return {};
     *value=qword(field+4+used);used+=8;
    }
    if(used!=len)return {};
    needs64=false;
   }else if(id==0x7075){
    // Info-ZIP Unicode Path 仅在版本和原始文件名 CRC 均匹配时有效。
    if(len>5&&field[4]==1&&dword(field+5)==libdeflate_crc32(0,raw.data(),raw.size())){
     if(!unicode.empty())return {};
     unicode=string_view(reinterpret_cast<const char*>(field+9),len-5);
    }
   }else if(id==10&&len==32&&dword(field+8)==0x00180001&&e.stamp.empty()){
    FILETIME ft{dword(field+12),dword(field+16)},local;SYSTEMTIME t{};
    if(!FileTimeToLocalFileTime(&ft,&local)||!FileTimeToSystemTime(&local,&t))return {};
    wchar_t stamp[32];
    swprintf(stamp,32,L"%04u-%02u-%02u %02u:%02u:%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
    e.stamp=stamp;
   }else return {};
   j+=4+len;
  }
  if(needs64||e.offset>offset||e.packed>offset-e.offset||30ull+n>offset-e.offset-e.packed)return {};
  check(e.size<=INT64_MAX-a.bytes,L"ZIP 文件大小异常。");
  DWORD attr=dword(p+38);
  auto kind=(attr>>16)&0170000;
  check(!(attr&FILE_ATTRIBUTE_REPARSE_POINT)&&(!kind||kind==0100000||kind==0040000),L"ZIP 中包含链接或特殊文件。");
  e.name=fileName(raw,flags&0x800,unicode);
  if(e.name.empty())return {};
  replace(e.name.begin(),e.name.end(),L'/',L'\\');
  e.dir=e.name.ends_with(L"\\");
  if(e.dir)e.name.pop_back();
  if((e.dir&&(e.size||e.packed))||(!e.dir&&((attr&FILE_ATTRIBUTE_DIRECTORY)||kind==0040000)))return {};
  if(e.name.starts_with(L".\\"))return {};
  check(safePath(e.name),L"发现不安全的 ZIP 路径。");
  folded=e.name;CharLowerBuffW(folded.data(),DWORD(folded.size()));
  names.emplace_back(libdeflate_crc32(0,folded.data(),folded.size()*sizeof(wchar_t)),i);
  e.hasCrc=true;e.crc=dword(p+16);e.method=method?L"Deflate":L"Store";
  unsigned date=word(p+14),time=word(p+12);
  if(date&&e.stamp.empty()){
   wchar_t stamp[32];
   swprintf(stamp,32,L"%04u-%02u-%02u %02u:%02u:%02u",1980+(date>>9),(date>>5)&15,date&31,time>>11,(time>>5)&63,(time&31)*2);
   e.stamp=stamp;
  }
  a.bytes+=e.size;a.files.push_back(std::move(e));pos+=46+n+extra;
  if(first&&a.files.size()==BrowsePage::rows){page->offer(a);first=false;}
 }
 if(pos!=bytes)return {};
 // 只排序定长键和原始序号，避免同时保留几十万份小写路径。键相同必须再核对完整路径。
 sort(names.begin(),names.end());
 for(size_t i=0;i<names.size();){
  auto end=i+1;
  while(end<names.size()&&names[end].first==names[i].first)++end;
  if(end==i+1){++i;continue;}
  map<S,unsigned> group;
  for(;i<end;++i){
   checkpoint();auto id=names[i].second;
   auto [it,unique]=group.emplace(lower(a.files[id].name),id);
   if(!unique){
    a.nameClashes=true;
    a.files[id].nameClash=a.files[it->second].nameClash=true;
   }
  }
 }
 a.fast=!a.nameClashes;return a;
}
}
