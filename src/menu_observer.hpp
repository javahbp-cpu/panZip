#pragma once
#include "menu_trace.hpp"

namespace menuCheck {
// 只读传统菜单窗口。资源管理器可预取命令，调用 GetState 不能证明菜单真的展开了。
struct Popup{
 bool seen=false,readable=false,found=false,visible=false;
 void inspect(HWND window){
  if(!IsWindowVisible(window))return;
  seen=true;
  MENUBARINFO bar{sizeof(bar)};
  if(!GetMenuBarInfo(window,OBJID_CLIENT,0,&bar)||!bar.hMenu)return;
  RECT bounds{};
  if(!GetWindowRect(window,&bounds))return;
  int n=GetMenuItemCount(bar.hMenu);
  if(n<=0)return;
  for(int i=0;i<min(n,512);++i){
   wchar_t label[96]{};
   if(!GetMenuStringW(bar.hMenu,i,label,96,MF_BYPOSITION))continue;
   readable=true;
   S name(label);name.resize(min(name.size(),name.find(L'\t')));
   name.erase(remove(name.begin(),name.end(),L'&'),name.end());
   if(_wcsicmp(name.c_str(),L"panZip"))continue;
   found=true;
   RECT item{},overlap{};
   if(GetMenuItemRect(nullptr,bar.hMenu,i,&item)&&IntersectRect(&overlap,&item,&bounds)&&
      MonitorFromRect(&overlap,MONITOR_DEFAULTTONULL)&&IsWindowVisible(window))visible=true;
   break;
  }
 }
};
struct Observation{
 Popup popup;
 menuTrace::Data calls{};
 bool standard=false,connected=false,sampling=false,incomplete=false;
 S summary()const{
  using namespace menuTrace;
  auto f=calls.flags;
  if((f&Failed)&&(f&Started))return L"本次既有启动成功也有失败，请只复现一次并核对错误码。";
  if(f&Failed)return L"资源管理器调用了命令，但启动失败。请查看报告中的错误码。";
  if(f&Started)return L"资源管理器已启动 panZip。若任务未完成，请检查打开或解压时的提示。";
  if(popup.visible)return L"在资源管理器的传统菜单中检测到可见的 panZip 条目。";
  if(popup.found)return L"传统菜单中有 panZip 条目，未能核实屏幕位置。";
  if(!standard)return L"请核对菜单模式。兼容菜单只支持单选，不调用标准菜单组件。";
  if(!connected)return L"未能连接资源管理器。请关闭其他诊断窗口后重试。";
  if(f&Enabled)return L"组件已返回可用，尚未确认显示。仍看不到时可试用兼容菜单。";
  if(f&Hidden)return L"组件返回隐藏。请在本地文件夹单选一个 ZIP 文件重试。";
  if(f)return L"已收到菜单调用，尚未确认显示。请展开 panZip 子菜单再试。";
  if(popup.seen)return L"检测到传统菜单，未记录到本版组件调用。请核对菜单设置或试用兼容菜单。";
  return L"未捕获传统菜单。Windows 11 请右键单个 ZIP，点「显示更多选项」并停留一秒。";
 }
 S text()const{
  using namespace menuTrace;
  auto f=calls.flags;
  S out=L"传统菜单    ";
  out+=popup.visible?L"检测到 panZip 条目和屏幕内显示区域":popup.found?L"找到 panZip，显示区域未确认":
       !sampling?L"未能开始采样":!popup.seen?L"未捕获传统菜单窗口":!popup.readable?L"菜单窗口已出现，无法读取条目":L"已读到菜单，采样时未找到 panZip";
  out+=L"\r\n";
  if(sampling&&!popup.seen)out+=L"Windows 11    若底部有「显示更多选项」，请点它进入传统菜单。一级菜单不在检测范围内。\r\n";
  if(!standard)return out+L"调用跟踪    当前未使用本版标准菜单。\r\n";
  if(!connected)return out+L"调用跟踪    未能建立诊断通道。\r\n";
  if(incomplete)out+=L"调用跟踪    部分资源管理器进程未能连接。\r\n";
  if(!f)return out+L"资源管理器    未捕获本版组件调用，无法据此认定拦截。\r\n";
  out+=L"资源管理器    已调用本版组件";
  if(f&Created)out+=L"  创建接口";
  if(f&Properties)out+=L"  查询属性";
  if(f&Title)out+=L"  请求标题";
  out+=L"\r\n入口状态    ";
  out+=(f&Enabled)?((f&Hidden)?L"曾返回可用和隐藏":L"已返回可用"):(f&Hidden)?L"已返回隐藏":L"未捕获状态返回";
  if(f&StateFailed)out+=L"  状态查询失败";
  out+=L"\r\n子菜单    ";
  out+=(f&Extract)?L"检测到可用的解压命令":(f&Available)?L"有可用命令，未捕获可用的解压命令":
       (f&Returned)?L"已返回子命令":(f&Enumerated)?L"已请求枚举":L"未捕获子命令请求";
  out+=L"\r\n命令执行    ";
  out+=(f&Started)?L"已启动 panZip，任务结果需另行核对":(f&Invoked)?L"已收到调用":L"未捕获命令执行";
  if(f&Failed)out+=L"  存在启动失败";
  if(calls.error)out+=L"  HRESULT "+code(calls.error);
  return out+L"\r\n";
 }
};
struct Observer{
 static constexpr UINT_PTR timer=254;
 ULONGLONG deadline=0;
 map<DWORD,menuTrace::Reader> hosts;
 Observation result;
 void start(HWND w,bool standard){
  result={};result.standard=standard;deadline=GetTickCount64()+300000;
  wchar_t windows[MAX_PATH]{};
  auto n=GetWindowsDirectoryW(windows,MAX_PATH);
  if(!n||n>=MAX_PATH)return;
  S explorer=S(windows)+L"\\explorer.exe";
  Handle processes(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0));
  PROCESSENTRY32W p{sizeof(p)};
  DWORD session=0;
  if(!ProcessIdToSessionId(GetCurrentProcessId(),&session)||!Process32FirstW(processes,&p))return;
  do{
   DWORD id=0,pid=p.th32ProcessID;
   if(_wcsicmp(p.szExeFile,L"explorer.exe")||!ProcessIdToSessionId(pid,&id)||id!=session)continue;
   Handle h(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid));
   wchar_t image[MAX_PATH];DWORD len=MAX_PATH;
   if(!h.h||!QueryFullProcessImageNameW(h,0,image,&len)||_wcsicmp(explorer.c_str(),image))continue;
   auto& reader=hosts[pid];
   if(standard){
    if(reader.start(pid))result.connected=true;else result.incomplete=true;
   }
  }while(Process32NextW(processes,&p));
  result.sampling=!hosts.empty()&&SetTimer(w,timer,150,nullptr)!=0;
 }
 void sample(){
  if(result.popup.visible)return;
  HWND popup=nullptr;
  for(int i=0;i<64&&(popup=FindWindowExW(nullptr,popup,L"#32768",nullptr));++i){
   DWORD pid=0;GetWindowThreadProcessId(popup,&pid);
   if(hosts.count(pid))result.popup.inspect(popup);
  }
 }
 void stop(HWND w){
  KillTimer(w,timer);
  for(auto& entry:hosts){
   auto data=entry.second.read();
   result.calls.flags|=data.flags;
   if(data.error)result.calls.error=data.error;
  }
  hosts.clear();
 }
};
}
