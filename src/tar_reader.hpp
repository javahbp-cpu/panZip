#pragma once
#include "gzip_stream.hpp"
namespace tarStream {
using Byte=unsigned char;
using Sink=deflateStream::Sink;
inline void valid(bool ok){check(ok,L"TAR 目录不完整或格式错误。");}
inline U number(string_view text,unsigned radix=8){
 U value=0;
 if(radix==8&&!text.empty()&&(Byte(text.front())&128)){
  valid(Byte(text.front())==128);text.remove_prefix(1);
  for(Byte c:text){valid(value<=(U(INT64_MAX)-c)/256);value=value*256+c;}
  return value;
 }
 if(radix==8){
  while(!text.empty()&&(text.front()==' '||!text.front()))text.remove_prefix(1);
  while(!text.empty()&&(text.back()==' '||!text.back()))text.remove_suffix(1);
 }else valid(!text.empty());
 for(unsigned char c:text){
  auto digit=unsigned(c-'0');valid(digit<radix&&value<=(U(INT64_MAX)-digit)/radix);value=value*radix+digit;
 }
 return value;
}
inline U windowsTime(U seconds){
 if(seconds>UINT64_C(253402300799))return 0;
 return (seconds+11644473600ull)*10000000;
}
inline S displayTime(U stamp){
 FILETIME t{DWORD(stamp),DWORD(stamp>>32)},local{};SYSTEMTIME st{};
 if(!stamp||!FileTimeToLocalFileTime(&t,&local)||!FileTimeToSystemTime(&local,&st))return {};
 wchar_t buf[30];swprintf(buf,30,L"%04u-%02u-%02u %02u:%02u:%02u",st.wYear,st.wMonth,st.wDay,st.wHour,st.wMinute,st.wSecond);
 return buf;
}
inline S pathText(string_view name,int cp){
 valid(!name.empty()&&name.size()<=131072&&name.find('\0')==string_view::npos);
 auto text=cp?zipDirectory::strictName(name,cp):zipDirectory::fileName(name,false,{});
 if(text.empty()&&!cp)text=zipDirectory::strictName(name,decodeIO::channel?panZipLocale::resolve(CP_ACP):GetACP());
 valid(!text.empty());replace(text.begin(),text.end(),L'/',L'\\');
 size_t pos=0;while(text.compare(pos,2,L".\\")==0)pos+=2;
 if(pos)text.erase(0,pos);
 return text;
}
struct Overrides{
 string path;
 optional<U> size,modified;
 bool pending=false;
};
inline void pax(string_view bytes,Overrides& next,bool global){
 while(!bytes.empty()){
  auto space=bytes.find(' ');valid(space<12);
  U n=number(bytes.substr(0,space),10);
  valid(n>space+3&&n<=bytes.size()&&bytes[n-1]=='\n');
  auto record=bytes.substr(space+1,n-space-2);
  auto split=record.find('=');valid(split!=string_view::npos&&split);
  auto key=record.substr(0,split),v=record.substr(split+1);
  check(key!="linkpath"&&!key.starts_with("GNU.sparse")&&key!="SCHILY.realsize"&&key!="SCHILY.filetype",
        L"不支持提取 TAR 链接、设备或稀疏条目。");
  if(key=="path"){valid(!global&&!v.empty());next.path=v;}
  else if(key=="size"){valid(!global);next.size=number(v,10);}
  else if(key=="mtime"&&!global&&!v.empty()&&v.front()!='-')next.modified=number(v.substr(0,v.find('.')),10);
  bytes.remove_prefix(n);
 }
}
using Begin=function<void(Entry,U)>;
class Parser{
 int cp;
 Begin begin;
 Sink write;
 array<char,512> head{};
 size_t used=0;
 U left=0;
 unsigned padding=0,zeros=0;
 char meta=0;
 string data;
 Overrides next;
 void endMeta(){
  if(meta=='L'){
   while(!data.empty()&&!data.back())data.pop_back();
   valid(!data.empty());next.path=std::move(data);
  }else pax(data,next,meta=='g');
  if(meta!='g')next.pending=true;
  meta=0;data.clear();
 }
 void start(){
  string_view h(head.data(),head.size());
  if(h.find_first_not_of('\0')==string_view::npos){++zeros;return;}
  valid(!zeros);
  unsigned sum=0;int legacy=0;
  for(unsigned i=0;i<512;i++){
   Byte c=(i>=148&&i<156)?32:Byte(head[i]);sum+=c;legacy+=static_cast<signed char>(c);
  }
  auto crc=number(h.substr(148,8));valid(crc==sum||(legacy>=0&&crc==unsigned(legacy)));
  auto text=[&](size_t at,size_t length){
   auto v=h.substr(at,length);return string(v.substr(0,v.find('\0')));
  };
  auto size=number(h.substr(124,12));char type=head[156];
  if(type=='x'||type=='g'||type=='L'){
   valid(size&&size<=(2u<<20));left=size;padding=unsigned((512-left%512)%512);
   meta=type;data.clear();data.reserve(size_t(size));return;
  }
  check(!type||type=='0'||type=='5'||type=='7',L"此 TAR 包含链接、设备或不支持的项目，已停止。");
  auto raw=text(0,100);
  if(!next.path.empty())raw=next.path;
  else if(h.substr(257,6)==string_view("ustar\0",6)){
   auto prefix=text(345,155);if(!prefix.empty())raw=prefix+"/"+raw;
  }
  auto name=pathText(raw,next.path.empty()?cp:0);
  bool dir=type=='5'||name.ends_with(L"\\");
  if(dir&&name.ends_with(L"\\"))name.pop_back();
  left=next.size.value_or(size);padding=unsigned((512-left%512)%512);
  valid(!dir||left==0);
  auto time=next.modified?*next.modified:Byte(head[136])==255?0:number(h.substr(136,12));
  next={};
  if(dir&&(name.empty()||name==L"."))return;
  check(safePath(name),L"发现不安全的 TAR 路径。");
  Entry entry;entry.name=std::move(name);entry.size=left;entry.packed=left;entry.dir=dir;entry.method=L"Tar";
  auto stamp=windowsTime(time);entry.stamp=displayTime(stamp);
  begin(std::move(entry),stamp);
 }
public:
 Parser(int codePage,Begin entry,Sink sink):cp(codePage),begin(std::move(entry)),write(std::move(sink)){}
 void feed(const Byte* p,DWORD length){
  while(length){
   checkpoint();DWORD n;
   if(left){
    n=DWORD(min<U>(length,left));left-=n;
    if(meta){data.append(reinterpret_cast<const char*>(p),n);if(!left)endMeta();}
    else if(write)write(p,n);
   }else if(padding){
    n=min<DWORD>(length,padding);padding-=n;
   }else if(zeros>=2){
    valid(all_of(p,p+length,[](Byte c){return !c;}));return;
   }else{
    n=DWORD(min<size_t>(length,head.size()-used));memcpy(head.data()+used,p,n);used+=n;
    if(used==head.size()){used=0;start();}
   }
   p+=n;length-=n;
  }
 }
 void finish(){valid(zeros>=2&&!used&&!padding&&!left&&!meta&&!next.pending);}
};
inline S codec(const P& path){
 auto ext=lower(path.extension().wstring());
 if(ext==L".tar")return L"tar";
 if(ext==L".gz"||ext==L".tgz")return L"gzip";
 if(ext==L".xz"||ext==L".txz")return L"xz";
 if(ext==L".zst")return L"zstd";
 if(ext==L".tlz"||ext==L".lzma")return L"lzma";
 return L"bzip2";
}
inline vector<S> streamArgs(const P& file){
 return {L"x",L"-t"+codec(file),L"-so",L"-bse0",L"-bsp0",L"--",file.wstring()};
}
inline void read(const Archive& a,const Begin& begin,const Sink& write){
 auto type=codec(a.file);
 Parser parser(a.cp,begin,write);
 Sink push=[&](const Byte* p,DWORD bytes){parser.feed(p,bytes);};
 if(type==L"tar"||type==L"gzip"){
  Handle input(decodeIO::input(a.file,FILE_FLAG_SEQUENTIAL_SCAN));
  LARGE_INTEGER size{};
  check(input.h!=INVALID_HANDLE_VALUE&&GetFileSizeEx(input,&size)&&U(size.QuadPart)==a.diskSize,L"压缩包已改变或无法读取。");
  if(type==L"tar"){
   vector<Byte> buf(512u<<10);
   for(U left=a.diskSize;left;){
    checkpoint();DWORD n=DWORD(min<U>(left,buf.size()));readExact(input,buf.data(),n);push(buf.data(),n);left-=n;
   }
  }else if(!layered(a.file)){
   auto meta=gzipStream::read(input,a.diskSize,write?write:Sink([](const Byte*,DWORD){}));
   Entry e;e.size=meta.size;e.packed=a.diskSize;e.crc=meta.crc;e.hasCrc=meta.members==1;e.method=L"GZip";
   e.name=meta.name.empty()?a.file.stem().native():pathText(meta.name,a.cp);
   check(safePath(e.name)&&e.name.find(L'\\')==S::npos,L"GZIP 原始文件名不安全。");
   auto stamp=meta.mtime?windowsTime(meta.mtime):0;e.stamp=displayTime(stamp);
   begin(std::move(e),stamp);return;
  }else gzipStream::read(input,a.diskSize,push);
 }else{
  // 外层编码交给内置组件。通过管道将字节送进同一 TAR 解析器，避免额外的中间包。
  if(decodeIO::channel)success(decodeIO::receive(decodeIO::Op::Tar,0,push));
  else success(engine(streamArgs(a.file),false,{},0,{},false,push));
 }
 parser.finish();
}
inline Archive inspect(const P& file,int cp){
 Archive a;a.file=file;a.cp=cp;a.tar=true;tie(a.diskSize,a.modified)=decodeIO::info(file);
 if(decodeJob::enabled)decodeJob::scan(a);
 else{
  U chars=0;bool shared=layered(file);
  read(a,[&](Entry e,U){
   chars+=e.name.size();
   check(a.files.size()<524288&&chars<=(32u<<20)&&e.size<=INT64_MAX-a.bytes,L"TAR 目录或文件过大。");
   e.sharedPacked=shared;a.bytes+=e.size;a.files.push_back(std::move(e));
  },{});
 }
 archiveNames::inspect(a,true,L"TAR 包中存在重名路径。");
 return a;
}
inline void extract(const Archive& a,const vector<const Entry*>& list,const P& root,bool test,string* preview=nullptr,
                    const function<void(size_t,const Byte*,size_t)>& visit={},outputFiles::SpaceGuard* space=nullptr){
 archiveNames::Destinations paths(root,a,list,test);
 vector<bool> selected(a.files.size());
 for(auto entry:list)selected[size_t(entry-a.files.data())]=true;
 Handle dest;U stamp=0,remaining=0;size_t index=0;bool active=false;
 auto close=[&](){
  valid(!remaining);
  if(dest.h&&dest.h!=INVALID_HANDLE_VALUE){
   FILETIME ft{DWORD(stamp),DWORD(stamp>>32)};if(stamp)SetFileTime(dest,nullptr,nullptr,&ft);
   dest.close();
  }
 };
 auto open=[&](const Entry& entry){
  remaining=entry.size;
  if(test)return;
  if(space)space->admit();
  auto path=paths.path(entry);decodeIO::directories(entry.dir?path:path.parent_path());
  if(entry.dir)return;
  dest.h=decodeIO::output(&entry,path,GENERIC_WRITE,FILE_FLAG_SEQUENTIAL_SCAN);
  check(dest.h!=INVALID_HANDLE_VALUE,L"无法创建文件："+entry.name);
 };
 bool single=codec(a.file)==L"gzip"&&!layered(a.file);
 if(single){valid(a.files.size()==1);active=selected[0];if(active)open(a.files[0]);}
 workers=1;
 read(a,[&](Entry actual,U time){
  if(single)stamp=time;
  close();valid(index<a.files.size());auto& entry=a.files[index];
  check(actual.name==entry.name&&actual.size==entry.size&&actual.dir==entry.dir&&actual.crc==entry.crc,L"压缩包已变化，请重新打开。");
  stamp=time;active=selected[index++];
  if(active&&!single)open(entry);
 },[&](const Byte* data,DWORD n){
  if(!active)return;
  valid(remaining>=n);remaining-=n;
  if(visit)visit(single?0:index-1,data,n);
  else if(preview)preview->append(reinterpret_cast<const char*>(data),n);
  else{
   if(!test){if(space)space->admit(n);DWORD wrote;check(WriteFile(dest,data,n,&wrote,nullptr)&&wrote==n,L"写入文件失败，请检查剩余空间。");}
   doneBytes+=n;
  }
 });
 close();valid(index==a.files.size());
}
} // namespace tarStream
