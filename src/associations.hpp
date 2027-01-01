#pragma once
#include <versionhelpers.h>

namespace associations {
using integration::get;
using integration::put;
using integration::classes;
const S capabilities=L"Software\\panZip\\Capabilities";
const S registeredApps=L"Software\\RegisteredApplications";
constexpr LPCWSTR extensions[]={L".zip",L".rar",L".7z"};
S openCommand(const P& app){return quote(app.wstring())+L" /view \"%1\"";}

// 只登记“打开方式”候选项。扩展名默认值和 UserChoice 由 Windows 管理。
void registerApp(const P& app){
 const auto conflict=L"已有其他程序使用此名称，未更改文件关联。";
 auto registered=get(registeredApps,L"panZip");
 check(registered.empty()||registered==capabilities,conflict);
 auto old=get(capabilities,L"Executable");
 for(auto ext:extensions){
  S key=classes+L"panZip.Archive"+ext;
  auto cmd=get(key+L"\\shell\\open\\command");
  check(cmd.empty()||(!old.empty()&&cmd==openCommand(old))||cmd==openCommand(app),conflict);
 }
 S icon=quote(app.wstring())+L",0";
 put(capabilities,L"ApplicationName",L"panZip");
 put(capabilities,L"ApplicationDescription",L"打开 ZIP、RAR 和 7Z 压缩包");
 put(capabilities,L"ApplicationIcon",icon);
 for(auto ext:extensions){
  S id=S(L"panZip.Archive")+ext,key=classes+id;
  put(key,nullptr,S(L"panZip ")+ext+L" 压缩包");
  put(key+L"\\DefaultIcon",nullptr,icon);
  put(key+L"\\shell\\open\\command",nullptr,openCommand(app));
  put(capabilities+L"\\FileAssociations",ext,id);
  check(RegSetKeyValueW(HKEY_CURRENT_USER,(classes+ext+L"\\OpenWithProgids").c_str(),
                        id.c_str(),REG_NONE,nullptr,0)==ERROR_SUCCESS,L"无法添加到打开方式。");
 }
 put(capabilities,L"Executable",app.wstring());
 put(registeredApps,L"panZip",capabilities);
}
const S uninstallKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\panZip.Setup";
// 便携版和 Explorer 副本也能自动更新，只同步安装程序登记的那个目录。
bool installedAt(const P& app){
 P dir=get(uninstallKey,L"InstallLocation");
 return !dir.empty()&&get(uninstallKey,L"DisplayName")==L"panZip"&&
  lower((dir/L"panZip.exe").lexically_normal().native())==lower(app.lexically_normal().native())&&
  lower(get(uninstallKey,L"UninstallString"))==lower(quote((dir/L"Uninstall.exe").native()));
}
void updated(const P& app) noexcept{
 try{
  if(installedAt(app)&&updates::fileVersion(app)==updates::parse(updates::version))
   put(uninstallKey,L"DisplayVersion",decode(updates::version));
 }catch(...){} // 更新已经完成，注册表不可写不影响程序本身。
}
// 只提醒用户自行切换，保留 Windows 默认应用和仍在使用的便携版。
bool pointsElsewhere(const P& app) noexcept{
 try{
  if(!installedAt(app)||get(registeredApps,L"panZip")!=capabilities)return false;
  auto old=get(capabilities,L"Executable");
  if(old.empty()||lower(P(old).lexically_normal().native())==lower(app.lexically_normal().native()))return false;
  for(auto ext:extensions){
   S id=S(L"panZip.Archive")+ext;
   if(get(capabilities+L"\\FileAssociations",ext)==id&&
      get(classes+id+L"\\shell\\open\\command")==openCommand(old))return true;
  }
 }catch(...){}
 return false;
}
bool shellCopy(const P& app){
 return lower(app.parent_path().parent_path().wstring())==lower(integration::folder().parent_path().wstring());
}
// 读取系统当前实际使用的程序。登记为候选项不代表用户已经改了默认值。
inline S defaultApp(LPCWSTR ext){
 wchar_t value[32768];DWORD n=DWORD(size(value));
 if(AssocQueryStringW(ASSOCF_NOTRUNCATE,ASSOCSTR_EXECUTABLE,ext,L"open",value,&n)!=S_OK)return {};
 return value;
}
bool takeOffer(const P& app,bool emptyLaunch) noexcept{
 if(!emptyLaunch)return false;
 try{
  // 同一用户的安装版、便携版和后续升级共用一次提示。菜单副本不占用这次机会。
  const S key=S(menu::settings)+L"\\AssociationPrompt";
  if(integration::hasKey(key)||shellCopy(app)||!get(registeredApps,L"panZip").empty())return false;
  // 原子创建，避免同时启动两个窗口时重复询问。无法记录就跳过。
  HKEY marker=nullptr;DWORD disposition=0;
  if(RegCreateKeyExW(HKEY_CURRENT_USER,key.c_str(),0,nullptr,0,KEY_QUERY_VALUE,nullptr,&marker,&disposition)!=ERROR_SUCCESS)return false;
  RegCloseKey(marker);
  if(disposition!=REG_CREATED_NEW_KEY)return false;
  // 用户可能已经通过 Windows 的“打开方式”直接选过这个 EXE。
  for(auto ext:extensions)if(lower(defaultApp(ext))!=lower(app.native()))return true;
 }catch(...){}
 return false;
}
template<class Query> S report(const P& app,Query query){
 S connected,other,unknown;
 auto target=lower(app.lexically_normal().wstring());
 for(auto ext:extensions){
  auto program=query(ext);
  auto& group=program.empty()?unknown:lower(P(program).lexically_normal().wstring())==target?connected:other;
  if(!group.empty())group+=L"、";
  S label(ext+1);CharUpperBuffW(label.data(),DWORD(label.size()));group+=label;
 }
 S out;
 auto line=[&](LPCWSTR title,const S& list){
  if(list.empty())return;
  if(!out.empty())out+=L"    ";
  out+=title;out+=list;
 };
 line(L"用这份 panZip 打开  ",connected);line(L"其他程序或版本  ",other);line(L"未查到默认程序  ",unknown);
 return out;
}
inline bool waiting=false,leftWindow=false;
inline void watch(){waiting=true;leftWindow=false;}
inline bool returned(WPARAM state){
 if(!waiting)return false;
 if(LOWORD(state)==WA_INACTIVE){leftWindow=true;return false;}
 return leftWindow&&exchange(waiting,false);
}
void show(HWND parent,bool first=false){
 // 菜单副本会随升级或移除而清理，不能用作长期关联目标。
 check(!shellCopy(executable),
       L"请直接运行下载的 panZip.exe，再选择「工具 → 文件关联」。");
 if(first){
  if(chooseAction(parent,L"panZip",L"双击压缩包时用 panZip 打开？",
      L"可在 Windows 设置中选择 ZIP、RAR 或 7Z。以后也可以从「工具 → 文件关联」设置。",
      {{IDYES,L"去设置"},{IDNO,L"暂不设置"}},IDNO)!=IDYES)return;
 }else{
  auto message=report(executable,defaultApp)+L"\n\n可在 Windows 设置中逐项选择。移动程序后需重新设置。";
  if(chooseAction(parent,L"文件关联",L"双击压缩包时用什么打开？",message.c_str(),
      {{IDYES,L"去设置"},{IDCANCEL,L"关闭"}})!=IDYES)return;
 }
 registerApp(executable);
 SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
 watch();
 if(IsWindows10OrGreater()){
  if((INT_PTR)ShellExecuteW(parent,L"open",L"ms-settings:defaultapps?registeredAppUser=panZip",nullptr,nullptr,SW_SHOWNORMAL)>32)return;
 }else{
  IApplicationAssociationRegistrationUI* ui=nullptr;
  if(SUCCEEDED(CoCreateInstance(CLSID_ApplicationAssociationRegistrationUI,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&ui)))){
   auto hr=ui->LaunchAdvancedAssociationUI(L"panZip");ui->Release();
   if(SUCCEEDED(hr))return;
  }
 }
 waiting=false;
 MessageBoxW(parent,L"已添加 panZip。请右键压缩包，在「打开方式」中选择 panZip。",L"文件关联",MB_OK);
}
}
