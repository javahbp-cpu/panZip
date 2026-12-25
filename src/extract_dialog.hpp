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
// 复用系统目录选择器。只列出计划的顶层结果，路径最终以磁盘上的重名处理为准。
inline S summary(const Archive& a,const vector<int>& selected){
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
 if(top.size()>40)top=top.substr(0,26)+L"…"+top.substr(top.size()-10);
 return L"解压后   "+top+((folder||many)?L"\\":L"")+L"       "+to_wstring(count)+L" 个文件    "+sizeText(total);
}
} // namespace extractionUI
