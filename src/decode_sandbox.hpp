#pragma once
#include <sddl.h>
#include "decode_codepage.hpp"

// 解码任务使用独立的低权限 AppContainer (LPAC)。不给网络、注册表、文档库等能力。
// 不改变主程序、压缩包或目标目录的 ACL。启动后先验证挂起进程的实际令牌，再加入 Job。
namespace decodeSandbox {
// 兼容模式只给明确识别的旧系统。不能由启动参数、环境变量、策略错误或沙箱失败触发。
// Windows 兼容性设置可改变程序看到的版本，再用已加载的系统 ntdll 文件版本核对。
enum class Host { Sandboxed,Win7,Win8 };
constexpr Host classify(DWORD major,DWORD minor,DWORD build,DWORD dllVersion,DWORD dllBuild){
 if(major==6&&minor<=3&&dllVersion==DWORD(MAKELONG(minor,major))&&build==dllBuild){
  if(minor==1&&build==7601)return Host::Win7;
  if((minor==2&&build==9200)||(minor==3&&build==9600))return Host::Win8;
 }
 return Host::Sandboxed;
}
inline Host detect(){
 auto module=GetModuleHandleW(L"ntdll.dll");
 using Version=LONG(WINAPI*)(OSVERSIONINFOW*);
 auto read=module?reinterpret_cast<Version>(GetProcAddress(module,"RtlGetVersion")):nullptr;
 OSVERSIONINFOW os{sizeof(os)};
 if(!read||read(&os)||os.dwMajorVersion!=6)return Host::Sandboxed;
 wchar_t path[MAX_PATH];
 DWORD len=GetModuleFileNameW(module,path,MAX_PATH),unused=0;
 if(!len||len>=MAX_PATH)return Host::Sandboxed;
 DWORD bytes=GetFileVersionInfoSizeW(path,&unused);
 if(!bytes||bytes>(1u<<20))return Host::Sandboxed;
 vector<BYTE> data(bytes);void* value=nullptr;UINT size=0;
 if(!GetFileVersionInfoW(path,0,bytes,data.data())||
    !VerQueryValueW(data.data(),L"\\",&value,&size)||size<sizeof(VS_FIXEDFILEINFO))return Host::Sandboxed;
 auto info=static_cast<const VS_FIXEDFILEINFO*>(value);
 if(info->dwSignature!=VS_FFI_SIGNATURE)return Host::Sandboxed;
 return classify(os.dwMajorVersion,os.dwMinorVersion,os.dwBuildNumber,
                 info->dwFileVersionMS,HIWORD(info->dwFileVersionLS));
}
inline Host host(){static const Host value=detect();return value;}
inline bool legacy(){return host()!=Host::Sandboxed;}
inline constexpr wchar_t warningText[]=L"当前 Windows 仅支持兼容模式，解码进程不受沙箱保护，"
 L"可使用当前用户的文件、注册表和网络权限。请只处理来源可信的压缩包。";
inline void (*warn)()=[]{
 auto err=GetStdHandle(STD_ERROR_HANDLE);
 S line=S(warningText)+L"\r\n";DWORD written=0;
 if(!WriteConsoleW(err,line.data(),DWORD(line.size()),&written,nullptr))
  WriteFile(err,line.data(),DWORD(line.size()*sizeof(wchar_t)),&written,nullptr);
};
inline void notice(){
 static once_flag once;
 if(legacy())call_once(once,warn);
}
constexpr auto unavailable=L"无法创建解码沙箱，已停止处理。请检查系统版本和应用容器策略。";
inline void require(BOOL ok,const wchar_t* step){
 if(!ok){auto code=GetLastError();throw S(unavailable)+L"\n"+step+L" ("+to_wstring(code)+L")";}
}
constexpr auto denied=L"解码进程的隔离检查未通过，已停止处理。";
struct Descriptor {
 PSECURITY_DESCRIPTOR sd=nullptr;
 explicit Descriptor(const S& s){
  check(ConvertStringSecurityDescriptorToSecurityDescriptorW(s.c_str(),SDDL_REVISION_1,&sd,nullptr),unavailable);
 }
 Descriptor(const Descriptor&)=delete;
 ~Descriptor(){LocalFree(sd);}
};
// 部分 Windows 版本不实现 TokenIsLessPrivilegedAppContainer。直接检查仅授权
// ALL APPLICATION PACKAGES 的对象是否被拒绝，避免把普通 AppContainer 当成 LPAC。
inline bool limited(HANDLE process,PSID expected=nullptr){
 Handle token,imp;
 if(!OpenProcessToken(process,TOKEN_QUERY|TOKEN_DUPLICATE,&token.h))return false;
 DWORD bytes=0,app=0;
 if(!GetTokenInformation(token,TokenIsAppContainer,&app,sizeof(app),&bytes)||!app)return false;
 alignas(TOKEN_APPCONTAINER_INFORMATION) BYTE data[sizeof(TOKEN_APPCONTAINER_INFORMATION)+SECURITY_MAX_SID_SIZE];
 if(!GetTokenInformation(token,TokenAppContainerSid,data,sizeof(data),&bytes))return false;
 auto sid=reinterpret_cast<TOKEN_APPCONTAINER_INFORMATION*>(data)->TokenAppContainer;
 if(!sid||!IsValidSid(sid)||(expected&&!EqualSid(sid,expected)))return false;
 alignas(TOKEN_MANDATORY_LABEL) BYTE integrity[sizeof(TOKEN_MANDATORY_LABEL)+SECURITY_MAX_SID_SIZE];
 if(!GetTokenInformation(token,TokenIntegrityLevel,integrity,sizeof(integrity),&bytes))return false;
 auto level=reinterpret_cast<TOKEN_MANDATORY_LABEL*>(integrity)->Label.Sid;
 if(!level||!IsValidSid(level)||!*GetSidSubAuthorityCount(level)||
    *GetSidSubAuthority(level,*GetSidSubAuthorityCount(level)-1)>SECURITY_MANDATORY_LOW_RID)return false;
 TOKEN_GROUPS caps{};
 if(!GetTokenInformation(token,TokenCapabilities,&caps,sizeof(caps),&bytes)||caps.GroupCount)return false;
 if(!DuplicateToken(token,SecurityIdentification,&imp.h))return false;
 Descriptor packages(L"O:SYG:SYD:(A;;0x1;;;WD)(A;;0x1;;;AC)");
 GENERIC_MAPPING rights{1,1,1,1};PRIVILEGE_SET privileges{};
 DWORD length=sizeof(privileges),granted=0;BOOL allowed=FALSE;
 return AccessCheck(packages.sd,imp,1,&rights,&privileges,&length,&granted,&allowed)&&!allowed;
}
struct Profile {
 using Create=HRESULT(WINAPI*)(LPCWSTR,LPCWSTR,LPCWSTR,PSID_AND_ATTRIBUTES,DWORD,PSID*);
 using Remove=HRESULT(WINAPI*)(LPCWSTR);
 S name;
 PSID sid=nullptr;
 Remove remove=nullptr;
 Profile()=default;
 Profile(const Profile&)=delete;
 void create(){
  if(legacy())return;
  static const HMODULE api=[]{
   wchar_t sys[MAX_PATH];UINT n=GetSystemDirectoryW(sys,MAX_PATH);
   return n&&n<MAX_PATH?LoadLibraryW((P(sys)/L"userenv.dll").c_str()):nullptr;
  }();
  check(api,unavailable);
  auto make=reinterpret_cast<Create>(GetProcAddress(api,"CreateAppContainerProfile"));
  remove=reinterpret_cast<Remove>(GetProcAddress(api,"DeleteAppContainerProfile"));
  GUID id;wchar_t key[48];
  check(make&&remove&&!sid&&SUCCEEDED(CoCreateGuid(&id))&&StringFromGUID2(id,key,48)==39,unavailable);
  name=L"panZip.Decode."+S(key+1,36);
  // 只删除自己成功创建的配置。名称冲突、策略拒绝等错误一律停止。
  PSID created=nullptr;
  auto result=make(name.c_str(),name.c_str(),L"panZip decoder",nullptr,0,&created);
  if(FAILED(result)||!created)throw S(unavailable)+L"\nCreateAppContainerProfile ("+to_wstring(HRESULT_CODE(result))+L")";
  sid=created;
 }
 // 挂起创建后，令牌已经持有 SID。一次性配置尽早注销，避免强制结束主进程时残留。
 // 如果系统暂时锁定了配置，进程退出并关闭作业后再试。
 void retire()noexcept{
  if(sid&&remove&&SUCCEEDED(remove(name.c_str())))remove=nullptr;
 }
 ~Profile(){
  if(!sid)return;
  retire();
  for(DWORD delay:{20u,80u,200u}){
   if(!remove)break;
   Sleep(delay);retire();
  }
  FreeSid(sid);
 }
};
struct Attributes {
 vector<unsigned char> bytes;
 LPPROC_THREAD_ATTRIBUTE_LIST list=nullptr;
 explicit Attributes(DWORD count){
  SIZE_T n=0;InitializeProcThreadAttributeList(nullptr,count,0,&n);
  check(n!=0,unavailable);bytes.resize(n);
  list=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(bytes.data());
  require(InitializeProcThreadAttributeList(list,count,0,&n),L"InitializeProcThreadAttributeList");
 }
 Attributes(const Attributes&)=delete;
 ~Attributes(){DeleteProcThreadAttributeList(list);}
 void set(DWORD_PTR key,void* data,SIZE_T size){
  require(UpdateProcThreadAttribute(list,0,key,data,size,nullptr,nullptr),L"UpdateProcThreadAttribute");
 }
};
// 每个解码进程都由主进程创建，逐一核对令牌并显式列出句柄。
inline void launch(const P& app,S& command,STARTUPINFOW startup,HANDLE* handles,size_t count,
                   PROCESS_INFORMATION& pi,PSID sid){
 const bool isolate=!legacy();
 check((sid!=nullptr)==isolate&&count,denied);
 Attributes attr(isolate?3:1);
 attr.set(PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,sizeof(HANDLE)*count);
 SECURITY_CAPABILITIES caps{};caps.AppContainerSid=sid;
 DWORD optOut=1;
 // Win7 目标的 SDK 不公开这两个常量。使用 SECURITY_CAPABILITIES 和
 // ALL_APPLICATION_PACKAGES_POLICY 的固定编号，运行时验证系统是否支持。
 if(isolate){
  attr.set(ProcThreadAttributeValue(9,FALSE,TRUE,FALSE),&caps,sizeof(caps));
  attr.set(ProcThreadAttributeValue(15,FALSE,TRUE,FALSE),&optOut,sizeof(optOut));
 }
 STARTUPINFOEXW si{};si.StartupInfo=startup;si.StartupInfo.cb=sizeof(si);si.lpAttributeList=attr.list;
 wchar_t win[MAX_PATH],sys[MAX_PATH];
 auto w=GetSystemWindowsDirectoryW(win,MAX_PATH),n=GetSystemDirectoryW(sys,MAX_PATH);
 check(w&&w<MAX_PATH&&n&&n<MAX_PATH,unavailable);
 // 不传主进程的环境变量、当前用户的工作目录或未列出的可继承句柄。
 // CreateProcess 初始化 AppContainer 时需要 LOCALAPPDATA，由系统映射到配置目录。
 S env;
 if(isolate){
  vector<wchar_t> local(32768);
  auto length=GetEnvironmentVariableW(L"LOCALAPPDATA",local.data(),DWORD(local.size()));
  check(length&&length<local.size(),unavailable);
  env=L"LOCALAPPDATA="+S(local.data(),length)+L'\0';
 }
 env+=L"PANZIP_ANSI_CP="+to_wstring(GetACP())+L'\0'+L"PANZIP_OEM_CP="+to_wstring(GetOEMCP())+L'\0'+
       L"Path="+sys+L'\0'+L"SystemRoot="+win+L'\0'+L"WINDIR="+win+L'\0';
 require(CreateProcessW(app.c_str(),command.data(),nullptr,nullptr,TRUE,
      EXTENDED_STARTUPINFO_PRESENT|CREATE_UNICODE_ENVIRONMENT|CREATE_NO_WINDOW|CREATE_SUSPENDED,
      env.data(),sys,&si.StartupInfo,&pi),L"CreateProcessW");
 try{if(isolate)check(limited(pi.hProcess,sid),denied);}
 catch(...){
  TerminateProcess(pi.hProcess,255);WaitForSingleObject(pi.hProcess,INFINITE);
  CloseHandle(pi.hThread);CloseHandle(pi.hProcess);pi={};throw;
 }
}
} // namespace decodeSandbox
