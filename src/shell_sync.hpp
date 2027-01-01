#pragma once
namespace integration {
enum class ShellEvent { OpenApp, ExplorerCommand, AfterUpdate };
bool defaultMenuAllowed(){
 if(get(menu::settings,menuPreference)==L"0")return false;
 return !hasKey(verb)&&!hasKey(server);
}
bool needsSync(const P& dir,ShellEvent event){
 if(get(menu::settings,menuPreference)==L"0")return false;
 if(!previousFolder(dir).empty())return true;
 if(event==ShellEvent::ExplorerCommand)return false;
 if(defaultMenuAllowed())return true;
 // 只自动修复能明确归属到本版的菜单，保留外部注册和主动隐藏的设置。
 if(get(verb,L"ExplorerCommandHandler")!=guid||P(get(handler))!=shellLibrary(dir))return false;
 if(hasValue(verb,L"LegacyDisable")||hasValue(verb,L"Extended")||(hasValue(verb,hideNormal)&&!compatible()))return false;
 return menuState(dir)==MenuState::Repair;
}
bool syncEnabled(const P& dir,const P& source,string_view dll,ShellEvent event){
 if(!needsSync(dir,event))return false;
 auto prev=previousFolder(dir);
 checkPaths(dir,prev);
 // 菜单副本可能已经自己更新过，不能仅从目录名判断版本。
 auto version=updates::parse(updates::version);
 if(!prev.empty()){
  auto oldApp=prev/(legacyFolder(prev)?L"FengZip.exe":L"panZip.exe");
  if(fs::exists(oldApp)&&updates::fileVersion(oldApp)>version)return false;
 }
 check(updates::fileVersion(source)==version,tr(L"主程序版本不匹配。"));
 auto old=legacy(source);
 install(dir,source,dll,prev);
 removeLegacy(old);
 return true;
}
bool syncShell(const P& source,ShellEvent event) noexcept{
 try{
  auto dir=folder();
  if(!needsSync(dir,event))return true;
  Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\FengZip.Shell.2A103E05"));
  if(!lock.h||GetLastError()==ERROR_ALREADY_EXISTS)return false;
  // 自动更新后路径已改变，复制前锁定新文件并核对它仍是本次验签的版本。
  Handle image(CreateFileW(source.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  if(image.h==INVALID_HANDLE_VALUE)return false;
  if(event==ShellEvent::AfterUpdate&&updates::pending(home,updates::fileDigest(image))!=executable)return false;
  if(syncEnabled(dir,source,resource(210),event))SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
  return true;
 }catch(...){
  // 菜单升级失败不影响解压或主程序更新，下次打开时再试。
  return false;
 }
}
} // namespace integration
