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
#include "localization.hpp"
#include "parallel.hpp"
#include "archive_limits.hpp"
// Windows 已链接 ZIP 的 CRC32 实现，给流式解码也复用它的硬件加速。
#define PANZIP_CRC32 libdeflate_crc32
#include "seven.hpp"
#undef PANZIP_CRC32
#include "rar.hpp"
using namespace std;
namespace fs=std::filesystem;
using P=fs::path;
using S=wstring;
using U=uint64_t;
P home,engineDir,executable;
function<void(int)> ensureEngine=[](int){};
atomic_bool cancelTask=false,pausedTask=false;
atomic<U> doneBytes=0, totalBytes=0;
atomic<int> workers=0;
unsigned requestedThreads=0;
S lower(S x){CharLowerBuffW(x.data(),(DWORD)x.size());return x;}
inline bool containsNoCase(wstring_view text,wstring_view term){
 return term.empty()||(term.size()<=text.size()&&
        FindStringOrdinal(FIND_FROMSTART,text.data(),int(text.size()),term.data(),int(term.size()),TRUE)>=0);
}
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
#include "decode_sandbox.hpp"
struct Reply{DWORD code;string data;};
#include "decode_io.hpp"
namespace outputFiles {
struct SpaceGuard {
 P parent;
 fengzip::SpaceBudget budget;
 U start(const P& path){
  parent=path;auto free=decodeIO::available(parent);
  budget.start(free);return free;
 }
 void admit(U bytes=0,bool allocated=false,bool force=false){
  if(parent.empty())return;
  check(budget.allow(bytes,[&]{return decodeIO::available(parent);},allocated,force),
        L"解压过程中磁盘剩余空间不足，已停止写入。请清理空间或更换解压位置。");
 }
};
}
#include "decode_job.hpp"
struct Stage;
namespace decodeSandbox {
struct Components {
 shared_ptr<Stage> work;
 P bin,input,output,target;
 void prepare(PSID sid,const P& source,bool write);
 void redirect(PSID sid,vector<S>& args);
 void includeList(vector<S>& args,const Stage& list);
 void collect(outputFiles::SpaceGuard* disk,const vector<const Entry*>* selected);
};
}
shared_ptr<Stage> engineListFile(vector<S>& args);
// 参数直接传给引擎，不经过 shell。解码密码只通过输入管道发送。
Reply engine(vector<S> args,bool gui=false,P dir={},size_t limit=96ull<<20,Key key={},bool tar=false,
             const function<void(const unsigned char*,DWORD)>& sink={},const function<void(HANDLE)>& source={},
             outputFiles::SpaceGuard* space=nullptr,const vector<const Entry*>* selected=nullptr){
 check(!source||(!gui&&!key&&!tar&&!sink),L"压缩管道参数无效。");
 const bool decode=!args.empty()&&(args[0]==L"x"||args[0]==L"t"||args[0]==L"l");
 check(!decode||(!gui&&!tar&&!source),decodeSandbox::denied);
 check(!decodeJob::worker,decodeSandbox::denied);
 if(!tar)ensureEngine(gui?203:201);
 P app=engineDir/(gui?L"7zG.exe":L"7z.exe");
 if(tar){wchar_t sys[MAX_PATH];GetSystemDirectoryW(sys,MAX_PATH);app=P(sys)/L"tar.exe";
  check(fs::is_regular_file(app),L"此系统没有内置 tar.exe，无法创建 ISO 镜像。可改用 ZIP 或 7Z。");
 }
 if(key){
  check(!gui&&!tar&&!key->value.empty()&&key->value.size()<=512&&key->value.find_first_of(L"\r\n")==S::npos,L"密码为空或包含不支持的字符。");
  if(find(args.begin(),args.end(),L"-sccUTF-8")==args.end())args.insert(args.begin()+1,L"-sccUTF-8");
 }
 decodeSandbox::Profile profile;
 decodeSandbox::Components files;
 decodeJob::Group group;
 if(decode){
  group.acquire();profile.create();
  files.redirect(profile.sid,args);app=files.bin/L"7z.exe";
 }
 constexpr size_t maxCommand=32760;
 auto command=[&]{
  S line=quote(app.native());
  for(auto& a:args){
   line+=L" "+quote(a);
   if(line.size()>=maxCommand)break;
  }
  return line;
 };
 S cmd=command();
 shared_ptr<Stage> list;
 if(!tar&&cmd.size()>=maxCommand){
  list=engineListFile(args);
  if(list){if(decode)files.includeList(args,*list);cmd=command();}
 }
 check(cmd.size()<maxCommand,L"路径总长度超出限制，请缩短路径或减少选择的项目。");
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 // 子进程创建完成前不让另一个引擎实例继承尚未关闭的管道写端。
 unique_lock setup(decodeJob::inheritance);
 SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};Handle rd,wr,in,feed;
 if(!gui){
  check(CreatePipe(&rd.h,&wr.h,&sa,sink?256u<<10:64u<<10),L"无法创建数据管道");
  SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0);
  if(key||source){
   check(CreatePipe(&in.h,&feed.h,&sa,key?8192:256u<<10)&&SetHandleInformation(feed,HANDLE_FLAG_INHERIT,0),L"输入管道不可用。");
  }else in.h=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
  si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=in;si.hStdOutput=wr;si.hStdError=wr;
 }
 if(decode){
  check(in.h&&in.h!=INVALID_HANDLE_VALUE,L"输入管道不可用。");
  HANDLE handles[]={in,wr};
  decodeSandbox::launch(app,cmd,si,handles,2,pi,profile.sid);
 }else{
  DWORD flags=gui?0:CREATE_NO_WINDOW;
  check(CreateProcessW(app.c_str(),cmd.data(),nullptr,nullptr,!gui,flags,nullptr,dir.empty()?home.c_str():dir.c_str(),&si,&pi),L"无法启动压缩组件，请检查临时目录权限或系统策略。");
 }
 Handle proc(pi.hProcess),th(pi.hThread);wr.close();in.close();setup.unlock();
 if(decode)group.start(proc,th,&profile);
 // 密码仅通过当前子进程的输入管道传递，不写入命令行或配置文件。
 if(key){
  auto bytes=utf8(key->value);DWORD n=0;bool ok=WriteFile(feed,bytes.data(),DWORD(bytes.size()),&n,nullptr)&&n==bytes.size();
  SecureZeroMemory(bytes.data(),bytes.size());if(ok)WriteFile(feed,"\r\n",2,&n,nullptr);feed.close();
 }
 // 目录和预览也要持续读取。轮询空管道会让子进程反复卡在写满的缓冲区上。
 // 输入和输出分别阻塞在自己的线程，调用线程负责取消、磁盘检查和回收子进程。
 string out;
 exception_ptr inputError,outputError;
 jthread input,output;
 try{
  if(source)input=jthread([&]{
   try{source(feed);}
   catch(...){inputError=current_exception();TerminateProcess(proc,255);}
   feed.close();
  });
  if(!gui)output=jthread([&]{
   try{
    vector<unsigned char> data(sink?256u<<10:64u<<10);
    for(;;){
     DWORD got=0;
     if(!ReadFile(rd,data.data(),DWORD(data.size()),&got,nullptr)){
      check(GetLastError()==ERROR_BROKEN_PIPE,L"压缩数据管道读取失败。");break;
     }
     if(!got)break;
     if(sink)sink(data.data(),got);
     else{
      check(got<=limit-out.size(),L"目录或预览超过容量限制，请直接解压到文件夹。");
      out.append(reinterpret_cast<const char*>(data.data()),got);
     }
    }
   }catch(...){outputError=current_exception();TerminateProcess(proc,255);}
  });
  for(;;){
   if(cancelTask)checkpoint();
   if(space)space->admit();
   auto status=WaitForSingleObject(proc,gui||sink?75:20);
   if(status==WAIT_OBJECT_0)break;
   check(status==WAIT_TIMEOUT,L"无法读取压缩组件运行状态。");
  }
 }catch(...){TerminateProcess(proc,255);WaitForSingleObject(proc,INFINITE);throw;}
 if(input.joinable())input.join();
 if(output.joinable())output.join();
 if(inputError)rethrow_exception(inputError);
 if(outputError)rethrow_exception(outputError);
 if(cancelTask)checkpoint();
 DWORD rc=1;check(GetExitCodeProcess(proc,&rc),L"无法读取压缩组件返回值。");
 if(!rc&&decode)files.collect(space,selected);
 return {rc,std::move(out)};
}
void success(const Reply& r){
 if(r.code==255)throw S(L"操作已取消");
 // 界面只显示前 380 字节，先从完整的引擎返回中识别密码错误。
 if(r.code==2&&(r.data.find("Wrong password?")!=string::npos||r.data.find("ERROR: Wrong password")!=string::npos))
  throw S(L"密码不正确或目录不可读取。");
 if(r.code)throw S(L"任务未完成，请检查压缩包、密码或磁盘空间。\n")+decode(r.data.substr(0,380));
}
struct Entry{
 S name,stamp,method,comment;
 U size=0,packed=0,offset=UINT64_MAX;
 DWORD crc=0;bool dir=false,enc=false,hasCrc=false,link=false,sharedPacked=false,nameClash=false,alsoParent=false;
};
inline DWORD decodeIO::indexOf(const Entry* entry){return DWORD(entry-entries);}
inline bool zipStreamMethod(const Entry& e){
 return e.method==L"Deflate64"||e.method==L"BZip2"||e.method==L"LZMA"||e.method==L"LZMA:eos";
}
// 7-Zip 的名称筛选同时匹配同名目录。用 / 指定只排除目录，
// 避免 Windows 引号规则把末尾的反斜杠加倍后传给引擎。
inline void excludeChildFolder(vector<S>& args,const Entry& e){
 if(e.alsoParent)args.push_back(L"-x!"+e.name+L"/");
}
namespace fileIdentity{struct Stamp;}
struct Archive{
 P file;vector<Entry> files;U bytes=0;bool fast=false,locked=false,native=false,tar=false,fromEngine=false,nameClashes=false,folderClashes=false;int cp=0;
 U diskSize=0;fs::file_time_type modified;
 optional<S> zipComment; // 直接读到的注释，包括已确认没有注释的空字符串。
 shared_ptr<const fileIdentity::Stamp> sourceStamp;
 shared_ptr<const fengzip::seven::Archive> seven;
 shared_ptr<const fengzip::rar::Archive> rar;
 vector<pair<U,fs::file_time_type>> rarVolumes;
 shared_ptr<Stage> inner;P tarFile;Key key;P src() const{return inner?tarFile:file;}
};
// 首屏用独立副本，后台继续检查全包，不共享可变条目和解码状态。
struct BrowsePage{
 static constexpr size_t rows=256;
 function<void(shared_ptr<Archive>)> send;
 void offer(const Archive& a){
  if(!send||a.files.size()!=rows)return;
  auto page=make_shared<Archive>();page->file=a.file;page->files.reserve(rows);
  size_t chars=0;
  for(auto& entry:a.files){
   page->files.push_back(entry);page->bytes+=entry.size;
   chars+=entry.name.size()+entry.comment.size();
   if(chars>=(128u<<10))break;
  }
  // 中途转入兼容引擎时也只通知一次，最终仍以完整目录为准。
  auto deliver=std::move(send);send=nullptr;deliver(std::move(page));
 }
};
bool safePath(const S& name){
 if(name.empty()||name.size()>30000||name.find_first_of(L":*?\"<>|/")!=S::npos)return false;
 for(wchar_t c:name)if(c<32)return false;
 size_t i=0;
 for(;;){
  size_t j=name.find(L'\\',i);auto s=wstring_view(name).substr(i,j-i);
  if(s.empty()||s.back()=='.'||s.back()==' '||s.size()>255)return false;
  // 设备名只可能是以下四种长度。先裁掉扩展名和尾空格，避免每层目录都分配并转换字符串。
  auto stem=s.substr(0,s.find(L'.'));
  while(!stem.empty()&&stem.back()==' ')stem.remove_suffix(1);
  if(stem.size()==3||stem.size()==4||stem.size()==6||stem.size()==7){
   S base=lower(S(stem));
   if(base==L"con"||base==L"prn"||base==L"aux"||base==L"nul"||base==L"conin$"||base==L"conout$")return false;
   if(base.size()==4&&(base.starts_with(L"com")||base.starts_with(L"lpt"))&&wcschr(L"0123456789¹²³",base[3]))return false;
  }
  if(j==S::npos)break;i=j+1;
 }
 return true;
}
#include "archive_names.hpp"
S codePage(int cp){return L"-mcp="+to_wstring(cp);}
inline vector<S> listArgs(const P& file,int cp){
 vector<S> args={L"l",L"-slt",L"-ba",L"-sccUTF-8",L"-bsp0"};
 if(cp)args.push_back(codePage(cp));
 args.insert(args.end(),{L"--",file.wstring()});return args;
}
inline vector<S> memberArgs(const P& file,const Entry& e){
 vector<S> args={L"x",L"-so",L"-spd",L"-ssc",L"-bse0",L"-bsp0"};
 excludeChildFolder(args,e);
 args.insert(args.end(),{L"--",file.wstring(),e.name});return args;
}
Archive inspectRaw(P file,int cp=0,Key key={},bool salvage=false,BrowsePage* page=nullptr){
 Archive a;a.file=file;a.cp=cp;a.key=key;a.fromEngine=true;tie(a.diskSize,a.modified)=decodeIO::info(file);
 Reply r=decodeIO::channel?decodeIO::receive(decodeIO::Op::List):engine(listArgs(file,cp),false,{},96ull<<20,key);
 if(r.code&&r.data.find("password")!=string::npos){check(!key,L"密码不正确或目录不可读取。");a.locked=true;return a;}
 if(r.code==2&&menu::part(file).number)
  throw S(L"无法读取整组分卷。请检查末卷是否齐全，文件是否下载完整。\n")+file.filename().wstring();
 if(!salvage||r.code!=2||r.data.find("Path = ")==string::npos)success(r);
 auto ext=lower(file.extension().wstring());
 a.fast=ext==L".zip";
 // 加密包、手动编码及特殊压缩方法走兼容引擎，也要限制解析后的目录。
 constexpr fengzip::seven::Limits limits{};
 fengzip::DirectoryBudget budget{fengzip::zipEntries,fengzip::zipDirectoryBytes};
 if(ext==L".7z"||(menu::part(file).number&&lower(file.stem().extension().wstring())==L".7z"))
  budget={limits.entries,limits.header/2};
 string& s=r.data;Entry e;bool active=false;
 auto finish=[&]{
  if(!active)return;
  checkpoint();
  replace(e.name.begin(),e.name.end(),L'/',L'\\');
  size_t prefix=0;
  while(e.name.compare(prefix,2,L".\\")==0)prefix+=2;
  if(prefix)e.name.erase(0,prefix);
  if(e.dir&&(e.name==L"."||e.name.empty())){e=Entry{};active=false;return;}
  if(e.dir&&e.name.ends_with(L"\\"))e.name.pop_back();
  check(safePath(e.name)&&!e.link,L"发现不安全的路径或链接，已停止处理。\n"+e.name.substr(0,180));
  check(budget.take(e.name.size()),L"归档条目过多或路径总长超出限制。");
  check(e.size<=INT64_MAX-a.bytes,L"文件大小异常");
  if(e.enc||(!e.dir&&(!e.hasCrc||e.offset==UINT64_MAX||
   e.packed>a.diskSize||
   (e.method!=L"Deflate"&&e.method!=L"Store"&&!zipStreamMethod(e)))))a.fast=false;
  a.bytes+=e.size;a.files.push_back(std::move(e));e=Entry{};active=false;
  if(page)page->offer(a);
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
 finish();
 archiveNames::inspect(a,archiveNames::zipContainer(ext));
 if(cp&&any_of(a.files.begin(),a.files.end(),[](const Entry& e){return !e.dir&&e.method!=L"Deflate"&&e.method!=L"Store";}))a.fast=false;
 return a;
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
// 文件操作需要时使用 Windows 扩展路径。对话框、返回值和撤销记录保留原路径。
inline P extendedPath(P path){
 if(path.native().starts_with(L"\\\\?\\")||path.native().starts_with(L"\\\\.\\"))return path;
 S full=(path.is_absolute()?path:fs::absolute(path)).lexically_normal().native();
 return full.starts_with(L"\\\\")?L"\\\\?\\UNC\\"+full.substr(2):L"\\\\?\\"+full;
}
inline P ioPath(P path,size_t childLength=0){
 if(path.native().size()+childLength+1<MAX_PATH-12)return path;
 return extendedPath(std::move(path));
}
// 保留后缀和可选编号。Windows 文件名上限为 255 个 UTF-16 单元，避免截断代理对。
S fitName(wstring_view stem,wstring_view suffix,unsigned index=1){
 S number;
 if(index>1)number=L" ("+to_wstring(index)+L")";
 check(number.size()+suffix.size()<255,L"重名文件的扩展名过长，请单独提取。");
 auto length=min(stem.size(),255-number.size()-suffix.size());
 if(length&&IS_HIGH_SURROGATE(stem[length-1]))--length;
 S result(stem.substr(0,length));result+=number;result+=suffix;return result;
}
P availableName(const P& parent,wstring_view stem,wstring_view suffix,unsigned first=1){
 for(unsigned i=first;i<=9999;i++){
  P next=parent/fitName(stem,suffix,i);
  if(!fs::exists(ioPath(next)))return next;
 }
 throw S(L"目标目录重名文件太多");
}
P uniqueName(const P& p,bool folder){
 if(!fs::exists(ioPath(p)))return p;
 S name=p.filename().wstring(),suffix=folder?L"":archiveSuffix(p);
 name.resize(name.size()-suffix.size());
 return availableName(p.parent_path(),name,suffix,2);
}
#include "output_names.hpp"
#include "private_temp.hpp"
struct Stage{
 P path;
 bool containsEngine=false;
 Stage(P parent,size_t childLength=0,bool restricted=false){
  GUID id;check(SUCCEEDED(CoCreateGuid(&id)),L"无法分配临时目录");wchar_t key[48];StringFromGUID2(id,key,48);
  path=ioPath(parent/(S(L".fz-")+key),childLength);check(restricted?privateTemp::create(path):fs::create_directory(path),L"无法创建临时目录");
 }
 ~Stage(){
  if(path.empty())return;
  error_code ec;fs::remove_all(path,ec);
  // 子进程退出后，Windows 仍可能短暂占用引擎。主目录和每个解码副本都要重试。
  if(ec&&containsEngine)for(DWORD delay:{20u,60u,120u,250u}){
   Sleep(delay);fs::remove_all(path,ec);if(!ec)break;
  }
 }
};
// 兼容引擎的长列表只替换 -- 后的包内路径或源文件，命令和压缩包路径仍作为参数传递。
// 列表的临时目录由 engine 持有到子进程退出。重命名的源名/目标名不能当作列表。
shared_ptr<Stage> engineListFile(vector<S>& args){
 auto marker=find(args.begin(),args.end(),L"--");
 if(args.end()-marker<=2||
    (args[0]!=L"x"&&args[0]!=L"t"&&args[0]!=L"a"&&args[0]!=L"d"))return {};
 auto owner=make_shared<Stage>(fs::temp_directory_path(),0,true);
 auto file=owner->path/L"names.txt";
 ofstream out(file,ios::binary);
 for(auto it=marker+2;it!=args.end();++it){
  checkpoint();
  check(!it->empty()&&it->find_first_of(L"\r\n\"")==S::npos&&it->find(L'\0')==S::npos,L"文件名不合法");
  auto bytes=utf8(*it);
  check(decode(bytes)==*it,L"文件名无法转换为 UTF-8。");
  // 引号保留名称开头的空格，避免改选同名的其他文件。
  out<<'"'<<bytes<<"\"\n";
 }
 out.close();check(out.good(),L"无法写入临时文件列表，请检查磁盘空间和权限。");
 args.erase(marker+2,args.end());
 args.insert(marker,{L"-scsUTF-8",L"-i@"+file.native()});
 return owner;
}
inline U availablePhysicalMemory(){
 static auto query=reinterpret_cast<decltype(&GlobalMemoryStatusEx)>(
  GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GlobalMemoryStatusEx"));
 MEMORYSTATUSEX st{};st.dwLength=sizeof(st);
 return query&&query(&st)?st.ullAvailPhys:512ull<<20;
}
#include "zip_directory.hpp"
namespace decodeJob {void scan(Archive& a);}
#include "native_read.hpp"
// 字典合计不超过可用内存的 1/16，沙箱里还要给目录、输出和过滤器留出一半的作业预算。
inline unsigned decoderCount(size_t groups,U largest,U available,unsigned maximum){
 if(groups<2||!largest)return 1;
 auto budget=available/16;
 if(decodeJob::worker)budget=min(budget,decodeJob::taskLimit()/2);
 auto count=min(maximum,fengzip::workerCount(groups,largest));
 return unsigned(clamp<U>(budget/largest,1,count));
}
// 独立 RAR 文件和 7Z 压缩组共用内存预算，串行解码保留给单组和明显不均衡的任务。
inline unsigned streamWorkers(size_t groups,U total,U longest,U largest,U available,unsigned maximum=4){
 if(groups<2||!largest||total<(4u<<20)||longest>total||total-longest<longest/8)return 1;
 return decoderCount(groups,largest,available,maximum);
}
#include "rar_win.hpp"
#include "stream_pipeline.hpp"
namespace sevenWin {Archive inspect(const P&,BrowsePage* =nullptr);}
#include "lha_writer.hpp"
#include "volumes.hpp"
#include "decode_compat.hpp"
bool layered(const P& path){
 S n=lower(path.filename().wstring());
 for(auto suffix:{L".tgz",L".tbz",L".tbz2",L".txz",L".tlz",L".tar.gz",L".tar.bz2",L".tar.xz",L".tar.zst",L".tar.lzma"})if(n.ends_with(suffix))return true;
 return false;
}
void readExact(HANDLE h,void* buffer,DWORD count){
 DWORD got=0;check(ReadFile(h,buffer,count,&got,nullptr)&&got==count,L"读取压缩包失败，文件可能不完整。");
}
#include "deflate_stream.hpp"
#include "tar_reader.hpp"
#include "local_data.hpp"
// 目录只保存文件身份，窗口空闲时不占用原包。每次读取时重新锁定并核对同一文件。
struct ArchiveLock{
 Handle file;
 explicit ArchiveLock(const P& path):file(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,
    nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr)){
  check(file.h!=INVALID_HANDLE_VALUE,L"无法读取压缩包，请检查文件是否存在或正在被写入。");
 }
 fileIdentity::Stamp stamp()const{
  try{return fileIdentity::info(file,false);}
  catch(const S&){return {};} // 部分文件系统没有稳定的文件编号，保留大小和时间检查。
 }
 explicit ArchiveLock(const Archive& a):ArchiveLock(a.file){
  check((!a.sourceStamp||a.sourceStamp->same(stamp()))&&
        fs::file_size(a.file)==a.diskSize&&fs::last_write_time(a.file)==a.modified,
        L"压缩包已被其他程序改动，请重新打开。");
 }
};
Archive readArchiveDirectory(const P& file,unsigned parts,int cp,Key key,BrowsePage* page){
 if(lower(file.extension().wstring())==L".rar")return rarWin::inspect(file,cp,key,parts,page);
 static const set<S> extra={L".asar",L".br",L".lz4",L".uu",L".uue",L".xxe"};
 auto ext=lower(file.extension().wstring());
 if(archiveNames::zipContainer(ext)&&!key){
  if(auto zip=zipDirectory::read(file,page,cp))return std::move(*zip);
 }
 if(ext==L".7z"&&!key&&!cp){
  try{return sevenWin::inspect(file,page);}
  catch(const fengzip::seven::Unsupported&){/* 加密包和未实现的编码保留兼容引擎。 */}
 }
 if(extra.contains(ext))return nativeRead::inspect(file,ext);
 if(layered(file)||ext==L".tar"||ext==L".gz")return tarStream::inspect(file,cp);
 return inspectRaw(file,cp,key,false,page);
}
Archive inspect(P file,int cp=0,Key key={},BrowsePage* page=nullptr){
 unsigned parts=0;
 file=volumes::resolve(ioPath(std::move(file)),&parts);
 ArchiveLock source(file);
 auto a=readArchiveDirectory(file,parts,cp,std::move(key),page);
 auto stamp=source.stamp();
 if(stamp.file)a.sourceStamp=make_shared<const fileIdentity::Stamp>(stamp);
 return a;
}
// 普通文件先校验再写入。只在大包的本地固定磁盘上使用文件映射。
extern "C" int panZipCopyView(void* view,const void* data,DWORD size);
// 长文件名会让暂存目录使用扩展路径。只还原盘符根目录，UNC、卷 GUID 和目录挂载点保持原样。
inline bool volumeRoot(const P& path,wchar_t (&root)[MAX_PATH]){
 if(!GetVolumePathNameW(path.c_str(),root,MAX_PATH))return false;
 wstring_view name(root);
 if(name.size()==7&&name.starts_with(LR"(\\?\)")&&name[5]==L':'&&name[6]==L'\\')
  copy_n(root+4,4,root);
 return true;
}
bool localZipOutput(const P& root){
 if(decodeIO::channel)return decodeIO::ask(decodeIO::Op::LocalOutput).fast;
 wchar_t volume[MAX_PATH]{};
 return volumeRoot(root,volume)&&GetDriveTypeW(volume)==DRIVE_FIXED;
}
bool zipFastSeek(const P& source){
 if(decodeIO::channel)return decodeIO::ask(decodeIO::Op::SourceSeek).fast;
 wchar_t volume[MAX_PATH]{};
 if(!volumeRoot(source,volume)||wcslen(volume)!=3||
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
 P archive;
 Handle f;
 unique_ptr<libdeflate_decompressor,decltype(&libdeflate_free_decompressor)> dec{nullptr,libdeflate_free_decompressor};
 unique_ptr<unsigned char[]> in,out;size_t ic=0,oc=0;
 U windowBase=0,windowBytes=0;
 explicit ZipReader(const P& file):archive(file),f(decodeIO::input(file)){
  check(f.h!=INVALID_HANDLE_VALUE,L"无法读取源文件");
 }
 // 直写时让解码结果落在对齐地址上。仍由原始指针持有内存，普通读取无需额外空间。
 static unsigned char* buffer(unique_ptr<unsigned char[]>& bytes,size_t& capacity,size_t size,size_t alignment){
  if(capacity<size+alignment){
   bytes.reset(new unsigned char[size+alignment]);capacity=size+alignment;
  }
  if(alignment==1)return bytes.get();
  void* p=bytes.get();size_t space=capacity;
  return static_cast<unsigned char*>(std::align(alignment,size+1,p,space));
 }
 static unsigned headerSize(const Entry& e,const unsigned char* head){
  auto word=[&](int i){return head[i]+256*head[i+1];};
  check(!memcmp(head,"PK\003\004",4)&&!(word(6)&1)&&word(8)==(e.method==L"Store"?0:8),L"ZIP 文件头不一致，请尝试兼容解压。");
  return 30+word(26)+word(28);
 }
 // 同一线程连续处理相邻小文件，直接复用输入缓冲。跨度过大时逐项读取。
 void prefetch(U start,U end){
  windowBytes=0;
  if(end<=start||end-start>(128u<<10))return;
  LARGE_INTEGER where;where.QuadPart=start;
  check(SetFilePointerEx(f,where,nullptr,FILE_BEGIN),L"ZIP 偏移无效");
  readExact(f,buffer(in,ic,128u<<10,1),DWORD(end-start));
  windowBase=start;windowBytes=end-start;
 }
 U position(const Entry& e){
  LARGE_INTEGER where;where.QuadPart=e.offset;
  check(SetFilePointerEx(f,where,nullptr,FILE_BEGIN),L"ZIP 偏移无效");
  unsigned char head[30];readExact(f,head,30);
  where.QuadPart=headerSize(e,head)-30;check(SetFilePointerEx(f,where,nullptr,FILE_CURRENT),L"ZIP 文件头损坏");
  return e.offset+30+where.QuadPart;
 }
 static bool special(const Entry& e){return e.method!=L"Deflate"&&e.method!=L"Store";}
 static constexpr U bufferLimit=64ull<<20;
 static bool streaming(const Entry& e,bool bulk=false){
  // 大包按同时占用的输入和输出计费，超出队列容量时改为分块解码。
  return special(e)||max(e.size,e.packed)>bufferLimit||
         (bulk&&e.method==L"Deflate"&&e.packed>bufferLimit-e.size);
 }
 void stream(const Entry& e,const deflateStream::Sink& write,const function<void()>& poll=checkpoint){
  if(special(e)){
   U bytes=0;DWORD crc=0;
   auto collect=[&](const unsigned char* p,DWORD n){
    poll();check(n<=e.size-bytes,L"ZIP 特殊条目大小异常。");
    crc=libdeflate_crc32(crc,p,n);write(p,n);bytes+=n;
   };
   if(decodeIO::channel)success(decodeIO::receive(decodeIO::Op::Member,decodeIO::indexOf(&e),collect));
   else success(engine(memberArgs(archive,e),false,{},0,{},false,collect));
   check(bytes==e.size&&crc==e.crc,L"CRC 校验失败，特殊条目与目录不符。");return;
  }
  auto start=position(e);
  LARGE_INTEGER size{};
  check(GetFileSizeEx(f,&size)&&start<=U(size.QuadPart)&&e.packed<=U(size.QuadPart)-start,L"ZIP 数据越界。");
  deflateStream::Input input(f,e.packed);
  deflateStream::Output output(e.size,write);
  input.poll=output.poll=poll;
  if(e.method==L"Store"){
   check(e.size==e.packed,L"ZIP 数据长度不符");
   while(input.remaining){
    auto n=DWORD(min<U>(input.remaining,deflateStream::block));
    input.copy(output.data,n);output.used=n;output.flush();
   }
  }else deflateStream::inflate(input,output);
  check(!input.remaining&&output.emitted==e.size,L"解码失败，ZIP 数据长度不符。");
  if(output.crc!=e.crc)throw S(L"CRC 校验失败\n")+e.name;
 }
 // 队列只剩输出空间时，分块读取 Deflate 输入。整项通过长度和 CRC 校验后才交给写线程。
 const unsigned char* readCompact(const Entry& e,size_t alignment,const function<void()>& poll){
  check(e.method==L"Deflate"&&!streaming(e,true),L"ZIP 条目超出缓冲限制。");
  in.reset();ic=0;windowBytes=0;
  auto data=buffer(out,oc,e.size,alignment);
  size_t pos=0;
  stream(e,[&](const unsigned char* p,DWORD n){
   memcpy(data+pos,p,n);pos+=n;
  },poll);
  return data;
 }
 string value(const Entry& e){
  check(e.size<=(32u<<20),L"文件过大，无法预览。");
  if(!streaming(e))return string(reinterpret_cast<const char*>(read(e)),size_t(e.size));
  string data;stream(e,[&](const unsigned char* p,DWORD n){data.append(reinterpret_cast<const char*>(p),n);});
  return data;
 }
 // 返回空指针表示已直接写入并校验映射文件。
 const unsigned char* read(const Entry& e,HANDLE mapped=nullptr,bool shareInput=false,size_t alignment=1){
  check(!streaming(e),L"此文件需要流式读取。");
  // Store 的队列预算按原始长度计算。分配缓冲前拒绝长度不符的条目。
  if(e.method==L"Store")check(e.size==e.packed,L"ZIP 数据长度不符");
  if(windowBytes&&alignment==1&&!shareInput&&e.offset>=windowBase&&e.offset-windowBase<windowBytes){
   U offset=e.offset-windowBase,left=windowBytes-offset;
   if(left>=30){
    auto head=in.get()+offset;
    unsigned skip=headerSize(e,head);
    if(skip<=left&&e.packed<=left-skip)return decode(e,head+skip,mapped,alignment);
   }
  }
  windowBytes=0;
  U start=position(e);
  // 大包单项独占队列时只读映射压缩输入，避免同时提交两份大缓冲。输出始终在用户态校验后交给写线程。
  if(shareInput&&e.method==L"Deflate"&&e.packed&&!mapped){
   Handle source(CreateFileMappingW(f,nullptr,PAGE_READONLY,0,0,nullptr));
   if(source.h){
    SYSTEM_INFO sys{};GetSystemInfo(&sys);
    U skip=start%sys.dwAllocationGranularity,base=start-skip;
    LARGE_INTEGER length{};
    if(GetFileSizeEx(f,&length)&&start<=U(length.QuadPart)&&e.packed<=U(length.QuadPart)-start){
     if(!dec){dec.reset(libdeflate_alloc_decompressor());check(dec!=nullptr,L"可用内存不足");}
     auto decoded=buffer(out,oc,e.size,alignment);
     auto view=static_cast<const unsigned char*>(MapViewOfFile(source,FILE_MAP_READ,DWORD(base>>32),DWORD(base),SIZE_T(skip+e.packed)));
     if(view){
      auto result=panZipInflateView(decoded,DWORD(e.size),dec.get(),view+skip,DWORD(e.packed),e.crc);
      bool released=UnmapViewOfFile(view)!=FALSE;
      if(result==-1)throw S(L"解码失败\n")+e.name;
      if(result==-2)throw S(L"CRC 校验失败\n")+e.name;
      check(result==1&&released,L"无法读取 ZIP 数据，请检查源文件所在磁盘。");
      return decoded;
     }
    }
   }
  }
  auto data=buffer(in,ic,e.packed,e.method==L"Store"?alignment:1);
  readExact(f,data,DWORD(e.packed));
  return decode(e,data,mapped,alignment);
 }
 const unsigned char* decode(const Entry& e,const unsigned char* data,HANDLE mapped,size_t alignment){
  if(e.method==L"Deflate"){
   if(!dec){dec.reset(libdeflate_alloc_decompressor());check(dec!=nullptr,L"可用内存不足");}
   if(mapped&&mappedZipWrite(mapped,data,e,dec.get()))return nullptr;
   auto decoded=buffer(out,oc,e.size,alignment);
   size_t used=0;
   check(libdeflate_deflate_decompress_ex(dec.get(),data,e.packed,decoded,e.size,&used,nullptr)==LIBDEFLATE_SUCCESS&&used==e.packed,L"解码失败\n"+e.name);
   data=decoded;
  }
  if(libdeflate_crc32(0,data,e.size)!=e.crc)throw S(L"CRC 校验失败\n")+e.name;
  if(mapped&&e.method==L"Store"&&mappedZipWrite(mapped,data,e,nullptr))return nullptr;
  return data;
 }
};
constexpr U bulkZipBytes=2ull<<30;
#include "disk_tasks.hpp"
void setZipStamp(HANDLE dest,const Entry& e){
 SYSTEMTIME st{};FILETIME ft,utc;
 if(!e.stamp.empty()&&swscanf(e.stamp.c_str(),L"%hu-%hu-%hu %hu:%hu:%hu",&st.wYear,&st.wMonth,&st.wDay,&st.wHour,&st.wMinute,&st.wSecond)==6&&SystemTimeToFileTime(&st,&ft)&&LocalFileTimeToFileTime(&ft,&utc))SetFileTime(dest,nullptr,nullptr,&utc);
}
#include "zip_bulk.hpp"
#include "seven_win.hpp"
void bufferedZipExtract(const Archive& a,const vector<const Entry*>& entries,const archiveNames::Destinations& paths,bool testing,bool forceBulk=false,
                        outputFiles::SpaceGuard* space=nullptr){
 vector<const Entry*> todo;set<P> dirs;U maxIn=0,maxOut=0,outputBytes=0;
 P lastDir;
 for(auto e:entries){
  // 同一目录下连续的文件只需登记一次父目录，完整性测试不构造输出路径。
  if(!testing){
   P dir=paths.path(*e);if(!e->dir)dir=dir.parent_path();
   if(dir!=lastDir){dirs.insert(dir);lastDir=std::move(dir);}
  }
  if(!e->dir){todo.push_back(e);outputBytes+=e->size;maxIn=max(maxIn,e->packed);if(e->method==L"Deflate")maxOut=max(maxOut,e->size);}
 }
 for(auto& dir:dirs){checkpoint();if(space)space->admit();decodeIO::directories(dir);}
 sort(todo.begin(),todo.end(),[](auto l,auto r){return l->offset<r->offset;});
 atomic_size_t pos=0;atomic_bool failed=false;mutex guard;exception_ptr error;
 // 同时限制并发和内存峰值。每个工作线程独立读取文件，避免共享文件指针。
 U perWorker=maxIn+maxOut+(1ull<<20);
 unsigned count=fengzip::workerCount(todo.size(),perWorker,requestedThreads);
 if(decodeJob::worker)count=min<U>(count,max<U>(1,min(availablePhysicalMemory()/2,decodeJob::taskLimit()*3/4)/perWorker));
 // 小文件写盘时，太多线程会争用同一目录。只限制自动模式，手动上限仍为 64。
 if(!testing&&!requestedThreads&&max(maxIn,maxOut)<=(1u<<20))count=min(count,12u);
 const bool bulk=!testing&&(forceBulk||outputBytes>=bulkZipBytes||a.diskSize>=bulkZipBytes);
 if(bulk){
  if(!requestedThreads)count=min(count,4u);
  workers=count;
  if(count)bulkExtract(a.file,todo,paths,count,space);
  return;
 }
 const bool canMap=!testing&&a.diskSize>=(128u<<20)&&localZipOutput(paths.root);
 // SSD 先写小文件，避免集中建文件时与大批映射页回写争用磁盘。
 // 机械盘和无法识别的设备保留原始偏移顺序。
 if(canMap&&max(maxIn,maxOut)>=(1u<<20)&&zipFastSeek(a.file)){
  stable_partition(todo.begin(),todo.end(),[](auto e){return e->size<(1u<<20);});
 }
 // 仅整包小文件按偏移成组领取，避免跨过未选条目或流式条目预读。
 const bool batch=todo.size()>=256&&entries.size()==a.files.size()&&max(maxIn,maxOut)<=(64u<<10)
                  &&!forceBulk&&max(a.diskSize,a.bytes)<bulkZipBytes;
 // 平均至少能合并八个文件才走批量通道，避免为每个较大的条目再复制一份数据。
 const bool sendFiles=batch&&decodeIO::smallFiles&&decodeIO::channel&&outputBytes<=todo.size()*(sizeof(decodeIO::Call::rows)/8);
 if(sendFiles)count=min(count,4u);
 // 让各线程尽量分开建文件，减少同时修改同一目录的争用。
 const size_t step=batch?min<size_t>(decodeIO::batchFiles,todo.size()/max(1u,count)):1;
 workers=count;
 auto work=[&]{
  try{
   ZipReader reader(a.file);
   size_t index=0,end=0,loaded=0;
   decodeIO::SmallBatch files;
   while(!failed){
    checkpoint();
    if(index==end){
     index=pos.fetch_add(step);if(index>=todo.size())break;
     end=min(index+step,todo.size());
     loaded=index;
    }
    if(step>1&&index==loaded){
     loaded=min(index+16,end);
     reader.prefetch(todo[index]->offset,loaded<todo.size()?todo[loaded]->offset:a.diskSize);
    }
    const auto& e=*todo[index++];
    bool mapped=canMap&&e.size>=(1u<<20);
    auto data=mapped?nullptr:reader.read(e);
    if(!testing){
     if(space)space->admit(e.size);
     if(sendFiles){
      files.add(decodeIO::indexOf(&e),data,size_t(e.size));
      if(index==end)files.flush();
      doneBytes+=e.size;
      continue;
     }
     P path=paths.path(e);
     // 大文件只顺序写入一次，提示系统及时回收已写回的缓存页。
     DWORD attrs=e.size>=(1u<<20)?FILE_FLAG_SEQUENTIAL_SCAN:FILE_ATTRIBUTE_NORMAL;
     auto create=[&](DWORD access){return decodeIO::output(&e,path,access,attrs);};
     DWORD access=GENERIC_WRITE|FILE_WRITE_ATTRIBUTES;
     Handle dest(create(mapped?access|GENERIC_READ|DELETE:access));
     if(dest.h==INVALID_HANDLE_VALUE&&mapped&&GetLastError()==ERROR_ACCESS_DENIED){
      mapped=false;if(!data)data=reader.read(e);dest.h=create(access);
     }
     if(dest.h==INVALID_HANDLE_VALUE)throw S(L"无法新建文件，可能有重名或权限限制。\n")+e.name;
     if(mapped){
      try{
       data=reader.read(e,dest);
      }
      catch(...){
       // 修复 ZIP 会跳过坏条目继续打包，禁止把未通过校验的文件留在目录里。
       FILE_DISPOSITION_INFO discard{TRUE};
       check(SetFileInformationByHandle(dest,FileDispositionInfo,&discard,sizeof(discard)),L"无法清理未通过校验的文件。");
       throw;
      }
     }
     if(data){
      // 创建映射可能改变文件指针，退回常规写入时从头开始。
      if(mapped)check(SetFilePointerEx(dest,LARGE_INTEGER{},nullptr,FILE_BEGIN),L"无法定位输出文件。");
      DWORD written=0;
      check(WriteFile(dest,data,DWORD(e.size),&written,nullptr)&&written==e.size,L"文件写入失败，请检查磁盘空间。");
     }
     setZipStamp(dest,e);
    }
    doneBytes+=e.size;
   }
  }catch(...){lock_guard lock(guard);if(!failed.exchange(true))error=current_exception();}
 };
 vector<jthread> pool;for(unsigned i=1;i<count;i++)pool.emplace_back(work);
 if(count)work();
 pool.clear();if(error)rethrow_exception(error);
}
#include "zip_stream.hpp"
#include "zip_selection.hpp"
#include "publish.hpp"
#include "decode_worker.hpp"
function<Key(const P&)> requestArchiveKey;
struct BatchPasswords{
 Key verified;
 bool share=false;
 static inline thread_local BatchPasswords* active=nullptr;
 struct Scope{
  BatchPasswords* old;
  explicit Scope(BatchPasswords* batch):old(exchange(active,batch)){}
  ~Scope(){active=old;}
 };
 static bool rejected(const S& error){
  return error==L"密码不正确或目录不可读取。"||error==L"RAR 密码不正确。"||
         error==L"RAR 密码不正确或加密目录已损坏。"||error==L"RAR 密码不正确或数据损坏。";
 }
 template<class Run> static P use(const P& file,Run run){
  auto batch=active;
  if(batch&&batch->verified){
   try{return run(batch->verified);}
   catch(const S& error){
    // 只在解码器报告密码不匹配时重问。磁盘或发布失败不能再次写入。
    if(!rejected(error))throw;
    batch->verified.reset();checkpoint();
   }
  }
  if(batch)batch->share=false;
  auto key=requestArchiveKey(file);
  if(!key&&batch)cancelTask=true;
  check(bool(key),L"操作已取消");
  auto result=run(key);
  if(batch&&batch->share)batch->verified=key;
  return result;
 }
};
P unpack(const Archive& a,P parent,bool test=false,const vector<int>& subset={},bool compat=false,bool gui=true,function<void(P)> scanBeforePublish={},menu::Action output=menu::Smart,const outputFiles::Ask& ask={}){
 ArchiveLock source(a);
 // 由主窗口采集密码，兼容解码器无需访问交互桌面或密码库。
 if(!a.key&&(a.locked||(subset.empty()?any_of(a.files.begin(),a.files.end(),[](const Entry& e){return e.enc;}):
       any_of(subset.begin(),subset.end(),[&](int i){return a.files.at(i).enc;})))){
  check(gui&&requestArchiveKey,L"加密文件请在图形界面中输入密码。");
  checkpoint();return BatchPasswords::use(a.file,[&](const Key& key){
   return unpack(inspect(a.file,a.cp,key),parent,test,subset,compat,gui,scanBeforePublish,output,ask);
  });
 }
 check(!a.locked,L"密码不正确或目录不可读取。");
 unsigned parts=1;
 if(menu::part(a.file).number)volumes::resolve(a.file,&parts);
 vector<const Entry*> list;U sum=0;
 if(subset.empty()){for(auto& e:a.files)list.push_back(&e);}
 else for(int i:subset)list.push_back(&a.files.at(i));
 size_t longest=0;
 for(auto e:list){
  check(e->size<=INT64_MAX-sum,L"解压总长度异常。");
  sum+=e->size;longest=max(longest,e->name.size());
 }
 totalBytes=sum;doneBytes=0;workers=0;
 unique_ptr<Stage> stage;P temp;string mark;
 outputFiles::SpaceGuard diskSpace;auto space=test?nullptr:&diskSpace;
 diskTasks::Lease lease;
 if(!test){
  auto folder=ioPath(parent);fs::create_directories(folder);
  if(sum>=bulkZipBytes)lease.acquire(folder,sum);
  outputFiles::space(sum,diskSpace.start(folder));
  // 多级目录逐层编号后路径可能更长，发布和清理时也要能遍历整棵暂存树。
  if(a.nameClashes||a.folderClashes)folder=extendedPath(std::move(folder));
  stage=make_unique<Stage>(folder,longest);temp=stage->path;
  mark=motw::source(a,parts);
 }
 // 整包测试不写文件，特殊方法交给兼容引擎一次校验，无需逐项启动。
 bool batchTest=test&&subset.empty()&&a.folderClashes&&
     any_of(list.begin(),list.end(),[](auto e){return !e->dir&&ZipReader::special(*e);});
 if(a.rar||a.tar||a.native||(!compat&&(a.seven||a.fast||(!batchTest&&zipSelection::indexed(a,list)))))
  decodeJob::run(a,list,temp,test,nullptr,space);
 else{
  vector<S> args={test?L"t":L"x",L"-aou",L"-spd"};
  // 同一包内 Docs 与 docs 可分别存在，兼容引擎的选择规则须与列表一致。
  if(!subset.empty())args.push_back(L"-ssc");
  if(!subset.empty()&&a.folderClashes)zipSelection::excludeUnselectedFolders(args,list);
  if(!test)args.push_back(L"-o"+temp.wstring());
  if(a.cp)args.push_back(codePage(a.cp));
  args.insert(args.end(),{L"--",a.src().wstring()});
  if(!subset.empty()){
   zipSelection::checkNames(a,list);
   set<S> folders;
   for(auto e:list)if(e->dir)folders.insert(e->name);
   for(auto e:list){
    bool covered=false;
    if(!folders.empty())
     for(P p=P(e->name).parent_path();!p.empty();p=p.parent_path())if(folders.contains(p.wstring())){covered=true;break;}
    if(!covered)args.push_back(e->name);
   }
  }
  success(engine(std::move(args),false,{},96ull<<20,a.key,false,{},{},space,&list));doneBytes=sum;
 }
 source.file.close();
 if(space)space->admit(0,false,true);
 lease.release();
 checkpoint();if(test)return {};
 if(scanBeforePublish){
  outputFiles::PhaseGuard scanning;outputFiles::phase=L"正在扫描解压文件…";
  scanBeforePublish(temp);
 }
 checkpoint();
 return publishTree(a,parent,temp,mark,output,ask,subset.empty());
}
#include "compare.hpp"
#include "zip_writer.hpp"
#include "tar_writer.hpp"
#include "seven_writer.hpp"
struct PackOptions{
 unsigned level=3,volumeMiB=0;S comment;bool verify=false;
 unsigned volumeMB=0;
 U volumeBytes()const{return volumeMB?U(volumeMB)*1000000:U(volumeMiB)<<20;}
 void setVolume(DWORD value){
  volumeMB=value&menu::decimalMB?value&~menu::decimalMB:0;
  volumeMiB=volumeMB?0:value;
 }
};
P pack(const vector<P>& files,P dest,bool advanced=false,Key key={},PackOptions options={}){
 check(!files.empty(),L"请选择文件");P dir=files.front().parent_path();
 for(auto& p:files)check(p.parent_path()==dir,L"请从同一目录选择文件。");
 S ext=lower(dest.extension().wstring());bool seven=ext==L".7z"||ext==L".exe";
 const U volume=options.volumeBytes();
 check(options.level<=9&&(!volume||(!advanced&&(ext==L".zip"||ext==L".7z"))),L"分卷仅支持 ZIP 和 7Z。");
 check(options.comment.empty()||(!advanced&&!key&&!volume&&(ext==L".zip"||ext==L".zipx")),
       L"注释仅适用于未加密、不分卷的 ZIP 或 ZIPX。");
 auto comment=zipWriter::commentBytes(options.comment);
 check(!advanced||!options.verify,L"请在高级压缩窗口中设置校验。");
 auto level=L"-mx="+to_wstring(options.level);
 check(!key||(!advanced&&(ext==L".zip"||ext==L".7z")),L"加密仅支持 ZIP 与 7Z。");
 if(key&&ext==L".zip")check(all_of(key->value.begin(),key->value.end(),[](wchar_t c){return c>=32&&c<=126;}),L"当前 ZIP 引擎仅支持可打印的 ASCII 密码。使用中文密码请选 7Z。");
 vector<S> args={L"a",seven?L"-t7z":L"-tzip",L"-mmt=on"};
 if(advanced)args.push_back(L"-ad");
 else args.insert(args.end(),{level,L"-bso0",L"-bsp0"});
 if(volume)args.push_back(L"-v"+to_wstring(volume)+L"b");
 if(!volume)dest=uniqueName(dest,false);
 unique_ptr<Stage> stage;
 if(!advanced)stage=make_unique<Stage>(dest.parent_path(),dest.filename().native().size()+(volume?4:0));
 P tmp=advanced?dest:stage->path/dest.filename();
 args.insert(args.end(),{L"--",tmp.wstring()});
 for(auto& p:files){
  if(fs::is_directory(ioPath(p))){
   S root=lower(fs::weakly_canonical(extendedPath(p)).wstring())+L"\\";
   check(!lower(fs::weakly_canonical(extendedPath(dest)).wstring()).starts_with(root),L"请将压缩包保存在源文件夹之外。");
  }
  args.push_back(L".\\"+p.filename().wstring());
 }
 if(!advanced){

  if(!key&&!volume&&ext==L".zip"&&zipWriter::create(files,tmp,options.level))args.clear();
  else if(!key&&!volume&&ext==L".7z"&&sevenWrite::create(files,tmp,options.level))args.clear();
  else if(key){args.insert(args.begin()+2,{L"-p",seven?L"-mhe=on":L"-mem=AES256"});}
  else if(ext==L".zipx")args.insert(args.begin()+2,L"-mm=LZMA");
  else if(ext==L".exe"){ensureEngine(204);args.insert(args.begin()+2,L"-sfx"+(engineDir/L"7z.sfx").wstring());}
  else if(ext==L".lzh"||ext==L".lha"){
   lha::create(files,tmp);args.clear();
   success(engine({L"t",L"-bso0",L"--",tmp.wstring()}));
  }
  else if(ext==L".iso"){
   vector<S> cmd={L"-cf",tmp.wstring(),L"--format",L"iso9660",L"--"};
   for(auto& p:files)cmd.push_back(p.filename().wstring());
   success(engine(cmd,false,dir,96ull<<20,{},true));args.clear();
  }else if(layered(dest)||ext==L".tar"||ext==L".gz"){
   tarStream::create(files,tmp,options.level);args.clear();
  }else if(ext==L".bz2"||ext==L".xz"){
   check(files.size()==1&&fs::is_regular_file(files.front()),L"该格式仅压缩一个文件，多个文件请选 TAR.GZ、TAR.BZ2 或 TAR.XZ。");
   args[1]=ext==L".xz"?L"-txz":L"-tbzip2";
  }else check(ext==L".zip"||ext==L".7z",L"无法创建这种格式。");
 }
 if(!args.empty())success(engine(std::move(args),advanced,dir,96ull<<20,key));
 if(advanced)return dest.parent_path();
 checkpoint();
 if(!comment.empty())zipWriter::appendComment(tmp,comment);
 if(options.verify){
  // 先在暂存目录校验完整压缩包（分卷从首卷开始），取消或失败时不留下半成品。
  outputFiles::PhaseGuard guard;outputFiles::phase=L"正在检查压缩包…";
  auto path=tmp;if(volume)path+=L".001";
  unpack(inspect(path,0,key),{},true,{},false,false);
 }
 checkpoint();
 if(volume){
  // 整组分卷只移动一次，避免部分卷发布或和同名旧卷混在一起。
  P first=tmp.filename().wstring()+L".001";
  check(fs::is_regular_file(stage->path/first),L"没有生成首卷。");
  for(auto& part:fs::directory_iterator(stage->path)){
   checkpoint();
   check(part.is_regular_file()&&part.file_size()<=volume,L"生成的分卷超过指定大小，未保存。");
  }
  auto folder=uniqueName(dest.parent_path()/fitName(dest.filename().native(),L" 分卷"),true);
  check(MoveFileW(stage->path.c_str(),ioPath(folder).c_str()),L"无法保存分卷。");
  stage->path.clear();return folder/first;
 }
 check(MoveFileW(tmp.c_str(),ioPath(dest).c_str()),L"保存压缩包失败");return dest;
}
P quickPack(const vector<P>& files,bool seven,bool tarGz=false){
 check(!files.empty(),L"请选择文件。");
 auto first=files.front();
 S stem=files.size()>1?first.parent_path().filename().wstring():fs::is_directory(first)?first.filename().wstring():first.stem().wstring();
 if(!safePath(stem))stem=L"Archive";
 return pack(files,first.parent_path()/(stem+(tarGz?L".tar.gz":seven?L".7z":L".zip")));
}
