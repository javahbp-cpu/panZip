#pragma once
namespace integration {
enum class ShellEvent { OpenApp, ExplorerCommand, AfterUpdate };
bool defaultMenuAllowed(){
 if(get(menu::settings,menuPreference)==L"0")return false;
 // 即使注册不完整，也不能覆盖已有菜单或其他程序的 COM 注册。
 auto registry=GetModuleHandleW(L"advapi32.dll");
 auto open=reinterpret_cast<decltype(&RegOpenKeyExW)>(GetProcAddress(registry,"RegOpenKeyExW"));
 auto close=reinterpret_cast<decltype(&RegCloseKey)>(GetProcAddress(registry,"RegCloseKey"));
 check(open&&close,L"无法检查右键菜单注册状态。");
 for(auto key:{&verb,&server}){
  HKEY existing=nullptr;
  auto rc=open(HKEY_CURRENT_USER,key->c_str(),0,KEY_QUERY_VALUE,&existing);
  if(rc==ERROR_SUCCESS){close(existing);return false;}
  check(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND,L"无法检查右键菜单注册状态。");
 }
 return true;
}
bool syncEnabled(const P& dir,const P& source,string_view dll,ShellEvent event){
 auto prev=previousFolder(dir);
 if(prev.empty()&&(event==ShellEvent::ExplorerCommand||!defaultMenuAllowed()))return false;
 auto base=dir.parent_path().parent_path().parent_path();
 // 不沿目录链接写入组件或清理旧目录。
 for(auto path:{dir,prev})for(;!path.empty()&&path!=base;path=path.parent_path()){
  DWORD attr=GetFileAttributesW(path.c_str());
  if(attr!=INVALID_FILE_ATTRIBUTES){
   check((attr&FILE_ATTRIBUTE_DIRECTORY)&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),L"菜单目录异常。");
  }else{
   auto err=GetLastError();
   check(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND,L"无法检查菜单目录。");
  }
 }
 auto checkFile=[](const P& file){
  DWORD attr=GetFileAttributesW(file.c_str());
  if(attr!=INVALID_FILE_ATTRIBUTES)check(!(attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),L"菜单文件异常。");
 };
 checkFile(shellLibrary(dir));
 checkFile(dir/L"panZip.exe");
 // 菜单副本可能已经自己更新过，不能仅从目录名判断版本。
 auto version=updates::parse(updates::version);
 if(!prev.empty()){
  auto oldApp=prev/(legacyFolder(prev)?L"FengZip.exe":L"panZip.exe");
  checkFile(oldApp);checkFile(shellLibrary(prev));
  if(updates::fileVersion(oldApp)>version)return false;
 }
 check(updates::fileVersion(source)==version,L"主程序版本不匹配。");
 auto old=legacy(source);
 install(dir,source,dll,prev);
 removeLegacy(old);
 return true;
}
bool syncShell(const P& source,ShellEvent event) noexcept{
 try{
  auto dir=folder();
  if(previousFolder(dir).empty()&&(event==ShellEvent::ExplorerCommand||!defaultMenuAllowed()))return true;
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
