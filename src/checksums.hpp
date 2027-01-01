#pragma once
namespace checksums {
struct Info{P file;S sha,crc;U length=0;};

// 读取磁盘上的文件本身。一次顺序读取同时算两种校验值，大文件也只占一块缓冲区。
inline Info calculate(const P& path){
 checkpoint();
 auto file=ioPath(path);
 Handle in(CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                       FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
 LARGE_INTEGER size{};
 check(in.h!=INVALID_HANDLE_VALUE&&GetFileType(in)==FILE_TYPE_DISK&&GetFileSizeEx(in,&size)&&size.QuadPart>=0,
       tr(L"文件不存在或正在写入，请稍后再试。"));
 U length=U(size.QuadPart);workers=1;doneBytes=0;totalBytes=length;
 updates::Algorithm alg(BCRYPT_SHA256_ALGORITHM);
 rarCrypto::Hash hash;
 check(BCryptCreateHash(alg.h,&hash.h,nullptr,0,nullptr,0,0)==0,tr(L"无法初始化 SHA-256。"));
 vector<BYTE> buffer(512u<<10);
 DWORD crc=0;
 for(U left=length;left;){
  checkpoint();DWORD got=0;
  check(ReadFile(in,buffer.data(),DWORD(min<U>(left,buffer.size())),&got,nullptr)&&got,tr(L"读取文件失败，未生成校验值。"));
  check(BCryptHashData(hash.h,buffer.data(),got,0)==0,tr(L"无法计算 SHA-256。"));
  crc=libdeflate_crc32(crc,buffer.data(),got);left-=got;doneBytes=length-left;
 }
 checkpoint();
 string digest(32,0);
 check(BCryptFinishHash(hash.h,(PUCHAR)digest.data(),DWORD(digest.size()),0)==0,tr(L"无法完成 SHA-256 校验。"));
 wchar_t value[9];swprintf(value,std::size(value),L"%08lX",crc);
 return {path,updates::hex(digest),value,length};
}
inline S comparison(const Info& info,S input){
 auto start=input.find_first_not_of(L" \r\n\t");
 if(start==S::npos)return tr(L"可粘贴 SHA-256 或 CRC32 进行核对。");
 input=input.substr(start,input.find_last_not_of(L" \r\n\t")-start+1);
 if((input.size()!=64&&input.size()!=8)||input.find_first_not_of(L"0123456789AaBbCcDdEeFf")!=S::npos)
  return tr(L"请输入 64 位 SHA-256 或 8 位 CRC32。");
 const auto& expected=input.size()==8?info.crc:info.sha;
 return (input.size()==8?S(L"CRC32"):S(L"SHA-256"))+(lower(input)==lower(expected)?tr(L" 一致"):tr(L" 不一致，请核对文件来源。"));
}
enum {Path=2010,Sha,Crc,CopySha,CopyCrc,Compare,Status,Another};
inline INT_PTR CALLBACK dialog(HWND w,UINT m,WPARAM a,LPARAM b){
 if(m==WM_INITDIALOG){
  auto& info=*(Info*)b;SetWindowLongPtrW(w,DWLP_USER,b);appearance::dialog(w);
  SetDlgItemTextW(w,Path,info.file.c_str());
  SetDlgItemTextW(w,Sha,info.sha.c_str());SetDlgItemTextW(w,Crc,info.crc.c_str());
  SendDlgItemMessageW(w,Compare,EM_SETLIMITTEXT,512,0);
  SetDlgItemTextW(w,Status,comparison(info,{}).c_str());
  SetFocus(GetDlgItem(w,Compare));return FALSE;
 }
 if(m==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
 if(m!=WM_COMMAND)return FALSE;
 int id=LOWORD(a);
 if(id==IDCANCEL||id==IDOK||id==Another){EndDialog(w,id);return TRUE;}
 if(id==Compare&&HIWORD(a)==EN_CHANGE){
  auto info=(Info*)GetWindowLongPtrW(w,DWLP_USER);
  if(info)SetDlgItemTextW(w,Status,comparison(*info,field(GetDlgItem(w,Compare))).c_str());
  return TRUE;
 }
 if(id==CopySha||id==CopyCrc){
  auto box=GetDlgItem(w,id==CopySha?Sha:Crc);
  SendMessageW(box,EM_SETSEL,0,-1);SendMessageW(box,WM_COPY,0,0);
  SetFocus(box);return TRUE;
 }
 return FALSE;
}
}
