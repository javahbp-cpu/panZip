#pragma once
#include "choice.hpp"
#include "ui_path.hpp"
namespace afterExtract {
// 仅本次选择生效。保留原包是默认值，分卷、兼容解码和部分提取都不提供回收。
enum Action:DWORD { Stay=1, Open, Exit, Recycle, RecycleExit };
inline bool recycle(Action choice){return choice==Recycle||choice==RecycleExit;}
inline bool shouldExit(Action choice,bool recycled){return choice==Exit||(choice==RecycleExit&&recycled);}
inline bool allowed(const Archive& a){
 auto ext=lower(a.file.extension().wstring());
 return IsWindows8OrGreater()&&a.sourceStamp&&!a.locked&&a.file.is_absolute()&&a.file.native().size()<MAX_PATH&&
        a.file.root_name().native().size()==2&&uiPath::local(a.file)&&GetDriveTypeW(a.file.root_path().c_str())==DRIVE_FIXED&&
        !menu::part(a.file).number&&((ext==L".zip"&&a.fast&&!a.fromEngine)||
        (ext==L".7z"&&a.seven)||(ext==L".rar"&&a.rar&&a.rarVolumes.size()==1));
}
struct Options{
 Action choice=Stay;
 bool canRecycle=false,canPreview=false,preview=false;
 void setup(IFileDialogCustomize* ui){
  if(canPreview)ui->AddCheckButton(1703,tr(L"解压前预览目录"),preview);
  if(FAILED(ui->AddComboBox(1702)))return;
  ui->SetControlLabel(1702,tr(L"解压成功后"));
  ui->AddControlItem(1702,Stay,tr(L"解压后保持当前窗口"));
  ui->AddControlItem(1702,Open,tr(L"打开解压位置"));
  ui->AddControlItem(1702,Exit,tr(L"退出 panZip"));
  if(canRecycle){
   ui->AddControlItem(1702,Recycle,tr(L"将原包移到回收站…"));
   ui->AddControlItem(1702,RecycleExit,tr(L"回收原包并退出…"));
  }
  ui->SetSelectedControlItem(1702,choice);
 }
 void read(IFileDialogCustomize* ui){
  BOOL checked=FALSE;
  if(canPreview&&SUCCEEDED(ui->GetCheckButtonState(1703,&checked)))preview=checked;
  DWORD n=0;
  if(SUCCEEDED(ui->GetSelectedControlItem(1702,&n))&&n>=Stay&&n<=(canRecycle?RecycleExit:Exit))choice=Action(n);
 }
};
inline bool unchanged(const Archive& a){
 if(!allowed(a))return false;
 Handle file(fileIdentity::open(a.file));BY_HANDLE_FILE_INFORMATION id{};
 if(!GetFileInformationByHandle(file,&id)||id.nNumberOfLinks!=1||
    (id.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_READONLY|FILE_ATTRIBUTE_REPARSE_POINT)))return false;
 try{return a.sourceStamp->same(fileIdentity::info(file,false));}catch(...){return false;}
}
inline void toBin(HWND owner,const Archive& a){
 // 交给 Windows 回收，失败不降级到 DeleteFile。保留系统的永久删除警告。
 struct Operation{
  IFileOperation* op=nullptr;IShellItem* item=nullptr;
  ~Operation(){if(item)item->Release();if(op)op->Release();}
 } s;
 constexpr auto failed=L"回收原包未完成，请检查原文件和回收站。";
 check(SUCCEEDED(CoCreateInstance(CLSID_FileOperation,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&s.op)))&&
       SUCCEEDED(s.op->SetOwnerWindow(owner))&&
       SUCCEEDED(s.op->SetOperationFlags(FOF_ALLOWUNDO|FOFX_RECYCLEONDELETE|FOF_WANTNUKEWARNING))&&
       SUCCEEDED(SHCreateItemFromParsingName(a.file.c_str(),nullptr,IID_PPV_ARGS(&s.item)))&&
       SUCCEEDED(s.op->DeleteItem(s.item,nullptr)),failed);
 check(unchanged(a),tr(L"原包有变化或正在使用，已取消回收。"));
 BOOL stopped=TRUE;
 check(SUCCEEDED(s.op->PerformOperations())&&SUCCEEDED(s.op->GetAnyOperationsAborted(&stopped))&&!stopped&&
       !fs::exists(a.file),failed);
}
inline void openLocation(HWND w,const P& result){
 error_code ec;
 bool folder=fs::is_directory(result,ec);
 auto dir=folder?result:result.parent_path();
 bool available=!ec&&(folder||fs::is_directory(dir,ec));
 SHELLEXECUTEINFOW info{sizeof(info)};
 info.hwnd=w;info.lpVerb=L"open";info.lpFile=dir.c_str();info.nShow=SW_SHOW;
 // 工作线程没有消息循环，在退出 COM 前完成 Shell 的启动请求。
 if(!w){checkpoint();info.fMask=SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI;}
 check(available&&ShellExecuteExW(&info),tr(L"解压已完成，但无法打开保存位置。\n")+dir.native());
}
inline void openRemote(const P& result){
 // 在任务线程打开共享位置，断线时仍能响应窗口消息。
 auto hr=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 check(SUCCEEDED(hr),tr(L"解压已完成，但无法打开保存位置。"));
 struct ComScope{~ComScope(){CoUninitialize();}} scope;
 openLocation(nullptr,result);
}
inline bool apply(HWND w,Action choice,const Archive& archive,const P& result){
 if(result.empty()||choice==Stay)return false;
 if(choice==Open)openLocation(w,result);
 if(recycle(choice)){
  auto text=nameSafety::visible(archive.file.native())+tr(L"\n\n撤销解压不会还原原包。");
  if(chooseAction(w,tr(L"解压完成"),tr(L"将原压缩包移到回收站？"),text.c_str(),
     {{IDYES,tr(L"移到回收站")},{IDCANCEL,tr(L"保留原包")}})!=IDYES)return false;
  toBin(w,archive);return true;
 }
 return false;
}
}
