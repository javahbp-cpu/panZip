#pragma once
// Windows 可能把 AppContainer 的 ANSI/OEM 代码页都设为 65001。未指定编码的
// 老格式仍须和桌面进程使用相同的代码页。仅接受父进程重建环境中的两个数字。
namespace panZipLocale {
inline UINT value(LPCWSTR key,UINT fallback){
 wchar_t buf[8];
 DWORD n=GetEnvironmentVariableW(key,buf,8);
 if(!n||n>5)return fallback;
 UINT page=0;
 for(DWORD i=0;i<n;++i){
  if(buf[i]<L'0'||buf[i]>L'9')return fallback;
  page=page*10+(buf[i]-L'0');
 }
 // 沙箱内 IsValidCodePage 在代码页第一次使用前可能因注册表受限而失败。
 wchar_t test=0;
 return page>3&&page<=65535&&MultiByteToWideChar(page,0,"A",1,&test,1)==1&&test==L'A'?page:fallback;
}
inline UINT resolve(UINT page){
 if(page==CP_ACP){
  static const UINT ansi=value(L"PANZIP_ANSI_CP",GetACP());
  return ansi;
 }
 if(page==CP_OEMCP){
  static const UINT oem=value(L"PANZIP_OEM_CP",GetOEMCP());
  return oem;
 }
 return page;
}
}
