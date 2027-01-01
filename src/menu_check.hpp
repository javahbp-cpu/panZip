#pragma once
#include "appearance.hpp"
#include <tlhelp32.h>
#include "menu_evidence.hpp"

namespace menuCheck {
using namespace integration;
struct Report{
 S details,advice;
 int issues=0;
 bool restricted=false,oldOnly=false,standard=false;
 S settingsState,fileState,loaderState;
 void add(const S& label,const S& text,const S& tip={}){
  if(!tip.empty()){
   if(advice.empty())advice=tip;
   ++issues;
  }
  if(label==L"桌面进程"||label==L"当前组件")loaderState+=text;
  else if(label==L"菜单程序"||label==L"菜单组件"||label==L"组件校验")fileState+=text;
  else if(label!=L"系统"&&label!=L"panZip")settingsState+=text;
  details+=(tip.empty()?L"    ":L"!  ")+label+L"    "+text+L"\r\n";
 }
 S summary()const{
  return issues?L"发现 "+to_wstring(issues)+L" 项需要检查。"+advice:L"检查未发现异常。请选中文件，按 Shift + F10 查看传统菜单。";
 }
 template<class F>void section(const S& label,F fn){
  try{fn();}
  catch(const S& msg){add(label,msg,L"请查看下方检查结果，确认菜单设置和权限。");}
  catch(...){add(label,L"无法完成检查",L"请检查菜单文件是否可读。");}
 }
};
constexpr auto settingsTip=L"点「菜单设置」，按提示添加、升级或修复。";
constexpr auto policyTip=L"请联系管理员核对策略，或查看安全软件的拦截记录。";
constexpr auto switchTip=L"请核对系统限制。标准菜单不可用时，可在菜单设置中选择兼容菜单。";
constexpr auto fileTip=L"请先检查安全软件的隔离记录，再通过菜单设置重新安装。";
S code(DWORD n){wchar_t value[16];swprintf(value,16,L"0x%08lX",n);return value;}
bool value(HKEY root,const S& path,const S& name,bool flag=false){
 DWORD number=0,n=sizeof(number);
 LSTATUS rc=flag?RegGetValueW(root,path.c_str(),name.c_str(),RRF_RT_REG_DWORD,nullptr,&number,&n):
                 RegGetValueW(root,path.c_str(),name.c_str(),RRF_RT_ANY,nullptr,nullptr,nullptr);
 if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return false;
 if(rc!=ERROR_SUCCESS)throw S(L"读取失败，Windows 错误 ")+to_wstring(rc);
 return !flag||number!=0;
}
void policies(Report& r,bool single){
 const S base=L"Software\\Microsoft\\Windows\\CurrentVersion\\",ext=base+L"Shell Extensions\\",pol=base+L"Policies\\Explorer";
 bool approved=false,enforce=false;
 for(auto root:{HKEY_CURRENT_USER,HKEY_LOCAL_MACHINE}){
  S scope=root==HKEY_CURRENT_USER?L"当前用户":L"本机";
  r.section(scope+L"策略",[&]{
   bool off=value(root,pol,L"NoViewContextMenu",true),blocked=value(root,ext+L"Blocked",guid);
   if(off)r.add(scope,L"NoViewContextMenu 已禁止资源管理器右键菜单",policyTip);
   r.restricted|=blocked||off;
   if(blocked)r.add(scope,L"标准扩展列入 Shell Extensions\\Blocked",single?L"":policyTip);
   enforce|=value(root,pol,L"EnforceShellExtensionSecurity",true);
   approved|=value(root,ext+L"Approved",guid);
   if(!off&&!blocked)r.add(scope,L"未发现禁用右键或屏蔽 panZip 的注册表项");
  });
 }
 r.restricted|=enforce&&!approved;
 if(enforce)r.add(L"扩展审批",approved?L"已列入允许名单":L"系统要求审批，未查到允许记录",single||approved?L"":policyTip);
}
// 仅检查桌面资源管理器是否已加载组件，不尝试注入、重启或修改其他进程。
bool pathMatches(const P& left,const P& right){return lower(left.lexically_normal().wstring())==lower(right.lexically_normal().wstring());}
void explorer(Report& r,const P& lib,bool standard){
 DWORD pid=0;GetWindowThreadProcessId(GetShellWindow(),&pid);
 if(!pid){r.add(L"桌面进程",L"未找到资源管理器窗口");return;}
 Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE,pid));
 MODULEENTRY32W item{sizeof(item)};
 if(snapshot.h==INVALID_HANDLE_VALUE||!Module32FirstW(snapshot,&item)){
  r.add(L"桌面进程",L"无法读取模块列表，Windows 错误 "+to_wstring(GetLastError()));return;
 }
 bool current=false,old=false;
 do{
  if(!_wcsicmp(item.szModule,L"panZipShell.dll")||!_wcsicmp(item.szModule,L"FengZipShell.dll")){
   if(pathMatches(item.szExePath,lib))current=true;else old=true;
  }
 }while(Module32NextW(snapshot,&item));
 r.oldOnly=old&&standard&&!current;
 if(old)r.add(L"桌面进程",L"检测到其他路径的菜单组件",standard&&!current?L"请保存工作，重新登录 Windows 后再检查菜单。":L"");
 if(standard)r.add(L"当前组件",current?L"桌面进程已加载":L"桌面进程暂未加载，不能据此判定拦截");
}
template<class T>struct Com{
 T* p=nullptr;
 ~Com(){if(p)p->Release();}
};
void testDll(Report& r,const P& lib,string_view dll,const menu::Order& order,bool single){
 // 只测试与内置组件逐字节一致的 DLL。持有禁止写入和删除的句柄直到检测结束。
 Handle lock(CreateFileW(lib.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 if(lock.h==INVALID_HANDLE_VALUE){r.add(L"组件读取",L"Windows 错误 "+to_wstring(GetLastError()),fileTip);return;}
 LARGE_INTEGER size{};DWORD n=0;string buf(dll.size(),0);
 if(!GetFileSizeEx(lock,&size)||size.QuadPart!=LONGLONG(dll.size())||
    !ReadFile(lock,buf.data(),DWORD(buf.size()),&n,nullptr)||n!=buf.size()||buf!=dll){
  r.add(L"组件校验",L"与内置 DLL 不一致，已跳过加载",fileTip);return;
 }
 r.add(L"组件校验",L"panZipShell.dll 与内置文件一致");
 if(r.restricted){r.add(L"扩展自检",L"检测到限制，已跳过加载");return;}
 if(single){r.add(L"兼容模式",L"使用静态命令，无需加载扩展");return;}
 std::unique_ptr<std::remove_pointer_t<HMODULE>,decltype(&FreeLibrary)> module(LoadLibraryExW(lib.c_str(),nullptr,0),FreeLibrary);
 if(!module){r.add(L"组件加载",L"Windows 错误 "+to_wstring(GetLastError()),switchTip);return;}
 wchar_t actual[32768];
 if(!GetModuleFileNameW(module.get(),actual,32768)||!pathMatches(actual,lib)){
  r.add(L"组件加载",L"路径与本版不一致",fileTip);return;
 }
 auto factory=reinterpret_cast<decltype(&DllGetClassObject)>(GetProcAddress(module.get(),"DllGetClassObject"));
 Com<IClassFactory> f;Com<IExplorerCommand> cmd;Com<IEnumExplorerCommand> items;
 HRESULT hr=factory?factory(menu::clsid,IID_PPV_ARGS(&f.p)):E_NOINTERFACE;
 if(SUCCEEDED(hr))hr=f.p->CreateInstance(nullptr,IID_PPV_ARGS(&cmd.p));
 if(SUCCEEDED(hr)){
  PWSTR icon=nullptr;hr=cmd.p->GetIcon(nullptr,&icon);
  bool valid=SUCCEEDED(hr)&&icon&&pathMatches(icon,(lib.parent_path()/L"panZip.exe").wstring()+L",0");
  CoTaskMemFree(icon);
  if(!valid)r.add(L"组件图标",L"无法取得正确的图标路径",fileTip);
  hr=cmd.p->EnumSubCommands(&items.p);
 }
 if(FAILED(hr)){r.add(L"菜单接口",L"COM 错误 "+code(hr),switchTip);return;}
 menu::Presets presets;menu::readPresets(presets);
 menu::Layout layout(order,presets);
 unsigned count=0;
 for(int i=0;i<layout.size;i++){
  auto id=layout.entries[i];if(id&menu::hidden)continue;
  Com<IExplorerCommand> item;GUID key=menu::clsid,got{};key.Data1+=id;
  if(items.p->Next(1,&item.p,nullptr)!=S_OK||FAILED(item.p->GetCanonicalName(&got))||got!=key){
   r.add(L"菜单命令",L"返回的命令或顺序与设置不符",settingsTip);return;
  }
  ++count;
 }
 Com<IExplorerCommand> end;
 if(items.p->Next(1,&end.p,nullptr)!=S_FALSE){r.add(L"菜单命令",L"发现额外命令",settingsTip);return;}
 r.add(L"接口自检",L"panZip 进程加载成功，枚举 "+to_wstring(count)+L" 条命令");
}
bool hiddenKey(const S& key){
 return hasValue(key,L"LegacyDisable")||hasValue(key,L"Extended")||hasValue(key,hideNormal);
}
void inspectSingle(Report& r,const P& app){
 for(auto& key:singleKeys){
  S label=key==singleKeys[0]?L"文件菜单":L"文件夹菜单";
  r.section(label,[&]{
   if(!ours(key)){r.add(label,L"未注册",settingsTip);return;}
   if(hiddenKey(key))r.add(label,L"已隐藏或仅按 Shift 显示",policyTip);
   int i=0;S broken;
   for(auto action:singleActions){
    if(key==singleKeys[1]&&action<menu::Pack)continue;
    auto sub=key+L"\\shell\\0"+to_wstring(++i);
    if(hiddenKey(sub)||get(sub,L"MUIVerb")!=menu::title(action)||get(sub,L"MultiSelectModel")!=L"Single"||
       get(sub+L"\\command")!=singleCommand(app,action))broken+=S(L"  ")+menu::title(action);
   }
   if(!broken.empty())r.add(label,L"缺失、隐藏或参数异常"+broken,settingsTip);
   else if(!singleValid(key,app))r.add(label,L"标题、图标或单选设置有误",settingsTip);
   else r.add(label,to_wstring(i)+L" 条命令参数正确");
  });
 }
}
void effectiveKey(Report& r,const S& key,LPCWSTR field,const S& expected){
 wchar_t text[32768]{};DWORD n=sizeof(text);
 auto rc=RegGetValueW(HKEY_CLASSES_ROOT,key.substr(classes.size()).c_str(),field,RRF_RT_REG_SZ,nullptr,text,&n);
 if(rc!=ERROR_SUCCESS||expected!=text)r.add(L"系统合并注册表",field?L"实际菜单入口与用户设置不符":L"实际 DLL 路径与用户设置不符",policyTip);
 else r.add(L"系统合并注册表",field?L"菜单入口匹配":L"组件路径匹配");
}
Report inspectMenu(const P& dir,const P& source,string_view dll,bool system=true){
 Report r;
 r.add(L"panZip",decode(updates::version)+L"  Windows x64");
 if(system){
  OSVERSIONINFOW ver{sizeof(ver)};
  auto versionFn=reinterpret_cast<LONG(WINAPI*)(OSVERSIONINFOW*)>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion"));
  if(versionFn&&!versionFn(&ver))r.add(L"系统",L"Windows "+to_wstring(ver.dwMajorVersion)+L"."+to_wstring(ver.dwMinorVersion)+L"  内部版本 "+to_wstring(ver.dwBuildNumber));
 }
 bool single=false,off=false,previous=false;
 r.section(L"菜单状态",[&]{
  single=compatible();previous=!previousFolder(dir).empty();
  off=!hasKey(verb)&&!hasKey(server);
  if(off){
   bool removed=get(menu::settings,menuPreference)==L"0";
   r.add(L"菜单状态",removed?L"用户已关闭，需手动添加":L"当前用户尚未注册",settingsTip);
  }else if(previous)r.add(L"菜单状态",L"仍在使用旧版本",settingsTip);
  else r.add(L"菜单模式",single?L"兼容菜单，仅支持单选":L"标准菜单");
  if(!legacy(source).empty())r.add(L"旧版菜单",L"存在旧版单项命令",settingsTip);
 });
 r.standard=!off&&!single&&!previous;
 if(system)explorer(r,shellLibrary(dir),!off&&!single);
 policies(r,single);
 if(!off&&!previous){
  r.section(L"注册项",[&]{
   auto id=get(verb,L"ExplorerCommandHandler"),path=get(handler);
   if((!id.empty()&&id!=guid)||(!path.empty()&&P(path)!=shellLibrary(dir)))
    r.add(L"注册冲突",L"同名入口或组件由其他路径占用，未修改",L"请确认有无其他版本，不要手动删除注册表项。");
   else if(id.empty()||path.empty())r.add(L"注册项",L"缺少菜单入口或 COM 组件路径",settingsTip);
   else{
    r.add(L"注册项",L"菜单入口与 DLL 路径匹配");
    if(system){effectiveKey(r,verb,L"ExplorerCommandHandler",guid);effectiveKey(r,handler,nullptr,path);}
   }
   if(get(handler,L"ThreadingModel")!=L"Apartment"||get(verb,L"MultiSelectModel")!=L"Player"||
      get(verb,L"MUIVerb")!=menu::title(menu::Root))r.add(L"注册项",L"标题、线程模型或多选设置异常",settingsTip);
   if(get(verb,L"Icon")!=(dir/L"panZip.exe").wstring()+L",0")r.add(L"菜单图标",L"图标路径错误",settingsTip);
   for(auto field:{L"LegacyDisable",L"Extended",hideNormal})if((wstring_view(field)!=hideNormal||!single)&&hasValue(verb,field))
    r.add(L"可见性",S(field)+L" 已设置，菜单可能隐藏",policyTip);
  });
  r.section(L"自定义命令",[&]{
   auto order=menu::readOrder();S hidden;
   for(auto id:order)if(id&menu::hidden)hidden+=S(L"  ")+menu::title(menu::actionOf(id));
   if(!single){
    menu::Order raw{};DWORD n=sizeof(raw);
    if(hasValue(menu::settings,menu::orderKey)&&(RegGetValueW(HKEY_CURRENT_USER,menu::settings,menu::orderKey,RRF_RT_REG_BINARY,nullptr,raw.data(),&n)!=ERROR_SUCCESS||n!=sizeof(raw)||!menu::valid(raw)))
     r.add(L"自定义命令",L"设置无效，已使用默认顺序",L"请在「自定义右键菜单」中恢复默认并保存。");
    if(!hidden.empty())r.add(L"手动隐藏",hidden+L"（可在自定义菜单中恢复）");
    menu::Presets presets;
    if(!menu::readPresets(presets))r.add(L"快捷操作",L"设置无效，已跳过快捷操作",L"请重新保存自定义右键菜单。");
    else if(presets.count)r.add(L"快捷操作",L"已保存 "+to_wstring(presets.count)+L" 项");
   }
   checkPaths(dir,{});
   auto app=dir/L"panZip.exe",lib=shellLibrary(dir);
   if(!single&&duplicateSingle(app))r.add(L"重复菜单",L"标准菜单和兼容菜单同时存在",settingsTip);
   if(!present(app))r.add(L"菜单程序",L"panZip.exe 缺失、为空或不可读",settingsTip);
   else if(!sameProgram(app,source))r.add(L"菜单程序",L"与当前运行的 EXE 不一致",fileTip);
   else r.add(L"菜单程序",L"panZip.exe 内容一致");
   if(!present(lib))r.add(L"菜单组件",L"panZipShell.dll 缺失、为空或不可读",settingsTip);
   else testDll(r,lib,dll,order,single);
  });
 }
 if(single)inspectSingle(r,dir/L"panZip.exe");
 else r.section(L"兼容菜单",[&]{
  for(auto& key:singleKeys)if(hasKey(key)){
   if(ours(key))r.add(L"兼容菜单",L"发现残留入口",L"请确认是否出现了重复菜单。");
   break;
  }
 });
 r.details+=L"\r\n在 Windows 11 上，选中文件后按 Shift + F10 或点“显示更多选项”。\r\n";
 if(!single)r.details+=r.restricted?L"请检查系统策略和防护日志。":L"解压命令只对支持的压缩包显示。仍看不到菜单时，请检查防护日志或试用兼容菜单。";
 if(!r.advice.empty())r.details+=L"\r\n\r\n建议    "+r.advice;
 r.details+=L"\r\n";
 return r;
}
// 比较时只公开哪一组状态发生了变化，不保存真实文件名、进程命令行或安全日志。
struct Snapshot{
 S registry,components,loader;
 static Snapshot capture(const P& dir,const Report& r){
  Snapshot x;
  for(auto& key:{verb,handler,singleKeys[0],singleKeys[1]}){
   HKEY k=nullptr;FILETIME stamp{};
   auto error=RegOpenKeyExW(HKEY_CURRENT_USER,key.c_str(),0,KEY_QUERY_VALUE,&k);
   if(!error){
    error=RegQueryInfoKeyW(k,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,&stamp);
    RegCloseKey(k);
   }
   x.registry+=to_wstring(error)+L":"+to_wstring(stamp.dwHighDateTime)+L":"+to_wstring(stamp.dwLowDateTime)+L";";
  }
  for(auto& path:{dir/L"panZip.exe",shellLibrary(dir)}){
   WIN32_FILE_ATTRIBUTE_DATA a{};
   bool ok=GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&a)!=FALSE;
   x.components+=to_wstring(ok)+L":"+to_wstring(a.nFileSizeLow)+L":"+to_wstring(a.ftLastWriteTime.dwHighDateTime)+L":"+to_wstring(a.ftLastWriteTime.dwLowDateTime)+L";";
  }
  x.registry+=r.settingsState;x.components+=r.fileState;x.loader=r.loaderState;
  return x;
 }
 S compare(const Snapshot& after)const{
  S out;
  if(registry!=after.registry)out+=L"注册项或菜单配置  ";
  if(components!=after.components)out+=L"组件文件  ";
  if(loader!=after.loader)out+=L"桌面资源管理器加载状态  ";
  return out.empty()?L"复现前后未发现上述状态变化。\r\n":L"已确认变化    "+out+L"（无法据此识别修改者）\r\n";
 }
};
void permissionChecks(Report& report,const P& dir){
 // 仅请求访问权限，不创建文件、不写入注册表。
 if(GetFileAttributesW(dir.c_str())!=INVALID_FILE_ATTRIBUTES){
  Handle h(CreateFileW(dir.c_str(),FILE_ADD_FILE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,
                       FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  if(h.h==INVALID_HANDLE_VALUE){
   auto err=GetLastError();report.add(L"目录权限",L"未能取得新建文件权限，错误 "+to_wstring(err),policyTip);
  }else report.add(L"目录权限",L"允许创建文件");
 }
 for(auto& key:{verb,handler}){
  HKEY k=nullptr;
  auto e=RegOpenKeyExW(HKEY_CURRENT_USER,key.c_str(),0,KEY_SET_VALUE,&k);
  if(!e)RegCloseKey(k);
  else if(e!=ERROR_FILE_NOT_FOUND&&e!=ERROR_PATH_NOT_FOUND)
   report.add(L"注册表权限",S(key==verb?L"菜单入口":L"组件注册项")+L"无法取得写权限，错误 "+to_wstring(e),policyTip);
 }
 if(registrationError)report.add(L"本次运行",L"菜单写入曾失败，Windows 错误 "+to_wstring(registrationError),settingsTip);
}
}
#include "menu_observer.hpp"
namespace menuCheck {
struct Diagnosis{
 Observer observer;
 Report report;
 Snapshot before;
 evidence::Window range{};
 bool watching=false,compared=false;
 S difference;
 evidence::Result events,imported;
 void show(HWND w)const{
  using namespace evidence;
  S details=L"检查时段    "+clockText(range.start)+L" 至 "+clockText(range.end)+L"\r\n"+difference;
  S title;
  if(watching)title=tr(L"右键单个 ZIP，点「显示更多选项」或按 Shift + F10，停留一秒，再点「结束复现」。");
  else if(events.hits||imported.hits)title=tr(L"已确认有命中的安全记录。请对照时间与目标，核实是否与这次故障有关。");
  else if(report.restricted)title=tr(L"已确认存在菜单限制。请查看下方策略信息。");
  else if(!imported.suspect.empty())title=tr(L"高度疑似存在拦截。请在火绒安全日志中核对完整目标路径。");
  else if(report.oldOnly)title=tr(L"高度疑似仍在加载其他路径的组件。请核对菜单设置。");
  else if(report.issues)title=i18n::current()==i18n::Language::Simplified?report.summary():
    tr(L"发现 ")+to_wstring(report.issues)+tr(L" 项需要检查。");
  else if(compared)title=tr(observer.result.summary().c_str());
  else title=tr(L"暂未确定原因。看不到菜单时，请点击「开始复现」或导入火绒安全日志。");
  if(!watching){
   if(compared)details+=observer.result.text()+L"\r\n";
   if(!events.hits&&!imported.hits&&imported.suspect.empty())details+=L"暂未确定    尚无匹配的安全软件阻止证据。\r\n";
   details+=events.text()+imported.text();
   if(report.restricted)details+=L"已确认    检测到系统菜单限制，详见下方。\r\n";
   if(report.oldOnly)details+=L"高度疑似    桌面进程仍加载其他路径的组件，未见当前版本。\r\n";
  }
  details+=L"\r\n"+report.details;
  SetDlgItemTextW(w,1701,title.c_str());SetDlgItemTextW(w,1702,details.c_str());
  SetDlgItemTextW(w,1704,tr(L"复制报告"));SetDlgItemTextW(w,1706,watching?tr(L"结束复现"):tr(L"开始复现"));
  for(int id:{1703,1705,1707})EnableWindow(GetDlgItem(w,id),!watching);
 }
 void refresh(HWND w,bool start=false){
  auto dir=folder();
  auto until=evidence::now();
  if(watching)observer.stop(w);
  report=inspectMenu(dir,executable,resource(210));permissionChecks(report,dir);
  auto state=Snapshot::capture(dir,report);
  imported={};difference.clear();events={};
  compared=watching&&!start;
  if(start){observer.start(w,report.standard);before=state;range.start=evidence::now();range.end=range.start;}
  else{
   if(compared)difference=before.compare(state);
   else range.start=until-600;
   range.end=until;
   evidence::Targets targets(dir);
   for(auto& log:evidence::logs)evidence::scan(events,targets,range,log);
  }
  watching=start;show(w);
 }
 void load(HWND w){
  auto text=evidence::openLog(w);if(text.empty())return;
  imported=evidence::analyze(text,evidence::Targets(folder()),range);
  show(w);
 }
};
INT_PTR CALLBACK dialog(HWND w,UINT msg,WPARAM wp,LPARAM){
 auto d=reinterpret_cast<Diagnosis*>(GetWindowLongPtrW(w,DWLP_USER));
 try{
  if(msg==WM_INITDIALOG){appearance::dialog(w);
   d=new Diagnosis;SetWindowLongPtrW(w,DWLP_USER,reinterpret_cast<LONG_PTR>(d));
   d->refresh(w);return TRUE;
  }
  if(msg==WM_TIMER&&wp==Observer::timer&&d&&d->watching){
   if(GetTickCount64()>=d->observer.deadline)d->refresh(w);
   else d->observer.sample();
   return TRUE;
  }
  if(msg==WM_NCDESTROY){SetWindowLongPtrW(w,DWLP_USER,0);delete d;return FALSE;}
  if(msg==WM_COMMAND&&d)switch(LOWORD(wp)){
   case IDCANCEL:case IDOK:EndDialog(w,0);return TRUE;
   case 1706:d->refresh(w,!d->watching);return TRUE;
   case 1707:d->load(w);return TRUE;
   case 1703:d->refresh(w);return TRUE;
   case 1704:{
    auto report=GetDlgItem(w,1702);auto before=GetClipboardSequenceNumber();
    SendMessageW(report,EM_SETSEL,0,-1);SendMessageW(report,WM_COPY,0,0);SendMessageW(report,EM_SETSEL,0,0);
    SetDlgItemTextW(w,1704,GetClipboardSequenceNumber()!=before?tr(L"已复制"):tr(L"重试复制"));return TRUE;
   }
   case 1705:shellIntegration(w);d->refresh(w);return TRUE;
  }
 }catch(...){MessageBoxW(w,failure().c_str(),tr(L"右键菜单诊断"),MB_ICONWARNING);return TRUE;}
 return FALSE;
}
}
