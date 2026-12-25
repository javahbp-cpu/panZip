#pragma once
#include <windows.h>
#include <winioctl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <gdiplus.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <thread>
#include <mutex>
#include <atomic>
#include <map>
#include <set>
#include <algorithm>
#include <memory>
#include <exception>
#include <functional>
#include "libdeflate.h"
#include "shell_actions.hpp"
#include "parallel.hpp"
#include "seven.hpp"
using namespace std;
namespace fs=std::filesystem;
using P=fs::path;
using S=wstring;
using U=uint64_t;
P home,engineDir,executable;
function<void()> ensureEngine=[]{};
atomic_bool cancelTask=false,pausedTask=false;
atomic<U> doneBytes=0, totalBytes=0;
atomic<int> workers=0;
unsigned requestedThreads=0;
S lower(S x){CharLowerBuffW(x.data(),(DWORD)x.size());return x;}
S decode(const string& x,UINT cp=CP_UTF8){
 int n=MultiByteToWideChar(cp,0,x.data(),int(x.size()),nullptr,0);
 S s(n,0); if(n)MultiByteToWideChar(cp,0,x.data(),int(x.size()),s.data(),n);return s;
}
S sizeText(U n){
 if(n<1024)return to_wstring(n)+L" B";
 double x=double(n);int k=0;while(x>=1024&&k<4){x/=1024;k++;}
 wchar_t buf[48];swprintf(buf,48,L"%.1f %ls",x,(const wchar_t*[]){L"B",L"KB",L"MB",L"GB",L"TB"}[k]);return buf;
}
void check(bool ok,S reason){if(!ok)throw reason;}
void check(bool ok,const wchar_t* reason){if(!ok)throw S(reason);}
void checkpoint(){
 // 暂停只在内置解码器的安全边界生效，取消始终优先。
 while(pausedTask&&!cancelTask)Sleep(40);
 check(!cancelTask,L"操作已取消");
}
struct Handle {
 HANDLE h=nullptr;
 Handle(HANDLE x=nullptr):h(x){}
 Handle(const Handle&)=delete;
 operator HANDLE()const{return h;}
 void close(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=nullptr;}
 ~Handle(){close();}
};
S quote(S s){
 check(s.find(L'"')==S::npos,L"文件名不合法");
 size_t n=0;for(auto i=s.rbegin();i!=s.rend()&&*i=='\\';++i)n++;
 return L"\""+s+S(n,L'\\')+L"\"";
}
struct Secret{
 S value;
 ~Secret(){if(!value.empty())SecureZeroMemory(value.data(),value.size()*sizeof(wchar_t));}
};
using Key=shared_ptr<Secret>;
string utf8(const S& s){
 string r(WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),nullptr,0,nullptr,nullptr),0);
 if(!r.empty())WideCharToMultiByte(CP_UTF8,0,s.data(),int(s.size()),r.data(),int(r.size()),nullptr,nullptr);return r;
}
struct Reply{DWORD code;string data;};
// 参数直接传给引擎，不经过 shell。密码由引擎的图形对话框接收。
Reply engine(vector<S> args,bool gui=false,P dir={},size_t limit=96ull<<20,Key key={},bool tar=false){
 if(!tar)ensureEngine();
 P app=engineDir/(gui?L"7zG.exe":L"7z.exe");
 if(tar){wchar_t sys[MAX_PATH];GetSystemDirectoryW(sys,MAX_PATH);app=P(sys)/L"tar.exe";
  check(fs::is_regular_file(app),L"此系统没有内置 tar.exe，无法创建 ISO 镜像。可改用 ZIP 或 7Z。");
 }
 if(key){
  check(!gui&&!tar&&!key->value.empty()&&key->value.size()<=512&&key->value.find_first_of(L"\r\n")==S::npos,L"密码为空或包含不支持的字符。");
  if(find(args.begin(),args.end(),L"-sccUTF-8")==args.end())args.insert(args.begin()+1,L"-sccUTF-8");
 }
 S cmd=quote(app.wstring());for(auto& a:args)cmd+=L" "+quote(a);
 check(cmd.size()<32760,L"路径总长度超出限制，请改为压缩所在文件夹。");
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};Handle rd,wr,in,feed;
 if(!gui){
  check(CreatePipe(&rd.h,&wr.h,&sa,0),L"无法创建数据管道");
  SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0);
  if(key){
   check(CreatePipe(&in.h,&feed.h,&sa,8192)&&SetHandleInformation(feed,HANDLE_FLAG_INHERIT,0),L"密码输入管道不可用。");
  }else in.h=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
  si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=in;si.hStdOutput=wr;si.hStdError=wr;
 }
 check(CreateProcessW(app.c_str(),cmd.data(),nullptr,nullptr,!gui,gui?0:CREATE_NO_WINDOW,nullptr,dir.empty()?home.c_str():dir.c_str(),&si,&pi),L"无法启动压缩组件，请检查临时目录权限或系统策略。");
 Handle proc(pi.hProcess),th(pi.hThread);wr.close();in.close();
 // 密码仅通过当前子进程的输入管道传递，不写入命令行或配置文件。
 if(key){
  auto bytes=utf8(key->value);DWORD n=0;bool ok=WriteFile(feed,bytes.data(),DWORD(bytes.size()),&n,nullptr)&&n==bytes.size();
  SecureZeroMemory(bytes.data(),bytes.size());if(ok)WriteFile(feed,"\r\n",2,&n,nullptr);feed.close();
 }
 string out;bool overflow=false;
 for(;;){
  DWORD avail=0,n=0;char buf[65536];
  if(cancelTask||overflow){TerminateProcess(proc,255);WaitForSingleObject(proc,INFINITE);checkpoint();throw S(L"目录或预览超过容量限制，请直接解压到文件夹。");}
  if(!gui&&PeekNamedPipe(rd,nullptr,0,nullptr,&avail,nullptr)&&avail){
   if(ReadFile(rd,buf,min<DWORD>(avail,sizeof(buf)),&n,nullptr)){out.append(buf,n);overflow=out.size()>limit;continue;}
  }
  if(WaitForSingleObject(proc,gui?75:5)==WAIT_OBJECT_0){
   if(!gui&&PeekNamedPipe(rd,nullptr,0,nullptr,&avail,nullptr)&&avail)continue;
   break;
  }
 }
 DWORD rc;GetExitCodeProcess(proc,&rc);return {rc,std::move(out)};
}
void success(const Reply& r){
 if(r.code==255)throw S(L"操作已取消");
 if(r.code)throw S(L"任务未完成，请检查压缩包、密码或磁盘空间。\n")+decode(r.data.substr(0,380));
}
struct Entry{
 S name,stamp,method,comment;
 U size=0,packed=0,offset=UINT64_MAX;
 DWORD crc=0;bool dir=false,enc=false,hasCrc=false,link=false;
};
struct Stage;
struct Archive{
 P file;vector<Entry> files;U bytes=0;bool fast=false,locked=false,native=false;int cp=0;
 U diskSize=0;fs::file_time_type modified;
 shared_ptr<const fengzip::seven::Archive> seven;
 shared_ptr<Stage> inner;P tarFile;Key key;P src() const{return inner?tarFile:file;}
};
bool safePath(const S& name){
 if(name.empty()||name.size()>30000||name.find_first_of(L":*?\"<>|/")!=S::npos)return false;
 for(wchar_t c:name)if(c<32)return false;
 size_t i=0;
 for(;;){
  size_t j=name.find(L'\\',i);S s=name.substr(i,j-i);
  if(s.empty()||s.back()=='.'||s.back()==' '||s.size()>255)return false;
  S base=lower(s.substr(0,s.find(L'.')));while(!base.empty()&&base.back()==' ')base.pop_back();
  if(base==L"con"||base==L"prn"||base==L"aux"||base==L"nul"||base==L"conin$"||base==L"conout$")return false;
  if(base.size()==4&&(base.starts_with(L"com")||base.starts_with(L"lpt"))&&wcschr(L"0123456789¹²³",base[3]))return false;
  if(j==S::npos)break;i=j+1;
 }
 return true;
}
S codePage(int cp){return L"-mcp="+to_wstring(cp);}
Archive inspectRaw(P file,int cp=0,Key key={},bool salvage=false){
 Archive a;a.file=file;a.cp=cp;a.key=key;a.diskSize=fs::file_size(file);a.modified=fs::last_write_time(file);
 vector<S> args={L"l",L"-slt",L"-ba",L"-sccUTF-8",L"-bsp0"};
 if(cp)args.push_back(codePage(cp));
 args.insert(args.end(),{L"--",file.wstring()});
 Reply r=engine(args,false,{},96ull<<20,key);
 if(r.code&&r.data.find("password")!=string::npos){check(!key,L"密码不正确或目录不可读取。");a.locked=true;return a;}
 if(r.code==2&&menu::part(file).number)
  throw S(L"无法读取整组分卷。请检查末卷是否齐全，文件是否下载完整。\n")+file.filename().wstring();
 if(!salvage||r.code!=2||r.data.find("Path = ")==string::npos)success(r);
 a.fast=lower(file.extension().wstring())==L".zip";
 string& s=r.data;Entry e;bool active=false;set<S> names;
 auto finish=[&]{
  if(!active)return;
  replace(e.name.begin(),e.name.end(),L'/',L'\\');
  while(e.name.starts_with(L".\\"))e.name.erase(0,2);
  if(e.dir&&(e.name==L"."||e.name.empty())){e=Entry{};active=false;return;}
  if(e.dir&&e.name.ends_with(L"\\"))e.name.pop_back();
  check(safePath(e.name)&&!e.link,L"发现不安全的路径或链接，已停止处理。\n"+e.name.substr(0,180));
  check(e.size<=UINT64_MAX-a.bytes,L"文件大小异常");
  if(e.enc||!names.insert(lower(e.name)).second||(!e.dir&&(!e.hasCrc||e.offset==UINT64_MAX||
   e.packed>256ull*1024*1024||e.size>256ull*1024*1024||(e.method!=L"Deflate"&&e.method!=L"Store"))))a.fast=false;
  a.bytes+=e.size;a.files.push_back(std::move(e));e=Entry{};active=false;
 };
 for(size_t i=0;i<s.size();){
  size_t j=s.find('\n',i);if(j==string::npos)j=s.size();
  auto line=string_view(s).substr(i,j-i);i=j+1;
  if(line.ends_with('\r'))line.remove_suffix(1);
  if(line.empty()){finish();continue;}
  auto at=line.find(" = ");if(at==string_view::npos)continue;
  auto k=line.substr(0,at);string val(line.substr(at+3));auto num=[&](){return strtoull(val.c_str(),nullptr,10);};
  if(k=="Path"){finish();active=true;e.name=decode(val);}
  else if(k=="Size")e.size=num();
  else if(k=="Folder")e.dir=val=="+";
  else if(k=="Attributes"){if(val.starts_with("D"))e.dir=true;if(val.find(" l")!=string::npos)e.link=true;}
  else if(k=="Packed Size")e.packed=num();
  else if(k=="Comment")e.comment=decode(val.substr(0,65536));
  else if(k=="Modified")e.stamp=decode(val.substr(0,19));
  else if(k=="Method")e.method=decode(val);
  else if(k=="CRC"&&val.size()==8){e.crc=strtoul(val.c_str(),nullptr,16);e.hasCrc=true;}
  else if(k=="Offset")e.offset=num();
  else if(k=="Encrypted")e.enc=val=="+";
  else if((k=="Symbolic Link"||k=="Hard Link")&&!val.empty())e.link=true;
 }
 finish();return a;
}
// TAR 的双后缀必须一起处理，否则重名编号会把 .tar.gz 拆成 .tar (2).gz。
S archiveSuffix(const P& path){
 auto ext=path.extension().wstring(),type=lower(ext);
 if(type==L".gz"||type==L".bz2"||type==L".xz"){
  auto inner=path.stem().extension().wstring();
  if(lower(inner)==L".tar")return inner+ext;
 }
 return ext;
}
P uniqueName(const P& p,bool folder){
 if(!fs::exists(p))return p;
 S name=p.filename().wstring(),suffix=folder?L"":archiveSuffix(p);
 name.resize(name.size()-suffix.size());
 for(int i=2;i<=9999;i++){
  P next=p.parent_path()/(name+L" ("+to_wstring(i)+L")"+suffix);
  if(!fs::exists(next))return next;
 }
 throw S(L"目标目录重名文件太多");
}
struct Stage{
 P path;
 Stage(P parent){
  GUID id;check(SUCCEEDED(CoCreateGuid(&id)),L"无法分配临时目录");wchar_t key[48];StringFromGUID2(id,key,48);
  path=parent/(S(L".fz-")+key);check(fs::create_directory(path),L"无法创建临时目录");
 }
 ~Stage(){
  if(path.empty())return;
  error_code ec;fs::remove_all(path,ec);
  // 子进程退出后，Windows 可能短暂占用兼容引擎。仅重试本次释放的组件目录。
  if(ec&&path==engineDir)for(DWORD delay:{20u,60u,120u}){
   Sleep(delay);fs::remove_all(path,ec);if(!ec)break;
  }
 }
};
#include "native_read.hpp"
#include "seven_win.hpp"
#include "zip_directory.hpp"
#include "lha_writer.hpp"
#include "volumes.hpp"
bool layered(const P& path){
 S n=lower(path.filename().wstring());
 for(auto suffix:{L".tgz",L".tbz",L".tbz2",L".txz",L".tlz",L".tar.gz",L".tar.bz2",L".tar.xz",L".tar.zst",L".tar.lzma"})if(n.ends_with(suffix))return true;
 return false;
}
Archive inspect(P file,int cp=0,Key key={}){
 file=volumes::resolve(file);
 static const set<S> extra={L".asar",L".br",L".lz4",L".uu",L".uue",L".xxe"};
 auto ext=lower(file.extension().wstring());
 if(ext==L".zip"&&!key&&!cp){
  if(auto zip=zipDirectory::read(file))return std::move(*zip);
 }
 if(ext==L".7z"&&!key&&!cp){
  try{return sevenWin::inspect(file);}
  catch(const fengzip::seven::Unsupported&){/* 加密包和未实现的编码保留兼容引擎。 */}
 }
 if(extra.contains(ext))return nativeRead::inspect(file,ext);
 if(!layered(file))return inspectRaw(file,cp,key);
 auto scratch=make_shared<Stage>(fs::temp_directory_path());
 success(engine({L"e",L"-aou",L"-o"+scratch->path.wstring(),L"--",file.wstring()}));
 auto it=fs::directory_iterator(scratch->path);check(it!=fs::directory_iterator{},L"未找到 TAR 内容。");
 auto p=it->path();check(++it==fs::directory_iterator{}&&fs::is_regular_file(p)&&!(GetFileAttributesW(p.c_str())&FILE_ATTRIBUTE_REPARSE_POINT),L"嵌套归档异常。");
 auto fixed=scratch->path/L"payload.tar";
 if(p!=fixed)fs::rename(p,fixed);
 auto a=inspectRaw(fixed,cp);a.inner=scratch;a.tarFile=fixed;a.file=file;a.diskSize=fs::file_size(file);a.modified=fs::last_write_time(file);return a;
}
void readExact(HANDLE h,void* buffer,DWORD count){
 DWORD got=0;check(ReadFile(h,buffer,count,&got,nullptr)&&got==count,L"读取压缩包失败，文件可能不完整。");
}
// 普通文件先校验再写入。只在大包的本地固定磁盘上使用文件映射。
extern "C" int panZipCopyView(void* view,const void* data,DWORD size);
bool localZipOutput(const P& root){
 wchar_t volume[MAX_PATH]{};
 return GetVolumePathNameW(root.c_str(),volume,MAX_PATH)&&GetDriveTypeW(volume)==DRIVE_FIXED;
}
bool zipFastSeek(const P& source){
 wchar_t volume[MAX_PATH]{};
 if(!GetVolumePathNameW(source.c_str(),volume,MAX_PATH)||wcslen(volume)!=3||
    volume[1]!=L':'||GetDriveTypeW(volume)!=DRIVE_FIXED)return false;
 wchar_t device[]=LR"(\\.\C:)";device[4]=volume[0];
 Handle disk(CreateFileW(device,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
 if(disk.h==INVALID_HANDLE_VALUE)return false;
 STORAGE_PROPERTY_QUERY query{};query.PropertyId=StorageDeviceSeekPenaltyProperty;
 DEVICE_SEEK_PENALTY_DESCRIPTOR info{};DWORD bytes=0;
 return DeviceIoControl(disk,IOCTL_STORAGE_QUERY_PROPERTY,&query,sizeof(query),&info,sizeof(info),&bytes,nullptr)
        &&bytes>=sizeof(info)&&!info.IncursSeekPenalty;
}
extern "C" int panZipInflateView(void*,DWORD,libdeflate_decompressor*,const void*,DWORD,DWORD);
bool mappedZipWrite(HANDLE file,const unsigned char* data,const Entry& entry,libdeflate_decompressor* dec){
 DWORD size=DWORD(entry.size);
 Handle mapping(CreateFileMappingW(file,nullptr,PAGE_READWRITE,0,size,nullptr));
 if(!mapping.h)return false;
 void* view=MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,size);
 if(!view)return false;
 int result=dec?panZipInflateView(view,size,dec,data,DWORD(entry.packed),entry.crc):panZipCopyView(view,data,size);
 bool unmapped=UnmapViewOfFile(view)!=0;
 if(result!=1&&unmapped){
  // 续解只复用完整文件，不能让解码异常留下长度正确的临时文件。
  mapping.close();
  check(SetFilePointerEx(file,LARGE_INTEGER{},nullptr,FILE_BEGIN)&&SetEndOfFile(file),L"无法清空校验失败的文件。");
 }
 if(result==-1)throw S(L"解码失败\n")+entry.name;
 if(result==-2)throw S(L"CRC 校验失败\n")+entry.name;
 check(result==1&&unmapped,L"文件映射写入失败，请检查磁盘。");
 return true;
}
// 每个工作线程或一次全文搜索共用同一读取句柄及缓冲区。下一次读取前数据有效。
struct ZipReader{
 Handle f;
 unique_ptr<libdeflate_decompressor,decltype(&libdeflate_free_decompressor)> dec{nullptr,libdeflate_free_decompressor};
 unique_ptr<unsigned char[]> in,out;size_t ic=0,oc=0;
 explicit ZipReader(const P& file):f(CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)){
  check(f.h!=INVALID_HANDLE_VALUE,L"无法读取源文件");
 }
 // 返回空指针表示已直接写入并校验映射文件。
 const unsigned char* read(const Entry& e,HANDLE mapped=nullptr){
  LARGE_INTEGER where;where.QuadPart=e.offset;
  check(SetFilePointerEx(f,where,nullptr,FILE_BEGIN),L"ZIP 偏移无效");
  unsigned char head[30];readExact(f,head,30);auto word=[&](int i){return head[i]+256*head[i+1];};
  check(!memcmp(head,"PK\003\004",4)&&!(word(6)&1)&&word(8)==(e.method==L"Store"?0:8),L"ZIP 文件头不一致，请尝试兼容解压。");
  where.QuadPart=word(26)+word(28);check(SetFilePointerEx(f,where,nullptr,FILE_CURRENT),L"ZIP 文件头损坏");
  if(ic<e.packed+1)in.reset(new unsigned char[ic=e.packed+1]);
  readExact(f,in.get(),DWORD(e.packed));auto data=in.get();
  if(word(8)==8){
   if(!dec){dec.reset(libdeflate_alloc_decompressor());check(dec!=nullptr,L"可用内存不足");}
   if(mapped&&mappedZipWrite(mapped,data,e,dec.get()))return nullptr;
   if(oc<e.size+1)out.reset(new unsigned char[oc=e.size+1]);
   size_t used=0;
   check(libdeflate_deflate_decompress_ex(dec.get(),in.get(),e.packed,out.get(),e.size,&used,nullptr)==LIBDEFLATE_SUCCESS&&used==e.packed,L"解码失败\n"+e.name);
   data=out.get();
  }else check(e.size==e.packed,L"ZIP 数据长度不符");
  if(libdeflate_crc32(0,data,e.size)!=e.crc)throw S(L"CRC 校验失败\n")+e.name;
  if(mapped&&word(8)==0&&mappedZipWrite(mapped,data,e,nullptr))return nullptr;
  return data;
 }
};
// 以目标卷的实际响应控制解码进度，避免一次提交远超磁盘写入能力的数据。
// 没有卷统计信息时使用保守速率。计数是整卷共享的，只作调度参考。
struct ZipWritePacer {
 static constexpr long long MiB=1ll<<20;
 static constexpr DWORD chunk=8u<<20;
 Handle volume;
 mutex guard;
 DISK_PERFORMANCE last{};
 ULONGLONG sampleTime=0,creditTime=0;
 long long credit=16*MiB,pending=0;
 unsigned rate=320,pressure=0;
 bool sample(DISK_PERFORMANCE& info){
  DWORD got=0;
  return volume.h&&volume.h!=INVALID_HANDLE_VALUE&&
   DeviceIoControl(volume,IOCTL_DISK_PERFORMANCE,nullptr,0,&info,sizeof(info),&got,nullptr)&&got>=sizeof(info);
 }
 void start(const P& root){
  wchar_t path[MAX_PATH]{};
  if(GetVolumePathNameW(root.c_str(),path,MAX_PATH)&&wcslen(path)==3&&path[1]==L':'){
   wchar_t device[]=LR"(\\.\C:)";device[4]=path[0];
   volume.h=CreateFileW(device,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
  }
  if(!sample(last)){volume.close();rate=192;}
  sampleTime=creditTime=GetTickCount64();
 }
 void adjust(const DISK_PERFORMANCE& info,ULONGLONG elapsed){
  auto written=max(0ll,info.BytesWritten.QuadPart-last.BytesWritten.QuadPart);
  pending=max(0ll,pending-written);
  auto reads=info.ReadCount-last.ReadCount;
  auto readTime=info.ReadTime.QuadPart-last.ReadTime.QuadPart;
  bool slowRead=reads&&readTime>150000ll*reads;
  // Windows 会延后写回映射页。没有物理写入不代表磁盘忙，只有实际等待才连续降速。
  bool busy=slowRead||info.QueueDepth>=8;
  if(busy){
   pressure=min(pressure+1,4u);
   rate=min(rate,max(pressure>=3?96u:144u,rate*3/4));
  }else{
   if(pressure)--pressure;
   // 积压时限制突发速度。使用最近的物理写入量作为参考，空闲采样不能锁死在最低速。
   unsigned target=1024;
   if(pending>768*MiB){
    auto throughput=unsigned(min(1024ull,1000ull*written/elapsed/MiB));
    // 只有实测读取很快且队列短时才放宽限速，避免把没有读请求当作空闲。
    bool responsive=reads&&readTime>=0&&readTime<20000ll*reads&&info.QueueDepth<=1;
    target=clamp(throughput,responsive?256u:192u,384u);
   }
   if(rate>target)rate=(rate+target)/2;
   else if(!pressure&&info.QueueDepth<=2)rate=min(target,rate+32);
  }
  last=info;
 }
 void admit(DWORD bytes){
  check(bytes<=chunk,L"ZIP 写入块过大。");
  for(;;){
   {
    lock_guard lock(guard);
    auto now=GetTickCount64();
    if(volume.h&&now-sampleTime>=250){
     DISK_PERFORMANCE info{};
     if(sample(info))adjust(info,now-sampleTime);
     else{volume.close();rate=192;}
     sampleTime=now;
    }
    auto ms=min<ULONGLONG>(now-creditTime,1000);
    creditTime=now;
    credit=min(16*MiB,credit+rate*MiB*static_cast<long long>(ms)/1000);
    // 所有线程共享额度，先取得完整块的额度，避免一个大文件透支后续任务。
    if(credit>=bytes){credit-=bytes;pending+=bytes;return;}
   }
   Sleep(10);checkpoint();
  }
 }
 // 空闲时最多让一个线程写回文件的首块。慢盘按上次耗时延长间隔，不持锁等 I/O。
 ULONGLONG nextFlush=0;
 bool mayFlush(ULONGLONG now)const{
  return now>=nextFlush&&!pressure&&last.QueueDepth<=1&&pending>512*MiB;
 }
 void flushPrefix(void* view){
  auto start=GetTickCount64();
  {
   lock_guard lock(guard);
   if(!volume.h||!mayFlush(start))return;
   nextFlush=~0ull;
  }
  check(FlushViewOfFile(view,chunk),L"写入暂存文件失败，请检查磁盘空间。");
  auto end=GetTickCount64();
  lock_guard lock(guard);
  nextFlush=end+max(64ull,2*(end-start));
 }
 // 先验过整项 CRC，再按额度触碰映射页。仅写权限或无法映射时沿用顺序写。
 void writeChunks(HANDLE file,const unsigned char* data,DWORD size,const atomic_bool& failed,bool map){
  Handle mapping(map?CreateFileMappingW(file,nullptr,PAGE_READWRITE,0,size,nullptr):nullptr);
  unique_ptr<void,decltype(&UnmapViewOfFile)> view(
   mapping.h?MapViewOfFile(mapping,FILE_MAP_WRITE,0,0,size):nullptr,UnmapViewOfFile);
  if(mapping.h&&!view)check(SetFilePointerEx(file,LARGE_INTEGER{},nullptr,FILE_BEGIN),L"无法定位输出文件。");
  for(DWORD offset=0;offset<size;){
   checkpoint();
   DWORD n=min(chunk,size-offset),written=0;
   admit(n);
   check(!failed,L"其他文件解压失败。");
   if(view)check(panZipCopyView(static_cast<unsigned char*>(view.get())+offset,data+offset,n)==1,L"文件映射写入失败，请检查磁盘。");
   else check(WriteFile(file,data+offset,n,&written,nullptr)&&written==n,L"文件写入失败，请检查磁盘空间。");
   if(view&&!offset&&n==chunk)flushPrefix(view.get());
   offset+=n;
  }
  if(view)check(UnmapViewOfFile(view.release()),L"无法释放文件映射。");
 }
};
// 只降低解码的 CPU 优先级。磁盘由写入队列限流，避免后台 I/O 长时间被挂起。
struct ZipBackground {
 int previous;
 bool active;
 explicit ZipBackground(bool enable):previous(enable?GetThreadPriority(GetCurrentThread()):THREAD_PRIORITY_IDLE),
  active(previous!=THREAD_PRIORITY_ERROR_RETURN&&previous>THREAD_PRIORITY_BELOW_NORMAL&&
         SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL)){}
 ~ZipBackground(){if(active)SetThreadPriority(GetCurrentThread(),previous);}
};
void fastExtract(const Archive& a,const vector<const Entry*>& entries,const P& root,bool testing){
 vector<const Entry*> todo;set<P> dirs;U maxIn=0,maxOut=0,outputBytes=0;
 P lastDir;
 for(auto e:entries){
  // 同一目录下连续的文件只需登记一次父目录，完整性测试不构造输出路径。
  if(!testing){
   P dir=root/e->name;if(!e->dir)dir=dir.parent_path();
   if(dir!=lastDir){dirs.insert(dir);lastDir=std::move(dir);}
  }
  if(!e->dir){todo.push_back(e);outputBytes+=e->size;maxIn=max(maxIn,e->packed);if(e->method==L"Deflate")maxOut=max(maxOut,e->size);}
 }
 for(auto& dir:dirs){checkpoint();fs::create_directories(dir);}
 sort(todo.begin(),todo.end(),[](auto l,auto r){return l->offset<r->offset;});
 atomic_size_t pos=0;atomic_bool failed=false;mutex guard;exception_ptr error;
 // 同时限制并发和内存峰值。每个工作线程独立读取文件，避免共享文件指针。
 unsigned count=fengzip::workerCount(todo.size(),maxIn+maxOut+(1ull<<20),requestedThreads);
 // 小文件写盘时，太多线程会争用同一目录。只限制自动模式，手动上限仍为 64。
 if(!testing&&!requestedThreads&&max(maxIn,maxOut)<=(1u<<20))count=min(count,12u);
 const bool bulk=!testing&&(outputBytes>=(2ull<<30)||a.diskSize>=(2ull<<30));
 ZipWritePacer pacer;
 if(bulk){
  pacer.start(root);
  // 分块写入会同时保留压缩数据和解码结果，自动模式为大文件留出内存。
  if(!requestedThreads)count=min(count,maxIn+maxOut>(256ull<<20)?2u:4u);
 }
 const bool canMap=!testing&&(bulk||a.diskSize>=(128u<<20))&&localZipOutput(root);
 // SSD 先写小文件，避免集中建文件时与大批映射页回写争用磁盘。
 // 机械盘和无法识别的设备保留原始偏移顺序。
 if(canMap&&max(maxIn,maxOut)>=(1u<<20)&&zipFastSeek(a.file)){
  stable_partition(todo.begin(),todo.end(),[](auto e){return e->size<(1u<<20);});
 }
 workers=count;
 auto work=[&]{
  try{
   ZipBackground priority(bulk);
   ZipReader reader(a.file);
   while(!failed){
    checkpoint();size_t index=pos++;if(index>=todo.size())break;
    const auto& e=*todo[index];
    bool chunked=bulk&&e.size>ZipWritePacer::chunk;
    if(bulk&&!chunked){pacer.admit(DWORD(e.size));if(failed)break;}
    bool mapped=canMap&&e.size>=(1u<<20);
    auto data=mapped&&!chunked?nullptr:reader.read(e);
    // 解码完成后，超大输入不再占用整个写盘阶段。Store 仍需保留原始数据。
    if(chunked&&data!=reader.in.get()&&reader.ic>(32u<<20)){reader.in.reset();reader.ic=0;}
    if(!testing){
     P path=root/e.name;
     // 大文件只顺序写入一次，提示系统及时回收已写回的缓存页。
     DWORD attrs=e.size>=(1u<<20)?FILE_FLAG_SEQUENTIAL_SCAN:FILE_ATTRIBUTE_NORMAL;
     auto create=[&](DWORD access){return CreateFileW(path.c_str(),access,0,nullptr,CREATE_NEW,attrs,nullptr);};
     DWORD access=GENERIC_WRITE|FILE_WRITE_ATTRIBUTES;
     Handle dest(create(mapped?access|GENERIC_READ|DELETE:access));
     if(dest.h==INVALID_HANDLE_VALUE&&mapped&&GetLastError()==ERROR_ACCESS_DENIED){
      mapped=false;if(!data)data=reader.read(e);dest.h=create(access);
     }
     if(dest.h==INVALID_HANDLE_VALUE)throw S(L"无法新建文件，可能有重名或权限限制。\n")+e.name;
     if(mapped||chunked){
      try{
       if(chunked){pacer.writeChunks(dest,data,DWORD(e.size),failed,mapped);data=nullptr;}
       else data=reader.read(e,dest);
      }
      catch(...){
       // 修复 ZIP 会跳过坏条目继续打包，禁止把未通过校验的文件留在目录里。
       if(mapped){
        FILE_DISPOSITION_INFO discard{TRUE};
        check(SetFileInformationByHandle(dest,FileDispositionInfo,&discard,sizeof(discard)),L"无法清理未通过校验的文件。");
       }else if(SetFilePointerEx(dest,LARGE_INTEGER{},nullptr,FILE_BEGIN))SetEndOfFile(dest);
       throw;
      }
     }
     if(data){
      // 创建映射可能改变文件指针，退回常规写入时从头开始。
      if(mapped)check(SetFilePointerEx(dest,LARGE_INTEGER{},nullptr,FILE_BEGIN),L"无法定位输出文件。");
      DWORD written=0;
      check(WriteFile(dest,data,DWORD(e.size),&written,nullptr)&&written==e.size,L"文件写入失败，请检查磁盘空间。");
     }
     SYSTEMTIME st{};FILETIME ft,utc;
     if(!e.stamp.empty()&&swscanf(e.stamp.c_str(),L"%hu-%hu-%hu %hu:%hu:%hu",&st.wYear,&st.wMonth,&st.wDay,&st.wHour,&st.wMinute,&st.wSecond)==6&&SystemTimeToFileTime(&st,&ft)&&LocalFileTimeToFileTime(&ft,&utc))SetFileTime(dest,nullptr,nullptr,&utc);
    }
    if(chunked&&reader.oc>(32u<<20)){reader.out.reset();reader.oc=0;}
    if(chunked&&reader.ic>(32u<<20)){reader.in.reset();reader.ic=0;}
    doneBytes+=e.size;
   }
  }catch(...){lock_guard lock(guard);if(!failed.exchange(true))error=current_exception();}
 };
 vector<jthread> pool;for(unsigned i=1;i<count;i++)pool.emplace_back(work);
 if(count)work();
 pool.clear();if(error)rethrow_exception(error);
}
#include "publish.hpp"
P unpack(const Archive& a,P parent,bool test=false,const vector<int>& subset={},bool compat=false,bool gui=true,function<void(P)> scanBeforePublish={},menu::Action output=menu::Smart,const outputFiles::Ask& ask={}){
 check(!a.locked||gui,L"加密目录需要在图形界面中输入密码。");
 if(menu::part(a.file).number)volumes::resolve(a.file);
 check(fs::file_size(a.file)==a.diskSize&&fs::last_write_time(a.file)==a.modified,L"压缩包已被其他程序改动，请重新打开。");
 vector<const Entry*> list;U sum=0;
 if(subset.empty()){for(auto& e:a.files)list.push_back(&e);}
 else for(int i:subset)list.push_back(&a.files.at(i));
 for(auto e:list)sum+=e->size;
 totalBytes=sum;doneBytes=0;workers=0;
 unique_ptr<Stage> stage;P temp;
 if(!test){fs::create_directories(parent);outputFiles::space(sum,fs::space(parent).available);stage=make_unique<Stage>(parent);temp=stage->path;}
 if(a.seven&&!compat)sevenWin::extract(a,list,temp,test);
 else if(a.native)nativeRead::extract(a,list,temp,test);
 else if(a.fast&&!compat)fastExtract(a,list,temp,test);
 else{
  vector<S> args={test?L"t":L"x",L"-aou",L"-spd"};
  if(!test)args.push_back(L"-o"+temp.wstring());
  if(a.cp)args.push_back(codePage(a.cp));
  args.insert(args.end(),{L"--",a.src().wstring()});
  if(!subset.empty()){
   set<S> folders;
   for(auto e:list)if(e->dir)folders.insert(e->name);
   for(auto e:list){
    bool covered=false;
    for(P p=P(e->name).parent_path();!p.empty();p=p.parent_path())if(folders.contains(p.wstring())){covered=true;break;}
    if(!covered)args.push_back(e->name);
   }
  }
  bool prompt=gui&&!a.key&&(a.locked||any_of(list.begin(),list.end(),[](auto e){return e->enc;}));
  success(engine(args,prompt,{},96ull<<20,a.key));doneBytes=sum;
  if(!test)for(auto& file:fs::recursive_directory_iterator(temp)){
   checkpoint();
   check(!(GetFileAttributesW(file.path().c_str())&FILE_ATTRIBUTE_REPARSE_POINT),L"不能提取重解析点。");
  }
 }
 checkpoint();if(test)return {};
 if(scanBeforePublish)scanBeforePublish(temp);
 checkpoint();
 return publishTree(a,parent,temp,output,ask,subset.empty());
}
#include "zip_writer.hpp"
struct PackOptions{unsigned level=3,volumeMiB=0;};
P pack(const vector<P>& files,P dest,bool advanced=false,Key key={},PackOptions options={}){
 check(!files.empty(),L"请选择文件");P dir=files.front().parent_path();
 for(auto& p:files)check(p.parent_path()==dir,L"请从同一目录选择文件。");
 S ext=lower(dest.extension().wstring());bool seven=ext==L".7z"||ext==L".exe";
 check(options.level<=9&&(!options.volumeMiB||(!advanced&&(ext==L".zip"||ext==L".7z"))),L"分卷仅支持 ZIP 和 7Z。");
 auto level=L"-mx="+to_wstring(options.level);
 check(!key||(!advanced&&(ext==L".zip"||ext==L".7z")),L"加密仅支持 ZIP 与 7Z。");
 if(key&&ext==L".zip")check(all_of(key->value.begin(),key->value.end(),[](wchar_t c){return c>=32&&c<=126;}),L"当前 ZIP 引擎仅支持可打印的 ASCII 密码。使用中文密码请选 7Z。");
 vector<S> args={L"a",seven?L"-t7z":L"-tzip",L"-mmt=on"};
 if(advanced)args.push_back(L"-ad");
 else args.insert(args.end(),{level,L"-bso0",L"-bsp0"});
 if(options.volumeMiB)args.push_back(L"-v"+to_wstring(options.volumeMiB)+L"m");
 if(!options.volumeMiB)dest=uniqueName(dest,false);
 unique_ptr<Stage> stage;
 if(!advanced)stage=make_unique<Stage>(dest.parent_path());
 P tmp=advanced?dest:stage->path/dest.filename();
 args.insert(args.end(),{L"--",tmp.wstring()});
 for(auto& p:files){
  if(fs::is_directory(p)){
   S root=lower(fs::weakly_canonical(p).wstring())+L"\\";
   check(!lower(fs::weakly_canonical(dest).wstring()).starts_with(root),L"请将压缩包保存在源文件夹之外。");
  }
  args.push_back(L".\\"+p.filename().wstring());
 }
 if(!advanced){

  if(!key&&!options.volumeMiB&&ext==L".zip"&&zipWriter::create(files,tmp,options.level))args.clear();
  else if(key){args.insert(args.begin()+2,{L"-p",seven?L"-mhe=on":L"-mem=AES256"});}
  else if(ext==L".zipx")args.insert(args.begin()+2,L"-mm=LZMA");
  else if(ext==L".exe"){ensureEngine();args.insert(args.begin()+2,L"-sfx"+(engineDir/L"7z.sfx").wstring());}
  else if(ext==L".lzh"||ext==L".lha"){
   lha::create(files,tmp);args.clear();
   success(engine({L"t",L"-bso0",L"--",tmp.wstring()}));
  }
  else if(ext==L".iso"){
   vector<S> cmd={L"-cf",tmp.wstring(),L"--format",L"iso9660",L"--"};
   for(auto& p:files)cmd.push_back(p.filename().wstring());
   success(engine(cmd,false,dir,96ull<<20,{},true));args.clear();
  }else if(layered(dest)||ext==L".tar"){
   args={L"a",L"-ttar",L"-bso0",L"--",(layered(dest)?stage->path/L"payload.tar":tmp).wstring()};
   for(auto& p:files)args.push_back(L".\\"+p.filename().wstring());
   if(layered(dest)){
    success(engine(args,false,dir));auto name=lower(dest.filename().wstring());
    S codec=(ext==L".tgz"||ext==L".gz")?L"gzip":(ext==L".txz"||ext==L".xz")?L"xz":L"bzip2";
    check(!name.ends_with(L".tar.zst")&&!name.ends_with(L".tar.lzma")&&ext!=L".tlz",L"该格式仅支持读取。");
    args={L"a",L"-t"+codec,level,L"--",tmp.wstring(),(stage->path/L"payload.tar").wstring()};
   }
  }else if(ext==L".gz"||ext==L".bz2"||ext==L".xz"){
   check(files.size()==1&&fs::is_regular_file(files.front()),L"该格式仅压缩一个文件，多个文件请选 TAR.GZ、TAR.BZ2 或 TAR.XZ。");
   args[1]=ext==L".gz"?L"-tgzip":ext==L".xz"?L"-txz":L"-tbzip2";
  }else check(ext==L".zip"||ext==L".7z",L"无法创建这种格式。");
 }
 if(!args.empty())success(engine(args,advanced,dir,96ull<<20,key));
 if(advanced)return dest.parent_path();
 checkpoint();
 if(options.volumeMiB){
  // 整组分卷只移动一次，避免部分卷发布或和同名旧卷混在一起。
  P first=tmp.filename().wstring()+L".001";
  check(fs::is_regular_file(stage->path/first),L"没有生成首卷。");
  auto folder=uniqueName(dest.parent_path()/(dest.filename().wstring()+L" 分卷"),true);
  check(MoveFileW(stage->path.c_str(),folder.c_str()),L"无法保存分卷。");
  stage->path.clear();return folder/first;
 }
 check(MoveFileW(tmp.c_str(),dest.c_str()),L"保存压缩包失败");return dest;
}
P quickPack(const vector<P>& files,bool seven,bool tarGz=false){
 check(!files.empty(),L"请选择文件。");
 auto first=files.front();
 S stem=files.size()>1?first.parent_path().filename().wstring():fs::is_directory(first)?first.filename().wstring():first.stem().wstring();
 if(!safePath(stem))stem=L"Archive";
 return pack(files,first.parent_path()/(stem+(tarGz?L".tar.gz":seven?L".7z":L".zip")));
}
