#pragma once
namespace integration {
// 只从已注册的旧版迁移。未启用、已移除和其他程序占用的菜单都不处理。
bool syncEnabled(const P& dir,const P& source,string_view dll){
 auto prev=previousFolder(dir);
 if(prev.empty())return false;
 auto oldApp=prev/(legacyFolder(prev)?L"FengZip.exe":L"panZip.exe");
 auto base=dir.parent_path().parent_path().parent_path();
 // 不沿目录链接写入组件或清理旧目录。
 for(auto path:{dir,prev})for(;path!=base;path=path.parent_path()){
  DWORD attr=GetFileAttributesW(path.c_str());
  if(attr!=INVALID_FILE_ATTRIBUTES){
   check((attr&FILE_ATTRIBUTE_DIRECTORY)&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),L"菜单目录异常。");
  }else{
   auto err=GetLastError();
   check(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND,L"无法检查菜单目录。");
  }
 }
 for(auto file:{oldApp,shellLibrary(prev),shellLibrary(dir)}){
  DWORD attr=GetFileAttributesW(file.c_str());
  if(attr!=INVALID_FILE_ATTRIBUTES)check(!(attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),L"菜单文件异常。");
 }
 // 菜单副本可能已经自己更新过，不能仅从目录名判断版本。
 auto version=updates::parse(updates::version);
 if(updates::fileVersion(oldApp)>version)return false;
 check(updates::fileVersion(source)==version,L"主程序版本不匹配。");
 install(dir,source,dll,prev);
 return true;
}
bool syncShell(const P& source,bool afterUpdate=false) noexcept{
 try{
  if(get(verb,L"ExplorerCommandHandler")!=guid)return true;
  auto dir=folder();
  if(previousFolder(dir).empty())return true;
  Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\FengZip.Shell.2A103E05"));
  if(!lock.h||GetLastError()==ERROR_ALREADY_EXISTS)return false;
  // 自动更新后路径已改变，复制前锁定新文件并核对它仍是本次验签的版本。
  Handle image(CreateFileW(source.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
  if(image.h==INVALID_HANDLE_VALUE)return false;
  if(afterUpdate&&updates::pending(home,updates::fileDigest(image))!=executable)return false;
  if(syncEnabled(dir,source,resource(210)))SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
  return true;
 }catch(...){
  // 菜单升级失败不影响解压或主程序更新，下次打开时再试。
  return false;
 }
}
} // namespace integration
