#pragma once
#include <exdisp.h>
#include <shlguid.h>
#include <uiautomation.h>
#include <wrl/client.h>

// 只认资源管理器文件列表的空白处。目录树、图标、虚拟目录和其他窗口仍由 OLE 处理。
namespace dragTarget {
using Microsoft::WRL::ComPtr;
struct Hit{
 HWND receiver{},list{},view{},root{};
 DWORD process=0;
 POINT point{};
 bool sameView(const Hit& h)const{
  return receiver==h.receiver&&list==h.list&&view==h.view&&root==h.root&&process==h.process;
 }
 bool same(const Hit& h)const{return sameView(h)&&point.x==h.point.x&&point.y==h.point.y;}
};
inline bool kind(HWND w,LPCWSTR name){
 wchar_t value[64]{};
 return GetClassNameW(w,value,int(size(value)))>0&&!wcscmp(value,name);
}
inline bool capture(HWND receiver,Hit& h){
 h={};h.receiver=receiver;
 if(!receiver||!GetPhysicalCursorPos(&h.point))return false;
 h.list=WindowFromPhysicalPoint(h.point);
 if(!h.list||!(kind(h.list,L"DirectUIHWND")||kind(h.list,L"SysListView32")))return false;
 h.root=GetAncestor(h.list,GA_ROOT);
 if(!kind(h.root,L"CabinetWClass")||!IsWindowVisible(h.list)||!IsWindowEnabled(h.list)||
    !GetWindowThreadProcessId(h.root,&h.process)||!h.process)return false;
 h.view=GetAncestor(h.list,GA_PARENT);
 while(h.view&&h.view!=h.root&&!kind(h.view,L"SHELLDLL_DefView"))h.view=GetAncestor(h.view,GA_PARENT);
 if(!h.view||h.view==h.root||(receiver!=h.view&&receiver!=h.list&&
    !(IsChild(h.view,receiver)&&IsChild(receiver,h.list))))return false;
 for(auto w:{h.list,h.view,receiver}){
  DWORD pid=0;
  if(!GetWindowThreadProcessId(w,&pid)||pid!=h.process)return false;
 }
 return true;
}
inline bool explorer(DWORD pid){
 Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
 wchar_t image[MAX_PATH]{},windows[MAX_PATH]{};
 DWORD len=size(image),n=GetSystemWindowsDirectoryW(windows,size(windows));
 return process.h&&n&&n<size(windows)&&QueryFullProcessImageNameW(process,0,image,&len)&&
        !_wcsicmp(image,(P(windows)/L"explorer.exe").c_str());
}
// 不把文件图标、文件夹名或列标题的父控件当成空白。先判断命中控件本身，再核对其宿主窗口。
inline bool background(const Hit& hit,int type,int pid,HWND host){
 return type==UIA_ListControlTypeId&&DWORD(pid)==hit.process&&host==hit.list;
}
inline bool blank(const Hit& hit){
 ComPtr<IUIAutomation> ui;
 ComPtr<IUIAutomationElement> item;
 if(FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&ui)))||
    FAILED(ui->ElementFromPoint(hit.point,&item))||!item)return false;
 CONTROLTYPEID type=0;int pid=0;
 if(FAILED(item->get_CurrentControlType(&type))||type!=UIA_ListControlTypeId||
    FAILED(item->get_CurrentProcessId(&pid)))return false;
 ComPtr<IUIAutomationTreeWalker> walker;
 for(int level=0;level<8;++level){
  UIA_HWND host{};
  if(FAILED(item->get_CurrentNativeWindowHandle(&host)))return false;
  if(host)return background(hit,type,pid,HWND(host));
  if(!walker&&FAILED(ui->get_RawViewWalker(&walker)))return false;
  ComPtr<IUIAutomationElement> parent;
  if(!walker||FAILED(walker->GetParentElement(item.Get(),&parent))||!parent)return false;
  item=std::move(parent);
 }
 return false;
}
inline P folder(const Hit& hit){
 ComPtr<IShellWindows> windows;
 long count=0;
 if(FAILED(CoCreateInstance(CLSID_ShellWindows,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&windows)))||
    FAILED(windows->get_Count(&count)))return {};
 for(long i=0;i<count;++i){
  VARIANT index{};index.vt=VT_I4;index.lVal=i;
  ComPtr<IDispatch> dispatch;ComPtr<IWebBrowser2> web;SHANDLE_PTR frame{};
  if(FAILED(windows->Item(index,&dispatch))||!dispatch||FAILED(dispatch.As(&web))||
     FAILED(web->get_HWND(&frame))||HWND(frame)!=hit.root)continue;
  // Windows 11 多个选项卡可能共用一个顶层窗口，必须由当前可见视图反查 PIDL。
  ComPtr<IServiceProvider> services;ComPtr<IShellBrowser> browser;ComPtr<IShellView> view;
  HWND handle{};
  if(FAILED(dispatch.As(&services))||
     FAILED(services->QueryService(SID_STopLevelBrowser,IID_PPV_ARGS(&browser)))||!browser||
     FAILED(browser->QueryActiveShellView(&view))||!view||
     FAILED(view->GetWindow(&handle))||handle!=hit.view||!IsWindowVisible(handle))continue;
  ComPtr<IFolderView> active;ComPtr<IPersistFolder2> location;
  PIDLIST_ABSOLUTE id=nullptr;
  if(FAILED(view.As(&active))||FAILED(active->GetFolder(IID_PPV_ARGS(&location)))||!location||
     FAILED(location->GetCurFolder(&id))||!id)return {};
  unique_ptr<ITEMIDLIST,decltype(&CoTaskMemFree)> freeId(id,CoTaskMemFree);
  ComPtr<IShellItem> item;SFGAOF attrs=0;
  constexpr SFGAOF required=SFGAO_FILESYSTEM|SFGAO_FOLDER;
  wchar_t path[MAX_PATH]{};
  if(FAILED(SHCreateItemFromIDList(id,IID_PPV_ARGS(&item)))||!item||
     FAILED(item->GetAttributes(required|SFGAO_LINK|SFGAO_STREAM,&attrs))||attrs!=required||
     !SHGetPathFromIDListW(id,path))return {};
  return path;
 }
 return {};
}
struct Destination{
 Hit hit;
 P path;
 fileIdentity::Stamp id;
 bool same(const Destination& after)const{
  return !path.empty()&&hit.same(after.hit)&&path==after.path&&id.file&&id.same(after.id);
 }
};
inline bool localFolder(const P& path){
 if(!path.is_absolute()||path.root_name().native().size()!=2||path.native()[1]!=L':'||
    path.native().size()>=MAX_PATH||path.lexically_normal()!=path)return false;
 auto drive=GetDriveTypeW(path.root_path().c_str());
 if(drive!=DRIVE_FIXED&&drive!=DRIVE_REMOVABLE)return false;
 for(auto csidl:{CSIDL_DESKTOPDIRECTORY,CSIDL_COMMON_DESKTOPDIRECTORY}){
  wchar_t desktop[MAX_PATH]{};
  if(FAILED(SHGetFolderPathW(nullptr,csidl|CSIDL_FLAG_DONT_VERIFY,nullptr,SHGFP_TYPE_CURRENT,desktop))||
     !_wcsicmp(desktop,path.c_str()))return false;
 }
 return true;
}
// 保存时锁住整条目录路径，禁止在解压期间把目标或祖先换成另一个目录。只允许普通本地文件夹。
struct Directory{
 vector<unique_ptr<Handle>> locks;
 fileIdentity::Stamp lock(const P& path){
  if(!localFolder(path))return {};
  P dir=path.root_path();fileIdentity::Stamp stamp;
  auto hold=[&]{
   DWORD access=FILE_READ_ATTRIBUTES;
   if(dir==path)access|=FILE_ADD_FILE|FILE_ADD_SUBDIRECTORY;
   auto h=make_unique<Handle>(CreateFileW(dir.c_str(),access,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
          OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
   if(h->h==INVALID_HANDLE_VALUE)return false;
   stamp=fileIdentity::info(h->h,false);
   if(!stamp.directory())return false;
   locks.push_back(std::move(h));return true;
  };
  if(dir==path){if(!hold())return {};}
  else for(auto part:path.relative_path()){
   if(part.empty())return {};
   dir/=part;if(!hold())return {};
  }
  wchar_t final[MAX_PATH+8]{};
  auto chars=GetFinalPathNameByHandleW(locks.back()->h,final,size(final),FILE_NAME_NORMALIZED|VOLUME_NAME_DOS);
  if(!chars||chars>=size(final)||_wcsicmp(final,extendedPath(path).c_str()))return {};
  return stamp;
 }
};
inline Destination resolve(const Hit& hit){
 if(!explorer(hit.process)||!blank(hit))return {};
 auto path=folder(hit);
 if(path.empty())return {};
 Directory directory;auto id=directory.lock(path);
 Hit now;
 if(!id.file||!capture(hit.receiver,now)||!now.sameView(hit))return {};
 return {hit,path,id};
}
// Shell 和 UIA 都可能等待别的进程。后台请求只拥有自己的快照，退出拖动后不再访问窗口对象或解码任务。
struct Probe{
 Hit hit;
 Handle ready{CreateEventW(nullptr,TRUE,FALSE,nullptr)};
 Destination result;
 U started=GetTickCount64();
 static DWORD WINAPI run(void* token){
  unique_ptr<shared_ptr<Probe>> owner(static_cast<shared_ptr<Probe>*>(token));
  auto& self=**owner;
  if(SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED))){
   try{self.result=resolve(self.hit);}catch(...){}
   CoUninitialize();
  }
  SetEvent(self.ready);return 0;
 }
 static shared_ptr<Probe> start(Hit hit){
  auto probe=make_shared<Probe>();probe->hit=hit;
  auto token=make_unique<shared_ptr<Probe>>(probe);
  if(!probe->ready.h||!QueueUserWorkItem(run,token.get(),WT_EXECUTEDEFAULT))return {};
  token.release();return probe;
 }
 bool done()const{return WaitForSingleObject(ready,0)==WAIT_OBJECT_0;}
 bool confirm(){
  // OLE 拖放线程是 STA，等待最终核对时仍需分派跨线程 COM 调用。
  DWORD index=0;
  return CoWaitForMultipleHandles(0,70,1,&ready.h,&index)==S_OK&&done();
 }
};
struct Hover{
 HWND receiver{};
 bool accepted=false,checking=false;
 shared_ptr<Probe> pending;
 Destination last;
 U observed=0;
 void enter(HWND target){
  receiver=target;accepted=false;last={};pending.reset();observed=0;
 }
 bool poll(){
  if(checking)return false;
  Hit hit;
  if(!accepted||!capture(receiver,hit)){last={};return false;}
  auto now=GetTickCount64();
  if(pending&&pending->done()){
   if(hit.sameView(pending->hit)&&now-pending->started<500){
    last=std::move(pending->result);observed=pending->started;
    last.hit=pending->hit;
   }
   pending.reset();
  }
  if(!pending&&(!last.hit.same(hit)||now-observed>=240))pending=Probe::start(hit);
  return last.hit.same(hit)&&now-observed<=500&&!last.path.empty();
 }
 S update(){return poll()?last.path.native():S{};}
 void feedback()noexcept{
  try{poll();}catch(...){last={};}
 }
 Destination release(DWORD keys){
  auto event=GetMessagePos();
  feedback();
  if(checking||!accepted||last.path.empty()||(keys&(MK_SHIFT|MK_MBUTTON|MK_RBUTTON))||
     (GetKeyState(VK_MENU)&0x8000)||GetTickCount64()-observed>500)return {};
  Hit hit;
  if(!capture(receiver,hit)||!hit.sameView(last.hit)||
     hit.point.x!=short(LOWORD(event))||hit.point.y!=short(HIWORD(event)))return {};
  // 允许在同一视图内移动，但最终命中点及控件必须从头核对，绝不沿用上一位置的空白判定。
  auto expected=last;expected.hit=hit;
  checking=true;struct Reset{bool& value;~Reset(){value=false;}} reset{checking};
  auto verify=Probe::start(hit);
  if(!verify||!verify->confirm()||!accepted||!expected.same(verify->result)||
     !capture(receiver,hit)||!hit.same(expected.hit))return {};
  return std::move(verify->result);
 }
};
}
