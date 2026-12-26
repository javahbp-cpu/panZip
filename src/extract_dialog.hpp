#pragma once
namespace extractionUI {
using namespace outputFiles;
constexpr UINT conflictMessage=WM_APP+63;
enum {Title=1600,Name,OldLabel,OldInfo,NewLabel,NewInfo,SkipButton,ReplaceButton};
inline S description(const WIN32_FILE_ATTRIBUTE_DATA& info){
 FILETIME local{};SYSTEMTIME time{};
 S text=sizeText(bytes(info));
 if(FileTimeToLocalFileTime(&info.ftLastWriteTime,&local)&&FileTimeToSystemTime(&local,&time)){
  wchar_t stamp[40];swprintf(stamp,40,L"     %04u-%02u-%02u  %02u:%02u:%02u",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond);
  text+=stamp;
 }
 return text;
}
inline INT_PTR CALLBACK conflictProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 if(msg==WM_INITDIALOG){appearance::dialog(w);
  auto& c=*(const Conflict*)b;
  SetDlgItemTextW(w,Name,c.path.c_str());
  if(c.canReplace){
   SetDlgItemTextW(w,Title,L"如选替换，原件会留在同一目录，后缀为 .panZip.bak");
   SetDlgItemTextW(w,OldInfo,description(c.existing).c_str());
   SetDlgItemTextW(w,NewInfo,description(c.incoming).c_str());
  }else{
   SetDlgItemTextW(w,Title,L"已有同名项目");
   for(int id:{OldLabel,NewLabel,NewInfo,ReplaceButton})ShowWindow(GetDlgItem(w,id),SW_HIDE);
   SetDlgItemTextW(w,OldInfo,L"保留两份会给新项目自动编号。");
  }
  return TRUE;
 }
 if(msg==WM_CLOSE){EndDialog(w,Cancel);return TRUE;}
 if(msg==WM_COMMAND){
  int id=LOWORD(a);
  if(id==IDOK||id==IDCANCEL||id==SkipButton||id==ReplaceButton){
   EndDialog(w,id==IDOK?Keep:id==SkipButton?Skip:id==ReplaceButton?Replace:Cancel);return TRUE;
  }
 }
 return FALSE;
}
inline Decision ask(const Conflict& conflict){
 checkpoint();
 return Decision(SendMessageW(win,conflictMessage,0,(LPARAM)&conflict));
}
// 盘符不同也可能是同一块盘。只推荐能确认磁盘编号的本地单盘卷。
inline DWORD diskNumber(wchar_t drive){
 wchar_t root[]=L"C:\\";root[0]=drive;
 if(GetDriveTypeW(root)!=DRIVE_FIXED)return MAXDWORD;
 wchar_t device[]=LR"(\\.\C:)";device[4]=drive;
 Handle volume(CreateFileW(device,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
 VOLUME_DISK_EXTENTS extents{};DWORD size=0;
 if(volume.h==INVALID_HANDLE_VALUE||
    !DeviceIoControl(volume,IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,nullptr,0,&extents,sizeof(extents),&size,nullptr)||
    size<sizeof(extents)||extents.NumberOfDiskExtents!=1)return MAXDWORD;
 return extents.Extents[0].DiskNumber;
}
inline bool separateDisk(DWORD system,DWORD source,DWORD candidate){
 return system!=MAXDWORD&&candidate!=MAXDWORD&&candidate!=system&&candidate!=source;
}
inline P alternateDisk(const P& file,U total){
 if(total<bulkZipBytes)return {};
 wchar_t windows[MAX_PATH]{};
 auto length=GetWindowsDirectoryW(windows,MAX_PATH);
 if(!length||length>=MAX_PATH||windows[1]!=L':')return {};
 auto system=diskNumber(windows[0]);
 if(system==MAXDWORD)return {};
 wchar_t sourceRoot[MAX_PATH]{};
 auto source=GetVolumePathNameW(file.c_str(),sourceRoot,MAX_PATH)&&wcslen(sourceRoot)==3
             ?diskNumber(sourceRoot[0]):MAXDWORD;
 static auto list=reinterpret_cast<decltype(&GetLogicalDrives)>(
  GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetLogicalDrives"));
 auto drives=list?list():0;
 for(unsigned i=0;i<26;++i){
  if(!(drives&(1u<<i)))continue;
  wchar_t root[]=L"C:\\";root[0]=wchar_t(L'A'+i);
  if(root[0]==windows[0]||root[0]==sourceRoot[0])continue;
  auto candidate=diskNumber(root[0]);
  if(!separateDisk(system,source,candidate))continue;
  DWORD flags=0;
  if(!GetVolumeInformationW(root,nullptr,0,nullptr,nullptr,&flags,nullptr,0)||(flags&FILE_READ_ONLY_VOLUME))continue;
  error_code ec;auto space=fs::space(root,ec);
  if(!ec&&space.available>=total)return root;
 }
 return {};
}
// 复用系统目录选择器。只列出计划的顶层结果，路径最终以磁盘上的重名处理为准。
inline S summary(const Archive& a,const vector<int>& selected,P* alternate=nullptr){
 if(alternate)alternate->clear();
 if(a.locked)return L"文件名已加密，输入密码后才能读取目录。";
 S top;bool many=false,folder=false;U total=0;size_t count=0;
 auto visit=[&](const Entry& e){
  if(!e.dir){++count;total+=e.size;}
  if(many)return;
  auto end=e.name.find(L'\\');
  auto name=e.name.substr(0,end);
  if(top.empty())top=name;
  else if(top!=name)many=true;
  folder|=e.dir||end!=S::npos;
 };
 if(selected.empty()){for(auto& e:a.files)visit(e);}
 else for(auto i:selected)visit(a.files.at(i));
 if(many)top=volumes::stem(a);
 if(alternate)*alternate=alternateDisk(a.file,total);
 if(top.size()>40)top=top.substr(0,26)+L"…"+top.substr(top.size()-10);
 return L"解压后   "+top+((folder||many)?L"\\":L"")+L"       "+to_wstring(count)+L" 个文件    "+sizeText(total);
}
} // namespace extractionUI
