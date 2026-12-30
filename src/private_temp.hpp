#pragma once
#include <sddl.h>

namespace privateTemp {
// 明文副本不继承共享临时目录的权限。创建时就限定访问范围，子项继承同一规则。
enum class Access { Private,Input,Program,Output };
inline bool create(const P& path,Access access=Access::Private,PSID package=nullptr){
 constexpr auto denied=L"无法保护临时文件，请将系统临时目录设在支持权限控制的磁盘上。";
 wchar_t volume[MAX_PATH];DWORD flags=0;
 check(GetVolumePathNameW(path.parent_path().c_str(),volume,MAX_PATH)&&
       GetVolumeInformationW(volume,nullptr,0,nullptr,nullptr,&flags,nullptr,0)&&
       (flags&FILE_PERSISTENT_ACLS),denied);
 Handle token;DWORD length=0;
 check(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token.h),denied);
 alignas(TOKEN_USER) BYTE buffer[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE];
 check(GetTokenInformation(token,TokenUser,buffer,sizeof(buffer),&length),denied);
 LPWSTR sid=nullptr;
 check(ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer)->User.Sid,&sid),denied);
 unique_ptr<void,decltype(&LocalFree)> user(sid,LocalFree);
 auto rules=S(L"D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;")+sid+L")";
 if(access!=Access::Private){
  LPWSTR raw=nullptr;
  check(package&&ConvertSidToStringSidW(package,&raw),denied);
  unique_ptr<void,decltype(&LocalFree)> app(raw,LocalFree);
  // 输入文件只读，程序文件可执行。输出根只允许列举、穿越和新建，子文件可修改但不可执行。
  if(access==Access::Output){
   rules+=S(L"(A;CI;0x1200af;;;")+raw+L")(A;OICIIO;0x13019f;;;"+raw+L")";
   rules+=L"(A;OICI;RC;;;OW)S:(ML;OICI;NW;;;LW)";
  }else rules+=S(L"(A;OICI;")+(access==Access::Program?L"GRGX":L"GR")+L";;;"+raw+L")";
 }
 PSECURITY_DESCRIPTOR sd=nullptr;
 check(ConvertStringSecurityDescriptorToSecurityDescriptorW(rules.c_str(),SDDL_REVISION_1,&sd,nullptr),denied);
 unique_ptr<void,decltype(&LocalFree)> descriptor(sd,LocalFree);
 SECURITY_ATTRIBUTES attr{sizeof(attr),sd,FALSE};
 return CreateDirectoryW(path.c_str(),&attr)!=FALSE;
}
}
