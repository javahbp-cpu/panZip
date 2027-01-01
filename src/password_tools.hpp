#pragma once
#include "vault_consent.hpp"
namespace passwordTools {
// 仅作为候选提示。记录长度与首、中、尾各 16 KiB 的摘要，不保存路径。
constexpr wstring_view prefix=L"panZip:sample1:";
inline S fingerprint(const P& path){
 try{
  if(!uiPath::local(path))return {};
  Handle f(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  BY_HANDLE_FILE_INFORMATION stat{};LARGE_INTEGER length{};
  if(f.h==INVALID_HANDLE_VALUE||!GetFileInformationByHandle(f,&stat)||
     (stat.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_DIRECTORY))||
     !GetFileSizeEx(f,&length)||length.QuadPart<=0)return {};
  rarCrypto::Algorithm alg(BCRYPT_SHA256_ALGORITHM);rarCrypto::Hash hash;
  if(BCryptCreateHash(alg.h,&hash.h,nullptr,0,nullptr,0,0)<0||
     BCryptHashData(hash.h,(PUCHAR)&length,sizeof(length),0)<0)return {};
  BYTE buf[16384],digest[32];
  DWORD n=DWORD(min<LONGLONG>(sizeof(buf),length.QuadPart));
  auto last=length.QuadPart-n;
  for(auto pos:{0LL,last/2,last}){
   LARGE_INTEGER offset{};offset.QuadPart=pos;DWORD got=0;
   if(!SetFilePointerEx(f,offset,nullptr,FILE_BEGIN)||!ReadFile(f,buf,n,&got,nullptr)||got!=n||
      BCryptHashData(hash.h,buf,n,0)<0)return {};
   if(!last)break;
  }
  if(BCryptFinishHash(hash.h,digest,sizeof(digest),0)<0)return {};
  S id(prefix);
  for(auto b:digest)for(auto digit:{b>>4,b&15})id+=L"0123456789abcdef"[digit];
  return id;
 }catch(...){return {};}
}
inline bool bind(const S& name,S id){
 PCREDENTIALW record=nullptr;
 if(id.empty()||!CredReadW(name.c_str(),CRED_TYPE_GENERIC,0,&record))return false;
 bool ok=false;
 if(!record->Comment||!*record->Comment||wstring_view(record->Comment).starts_with(prefix)){
  auto copy=*record;copy.Comment=id.data();
  ok=CredWriteW(&copy,0)!=FALSE;
 }
 if(record->CredentialBlob)SecureZeroMemory(record->CredentialBlob,record->CredentialBlobSize);
 CredFree(record);return ok;
}
struct Clipboard{
 static constexpr UINT_PTR timer=0x5032;
 DWORD sequence=0;
 int retries=0;
 U deadline=0;
 bool owns(DWORD current,HWND owner,HWND expected)const{
  return sequence&&current==sequence&&owner==expected;
 }
 void expire(HWND owner,bool closing=false){
  if(!sequence)return;
  if(!closing&&GetTickCount64()<deadline)return;
  KillTimer(owner,timer);
  if(OpenClipboard(owner)){
   bool ok=!owns(GetClipboardSequenceNumber(),GetClipboardOwner(),owner)||EmptyClipboard();
   CloseClipboard();
   if(ok){sequence=0;return;}
  }
  if(!closing&&retries-->0&&SetTimer(owner,timer,250,callback))return;
  sequence=0;
 }
 static inline void CALLBACK callback(HWND,UINT,UINT_PTR,DWORD);
 bool copy(HWND owner,const S& value){
  auto type=RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
  if(!owner||!type||!OpenClipboard(owner))return false;
  auto len=(value.size()+1)*sizeof(wchar_t);
  auto h=GlobalAlloc(GMEM_MOVEABLE,len);
  auto block=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DWORD));
  bool ok=false;
  if(auto dst=h?GlobalLock(h):nullptr){
   memcpy(dst,value.c_str(),len);GlobalUnlock(h);
   if(block&&EmptyClipboard()&&SetClipboardData(type,block)){
    block=nullptr;
    if(SetClipboardData(CF_UNICODETEXT,h)){
     deadline=GetTickCount64()+30000;retries=12;
     ok=SetTimer(owner,timer,30000,callback)!=0;
     if(!ok)EmptyClipboard();
     h=nullptr;
    }
   }
  }
  if(h){if(auto dst=GlobalLock(h)){SecureZeroMemory(dst,len);GlobalUnlock(h);}GlobalFree(h);}
  if(block)GlobalFree(block);
  CloseClipboard();
  // Windows 关闭剪贴板时会补齐其他文本格式，此时序号才稳定。
  if(ok)sequence=GetClipboardSequenceNumber();
  return ok&&sequence;
 }
};
inline Clipboard clipboard;
inline void CALLBACK Clipboard::callback(HWND w,UINT,UINT_PTR,DWORD){clipboard.expire(w);}
}
