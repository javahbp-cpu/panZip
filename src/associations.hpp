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
void show(HWND parent){
 // 菜单副本会随升级或移除而清理，不能用作长期关联目标。
 auto shell=integration::folder().parent_path();
 check(lower(executable.parent_path().parent_path().wstring())!=lower(shell.wstring()),
       L"请直接运行下载的 panZip.exe，再选择「工具 → 文件关联」。");
 if(MessageBoxW(parent,L"将 panZip 添加到 ZIP、RAR 和 7Z 的打开方式？\n\n请在 Windows 设置中选择默认应用。移动程序后需重新设置。",
                L"文件关联",MB_OKCANCEL|MB_ICONINFORMATION)!=IDOK)return;
 registerApp(executable);
 SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
 if(IsWindows10OrGreater()){
  if((INT_PTR)ShellExecuteW(parent,L"open",L"ms-settings:defaultapps?registeredAppUser=panZip",nullptr,nullptr,SW_SHOWNORMAL)>32)return;
 }else{
  IApplicationAssociationRegistrationUI* ui=nullptr;
  if(SUCCEEDED(CoCreateInstance(CLSID_ApplicationAssociationRegistrationUI,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&ui)))){
   auto hr=ui->LaunchAdvancedAssociationUI(L"panZip");ui->Release();
   if(SUCCEEDED(hr))return;
  }
 }
 MessageBoxW(parent,L"已添加 panZip。请右键压缩包，在「打开方式」中选择 panZip。",L"文件关联",MB_OK);
}
}
