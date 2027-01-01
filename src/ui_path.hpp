#pragma once
namespace uiPath {
// 映射盘断开后，连 GetDriveType / GetVolumePathName 都可能等待重连。
// QueryDosDevice 只读取本机对象名，不访问共享目录。未知设备不参与自动预选。
inline bool disk(wchar_t letter){
 wchar_t drive[]=L"C:",target[1024]{};
 drive[0]=letter;
 return QueryDosDeviceW(drive,target,DWORD(size(target)))&&wstring_view(target).starts_with(L"\\Device\\HarddiskVolume");
}
template<class Device,class Attributes>
inline bool local(const P& path,Device device,Attributes attributes){
 auto name=path.native();
 size_t start=name.starts_with(L"\\\\?\\")?4:0;
 if(name.size()<start+3||name[start+1]!=L':'||(name[start+2]!=L'\\'&&name[start+2]!=L'/'))return false;
 auto letter=name[start];
 if(!((letter>=L'A'&&letter<=L'Z')||(letter>=L'a'&&letter<=L'z'))||!device(letter))return false;
 // 逐层检查，遇到目录链接立即停止，不能沿本机盘符下的链接探测网络。
 for(size_t i=start+3;i<name.size();){
  auto end=name.find_first_of(L"\\/",i);
  if(end==i){++i;continue;}
  if(end==S::npos)end=name.size();
  auto sep=name[end];
  name[end]=0;
  auto flags=attributes(name.c_str());
  name[end]=sep;
  if(flags==INVALID_FILE_ATTRIBUTES||(flags&FILE_ATTRIBUTE_REPARSE_POINT))return false;
  i=end+1;
 }
 return true;
}
inline bool local(const P& path){return local(path,disk,GetFileAttributesW);}
inline P initialFolder(const P& initial){
 if(initial.empty()||local(initial))return initial;
 // 显式指定本机位置，避免系统选择器又恢复到上次使用的失联共享目录。
 PWSTR raw=nullptr;
 if(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Profile,KF_FLAG_DONT_VERIFY,nullptr,&raw))){
  P profile(raw);CoTaskMemFree(raw);
  if(local(profile))return profile;
 }
 wchar_t windows[MAX_PATH]{};
 auto n=GetWindowsDirectoryW(windows,MAX_PATH);
 return n&&n<MAX_PATH?P(windows).root_path():P{};
}
}
