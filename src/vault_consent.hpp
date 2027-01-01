#pragma once
#include <asyncinfo.h>

// 只控制 panZip 对凭据库的访问。Windows 凭据仍属于当前用户。
namespace vaultConsent {
constexpr auto setting=L"VaultWindowsHello";
inline bool enabled(){
 DWORD value=0,size=sizeof(value);
 auto rc=RegGetValueW(HKEY_CURRENT_USER,menu::settings,setting,RRF_RT_REG_DWORD,nullptr,&value,&size);
 return rc==ERROR_SUCCESS?value!=0:rc!=ERROR_FILE_NOT_FOUND&&rc!=ERROR_PATH_NOT_FOUND;
}
// Windows SDK: UserConsentVerifierInterop.h 和
// IAsyncOperation<Windows.Security.Credentials.UI.UserConsentVerificationResult>。
struct Verifier:IInspectable{
 virtual HRESULT STDMETHODCALLTYPE RequestVerificationForWindowAsync(HWND,HSTRING,REFIID,void**)=0;
};
struct Operation:IInspectable{
 virtual HRESULT STDMETHODCALLTYPE put_Completed(IUnknown*)=0;
 virtual HRESULT STDMETHODCALLTYPE get_Completed(IUnknown**)=0;
 virtual HRESULT STDMETHODCALLTYPE GetResults(INT32*)=0;
};
constexpr GUID verifierId{0x39e050c3,0x4e74,0x441a,{0x8d,0xc0,0xb8,0x11,0x04,0xdf,0x94,0x9c}};
constexpr GUID operationId{0xfd596ffd,0x2318,0x558f,{0x9d,0xbe,0xd2,0x1d,0xf4,0x37,0x64,0xa5}};
struct Request{
 Operation* op=nullptr;
 IAsyncInfo* info=nullptr;
 void (WINAPI *uninit)()=nullptr;
 ~Request(){
  if(info){info->Close();info->Release();}
  if(op)op->Release();
  if(uninit)uninit();
 }
 bool start(HWND owner){
  // OleInitialize 已建立 STA。Win7 没有这些入口，不能静态导入。
  auto lib=GetModuleHandleW(L"combase.dll");if(!lib)return false;
  auto init=(HRESULT(WINAPI*)(int))GetProcAddress(lib,"RoInitialize");
  auto stop=(void(WINAPI*)())GetProcAddress(lib,"RoUninitialize");
  auto create=(HRESULT(WINAPI*)(PCWSTR,UINT32,HSTRING*))GetProcAddress(lib,"WindowsCreateString");
  auto freeString=(HRESULT(WINAPI*)(HSTRING))GetProcAddress(lib,"WindowsDeleteString");
  auto activate=(HRESULT(WINAPI*)(HSTRING,REFIID,void**))GetProcAddress(lib,"RoGetActivationFactory");
  if(!init||!stop||!create||!freeString||!activate||FAILED(init(0)))return false;
  uninit=stop;
  constexpr wchar_t cls[]=L"Windows.Security.Credentials.UI.UserConsentVerifier";
  HSTRING name=nullptr,message=nullptr;
  if(FAILED(create(cls,UINT32(size(cls)-1),&name)))return false;
  Verifier* verifier=nullptr;
  auto hr=activate(name,verifierId,(void**)&verifier);freeString(name);
  if(FAILED(hr)||!verifier)return false;
  auto label=tr(L"访问 panZip 密码库");
  if(SUCCEEDED(create(label,UINT32(wcslen(label)),&message))){
   hr=verifier->RequestVerificationForWindowAsync(owner,message,operationId,(void**)&op);
   freeString(message);
  }
  verifier->Release();
  return SUCCEEDED(hr)&&op&&SUCCEEDED(op->QueryInterface(__uuidof(IAsyncInfo),(void**)&info))&&info;
 }
};
template<class Result> int outcome(HRESULT hr,AsyncStatus state,Result result){
 if(FAILED(hr))return IDCANCEL;
 if(state==Started)return 0;
 INT32 answer=-1;
 return state==Completed&&SUCCEEDED(result(&answer))&&answer==0?IDOK:IDCANCEL;
}
inline INT_PTR CALLBACK dialog(HWND w,UINT msg,WPARAM a,LPARAM b){
 auto r=(Request*)GetWindowLongPtrW(w,GWLP_USERDATA);
 if(msg==WM_INITDIALOG){
  SetWindowLongPtrW(w,GWLP_USERDATA,b);appearance::dialog(w);
  PostMessageW(w,WM_APP+1,0,0);return TRUE;
 }
 if(!r)return FALSE;
 if(msg==WM_APP+1){
  if(!r->start(w)||!SetTimer(w,1,100,nullptr))EndDialog(w,IDCANCEL);
  return TRUE;
 }
 if(msg==WM_TIMER&&a==1&&r->info){
  AsyncStatus state=Started;auto hr=r->info->get_Status(&state);
  auto code=outcome(hr,state,[&](INT32* result){return r->op->GetResults(result);});
  if(code)EndDialog(w,code);
  return TRUE;
 }
 if(msg==WM_CLOSE||(msg==WM_COMMAND&&LOWORD(a)==IDCANCEL)){
  if(r->info)r->info->Cancel();
  EndDialog(w,IDCANCEL);return TRUE;
 }
 return FALSE;
}
inline bool verify(HWND w){
 Request request;
 if(DialogBoxParamW(appInst,MAKEINTRESOURCEW(161),w,dialog,(LPARAM)&request)==IDOK)return true;
 warning(tr(L"Windows Hello 验证未完成。请检查登录选项或手动输入密码。"),w);
 return false;
}
inline bool change(HWND w,DWORD value){
 if(!verify(w))return false;
 if(!RegSetKeyValueW(HKEY_CURRENT_USER,menu::settings,setting,REG_DWORD,&value,sizeof(value)))return true;
 warning(tr(L"无法保存设置。"),w);return false;
}
}
