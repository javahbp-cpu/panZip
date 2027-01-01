#pragma once
#include "choice.hpp"
// 只管理当前用户的 FengZip 注册项。先检查归属，再迁移旧版单项菜单。
namespace integration {
const S classes=L"Software\\Classes\\";
const S guid=menu::classId;
const S server=classes+L"CLSID\\"+guid;
const S handler=server+L"\\InprocServer32";
const S verb=classes+L"AllFilesystemObjects\\shell\\FengZip";
S get(const S& key,LPCWSTR name=nullptr){
 wchar_t value[32768]{};DWORD size=sizeof(value);
 auto rc=RegGetValueW(HKEY_CURRENT_USER,key.c_str(),name,RRF_RT_REG_SZ,nullptr,value,&size);
 if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return {};
 check(rc==ERROR_SUCCESS,tr(L"无法读取当前用户的系统集成设置。"));return value;
}
inline DWORD registrationError=0;
void put(const S& key,LPCWSTR name,const S& value){
 auto rc=RegSetKeyValueW(HKEY_CURRENT_USER,key.c_str(),name,REG_SZ,value.c_str(),DWORD(2*(value.size()+1)));
 if(rc!=ERROR_SUCCESS){registrationError=rc;throw S(tr(L"无法保存当前用户的系统集成设置。Windows 错误 "))+to_wstring(rc);}
}
void drop(const S& key){
 auto rc=RegDeleteKeyW(HKEY_CURRENT_USER,key.c_str());
 check(rc==ERROR_SUCCESS||rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND,tr(L"菜单项移除失败，请稍后重试。"));
}
vector<S> legacy(const P& app){
 vector<S> keys;
 auto match=[&](const S& key,const S& args){
  if(get(key+L"\\command")==quote(app.wstring())+args)keys.push_back(key);
 };
 for(S ext:{L".zip",L".7z",L".rar",L".gz",L".tar",L".xz",L".bz2",L".tgz",L".zipx",L".001"}){
  auto base=classes+L"SystemFileAssociations\\"+ext+L"\\shell\\FengZip.";
  match(base+L"View",L" \"%1\"");match(base+L"Unpack",L" /unpack \"%1\"");
 }
 for(S kind:{L"Directory",L"*"})match(classes+kind+L"\\shell\\FengZip.Pack",L" /pack \"%1\"");
 return keys;
}
void removeLegacy(const vector<S>& keys){
 for(auto& k:keys){drop(k+L"\\command");drop(k);}
}
P folder(){
 PWSTR raw=nullptr;
 check(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&raw)),tr(L"无法获取本地应用目录。"));
 P base(raw);CoTaskMemFree(raw);return base/L"panZip"/L"Shell"/L"3.12.0";
}
constexpr const wchar_t* earlierVersions[]={L"1.7.1",L"1.8.0",L"1.8.1",L"1.8.2",L"1.9.0",L"2.0.0",L"2.0.1",L"2.0.2",L"2.1.0",L"2.2.0",L"2.3.0",L"2.3.1",L"2.3.2",L"2.3.3",L"2.4.0",L"2.4.1",L"2.4.2",L"2.4.3",L"2.5.0",L"2.5.1",L"2.5.2",L"2.5.3",L"2.5.4",L"2.5.5",L"2.6.0",L"2.6.1",L"2.7.0",L"2.8.0",L"3.0.0",L"3.0.1",L"3.1.0",L"3.1.1",L"3.2.0",L"3.2.1",L"3.3.0",L"3.3.1",L"3.3.2",L"3.3.3",L"3.4.0",L"3.4.1",L"3.4.2",L"3.4.3",L"3.4.4",L"3.4.5",L"3.4.6",L"3.5.0",L"3.5.1",L"3.5.2",L"3.5.3",L"3.5.4",L"3.5.5",L"3.5.6",L"3.5.7",L"3.6.0",L"3.7.0",L"3.8.0",L"3.9.0",L"3.10.0",L"3.11.0"};
P previousFolder(const P& dir){
 if(get(verb,L"ExplorerCommandHandler")!=guid)return {};
 auto dll=P(get(handler));
 for(auto name:earlierVersions){
  auto last=dir.parent_path()/name;
  if(last!=dir&&dll==last/L"panZipShell.dll")return last;
 }
 for(auto name:{L"1.3.0",L"1.4.0",L"1.5.0",L"1.6.0",L"1.7.0"}){
  auto prev=dir.parent_path().parent_path().parent_path()/L"FengZip/Shell"/name;
  if(prev!=dir&&dll==prev/L"FengZipShell.dll")return prev;
 }
 return {};
}
// 已安装的旧菜单仍使用原目录和文件名。
bool legacyFolder(const P& dir){return dir.parent_path().parent_path().filename()==L"FengZip";}
P shellLibrary(const P& dir){return dir/(legacyFolder(dir)?L"FengZipShell.dll":L"panZipShell.dll");}
bool registered(const P& dir){
 auto dll=get(handler),id=get(verb,L"ExplorerCommandHandler");
 check((dll.empty()||P(dll)==shellLibrary(dir))&&(id.empty()||id==guid),tr(L"右键菜单已由其他版本注册，请先用该版本移除。"));
 return !dll.empty()||!id.empty();
}
bool hasKey(const S& path){
 HKEY key=nullptr;
 auto rc=RegOpenKeyExW(HKEY_CURRENT_USER,path.c_str(),0,KEY_QUERY_VALUE,&key);
 if(rc==ERROR_SUCCESS){RegCloseKey(key);return true;}
 check(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND,tr(L"无法检查右键菜单注册状态。"));
 return false;
}
bool hasValue(const S& path,LPCWSTR name){
 DWORD n=0;
 auto rc=RegGetValueW(HKEY_CURRENT_USER,path.c_str(),name,RRF_RT_ANY,nullptr,nullptr,&n);
 if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return false;
 check(rc==ERROR_SUCCESS,tr(L"无法检查右键菜单注册状态。"));return true;
}
// 只在 panZip 自己的 ProgID 上启用拖放，保留系统的 .zip 和 UserChoice。
bool zipAssociated(){
 IApplicationAssociationRegistration* reg=nullptr;
 if(FAILED(CoCreateInstance(CLSID_ApplicationAssociationRegistration,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&reg))))return false;
 PWSTR id=nullptr;
 auto hr=reg->QueryCurrentDefault(L".zip",AT_FILEEXTENSION,AL_EFFECTIVE,&id);
 reg->Release();
 bool match=SUCCEEDED(hr)&&id&&!_wcsicmp(id,menu::zipClass);
 CoTaskMemFree(id);return match;
}
void clearZipDrop(){
 if(!menu::zipDropEnabled())return;
 check(RegDeleteKeyValueW(HKEY_CURRENT_USER,menu::zipDropKey,nullptr)==ERROR_SUCCESS,tr(L"无法关闭 ZIP 拖放。"));
 HKEY key=nullptr;
 if(RegOpenKeyExW(HKEY_CURRENT_USER,menu::zipDropKey,0,KEY_QUERY_VALUE,&key)==ERROR_SUCCESS){
  DWORD values=0;auto rc=RegQueryInfoKeyW(key,nullptr,nullptr,nullptr,nullptr,nullptr,nullptr,&values,nullptr,nullptr,nullptr,nullptr);
  RegCloseKey(key);
  if(rc==ERROR_SUCCESS&&!values)RegDeleteKeyW(HKEY_CURRENT_USER,menu::zipDropKey);
 }
}
void enableZipDrop(const P& dir){
 check(get(verb,L"ExplorerCommandHandler")==guid&&P(get(handler))==shellLibrary(dir),tr(L"请先修复右键菜单。"));
 auto app=get(L"Software\\panZip\\Capabilities",L"Executable");
 check(!app.empty()&&get(classes+menu::zipClass+L"\\shell\\open\\command")==quote(app)+L" /view \"%1\"",
       tr(L"请先在「工具 → 文件关联」中选择用 panZip 打开 ZIP。"));
 if(menu::zipDropEnabled())return;
 DWORD n=0;
 auto rc=RegGetValueW(HKEY_LOCAL_MACHINE,menu::zipDropKey,nullptr,RRF_RT_ANY,nullptr,nullptr,&n);
 check((rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)&&!hasValue(menu::zipDropKey,nullptr),
       tr(L"已有其他程序接管此处的 ZIP 拖放，已保留原设置。"));
 put(menu::zipDropKey,nullptr,guid);
}
// 少数资源管理器不加载扩展。用户可主动切换为静态单选菜单，保留原有多选菜单配置。
const S singleOwner=L"panZip.Single."+guid;
const S singleKeys[]={classes+L"*\\shell\\panZip.Single",classes+L"Directory\\shell\\panZip.Single"};
constexpr auto hideNormal=L"ProgrammaticAccessOnly";
bool compatible(){return get(verb,hideNormal)==singleOwner;}
bool ours(const S& key){
 if(!hasKey(key))return false;
 check(get(key,L"Owner")==singleOwner,tr(L"已有其他程序的同名菜单，已保留原设置。"));
 return true;
}
void clearSingle(){
 for(auto& key:singleKeys)if(ours(key))
  check(RegDeleteTreeW(HKEY_CURRENT_USER,key.c_str())==ERROR_SUCCESS,tr(L"移除兼容菜单失败。"));
}
constexpr menu::Action singleActions[]={menu::Open,menu::Here,menu::Folder,menu::Smart,menu::Pack,menu::Zip,menu::Seven,menu::TarGz,menu::Secure};
S singleCommand(const P& app,menu::Action action){
 return quote(app.wstring())+L" "+menu::items[action].arg+L" \"%1\"";
}
void writeSingle(const P& app){
 for(auto& key:singleKeys)ours(key);
 auto exe=quote(app.wstring());
 for(auto& key:singleKeys){
  put(key,L"Owner",singleOwner);put(key,L"MUIVerb",L"panZip");put(key,L"Icon",exe+L",0");
  put(key,L"MultiSelectModel",L"Single");put(key,L"SubCommands",L"");
  int index=0;
  for(auto action:singleActions){
   if(key==singleKeys[1]&&action<menu::Pack)continue;
   S sub=key+L"\\shell\\0"+to_wstring(++index);
   put(sub,L"MUIVerb",menu::title(action));put(sub,L"MultiSelectModel",L"Single");
   put(sub+L"\\command",nullptr,singleCommand(app,action));
  }
 }
}
void switchSingle(const P& dir,bool on){
 check(registered(dir)&&get(verb,L"ExplorerCommandHandler")==guid&&P(get(handler))==shellLibrary(dir),tr(L"请先修复右键菜单。"));
 if(on){
  check(!hasValue(verb,hideNormal),tr(L"标准菜单已隐藏，请检查系统设置。"));
  for(auto& key:singleKeys)check(!ours(key),tr(L"兼容菜单已存在。"));
  try{writeSingle(dir/L"panZip.exe");put(verb,hideNormal,singleOwner);}
  catch(...){clearSingle();throw;}
 }else if(compatible()){
  clearSingle();
  check(RegDeleteKeyValueW(HKEY_CURRENT_USER,verb.c_str(),hideNormal)==ERROR_SUCCESS,tr(L"恢复标准菜单失败。"));
 }
}
bool present(const P& file){
 WIN32_FILE_ATTRIBUTE_DATA info{};
 return GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&info)&&
        !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
        (info.nFileSizeLow||info.nFileSizeHigh);
}
bool singleValid(const S& key,const P& app,bool allowPreviousLanguage=false){
 if(!ours(key)||get(key,L"Icon")!=quote(app.wstring())+L",0"||get(key,L"MUIVerb")!=L"panZip"||
    get(key,L"MultiSelectModel")!=L"Single"||!hasValue(key,L"SubCommands")||!get(key,L"SubCommands").empty())return false;
 int index=0;
 for(auto action:singleActions){
  if(key==singleKeys[1]&&action<menu::Pack)continue;
  auto sub=key+L"\\shell\\0"+to_wstring(++index);
  auto label=get(sub,L"MUIVerb");
  if(label!=menu::title(action)&&(!allowPreviousLanguage||
     none_of(begin(menu::labels),end(menu::labels),[&](const auto& text){return label==text.verbs[action];})))return false;
  if(get(sub,L"MultiSelectModel")!=L"Single"||
     get(sub+L"\\command")!=singleCommand(app,action))return false;
 }
 return true;
}
// 兼容菜单由 Explorer 直接读注册表。仅更新仍属于本版的内置标题，不碰用户命令。
bool refreshSingleLabels(){
 if(!compatible())return false;
 Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\FengZip.Shell.2A103E05"));
 if(!lock.h||GetLastError()==ERROR_ALREADY_EXISTS)return false;
 auto dir=folder();
 if(!compatible()||get(verb,L"ExplorerCommandHandler")!=guid||P(get(handler))!=shellLibrary(dir))return false;
 for(auto& key:singleKeys)if(!singleValid(key,dir/L"panZip.exe",true))return false;
 bool changed=false;
 for(auto& key:singleKeys){
  int index=0;
  for(auto action:singleActions){
   if(key==singleKeys[1]&&action<menu::Pack)continue;
   auto sub=key+L"\\shell\\0"+to_wstring(++index);
   if(get(sub,L"MUIVerb")!=menu::title(action)){
    put(sub,L"MUIVerb",menu::title(action));changed=true;
   }
  }
 }
 return changed;
}
// 切换菜单时进程可能中断。只处理当前版本完整登记的兼容菜单，不动第三方同名项。
bool duplicateSingle(const P& app,bool remove=false){
 bool found=false;
 for(auto& key:singleKeys){
  if(get(key,L"Owner")!=singleOwner||!singleValid(key,app,true))continue;
  found=true;
  if(remove)check(RegDeleteTreeW(HKEY_CURRENT_USER,key.c_str())==ERROR_SUCCESS,tr(L"无法清理重复的兼容菜单。"));
 }
 return found;
}
enum class MenuState { Off, On, Single, Repair, Upgrade };
MenuState menuState(const P& dir){
 if(!previousFolder(dir).empty())return MenuState::Upgrade;
 if(!registered(dir)){
  check(!hasKey(verb)&&!hasKey(server),tr(L"存在无法识别的右键菜单注册项，已保留原设置。"));
  return MenuState::Off;
 }
 if(get(verb,L"ExplorerCommandHandler").empty()&&hasKey(verb)){
  auto title=get(verb,L"MUIVerb");
  check(title.empty()||title==menu::title(menu::Root),tr(L"同名右键菜单已被占用，已保留原设置。"));
 }
 auto app=dir/L"panZip.exe";
 bool single=compatible();
 if(hasValue(verb,L"LegacyDisable")||hasValue(verb,L"Extended")||(!single&&hasValue(verb,hideNormal)))throw S(tr(L"右键菜单已被系统或其他工具隐藏。"));
 if(get(verb,L"ExplorerCommandHandler")!=guid||P(get(handler))!=shellLibrary(dir)||
    get(handler,L"ThreadingModel")!=L"Apartment"||get(verb,L"MultiSelectModel")!=L"Player"||
    get(verb,L"MUIVerb")!=menu::title(menu::Root)||get(verb,L"Icon")!=app.wstring()+L",0"||
    !present(app)||!present(shellLibrary(dir)))return MenuState::Repair;
 if(single)for(auto& key:singleKeys)
  if(!singleValid(key,app))return MenuState::Repair;
 if(!single&&duplicateSingle(app))return MenuState::Repair;
 return single?MenuState::Single:MenuState::On;
}
bool sameProgram(const P& app,const P& source){
 if(fs::file_size(source)!=fs::file_size(app))return false;
 ifstream a(app,ios::binary),b(source,ios::binary);
 char x[16384],y[16384];
 do{
  a.read(x,sizeof(x));b.read(y,sizeof(y));
  if(a.gcount()!=b.gcount()||memcmp(x,y,size_t(a.gcount())))return false;
 }while(a&&b);
 return a.eof()&&b.eof()&&!a.bad()&&!b.bad();
}
void checkPaths(const P& dir,const P& prev){
 auto base=dir.parent_path().parent_path().parent_path();
 // 不沿目录链接写入组件或清理旧目录。
 for(auto path:{dir,prev})for(;!path.empty()&&path!=base;path=path.parent_path()){
  DWORD attr=GetFileAttributesW(path.c_str());
  if(attr!=INVALID_FILE_ATTRIBUTES){
   check((attr&FILE_ATTRIBUTE_DIRECTORY)&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),tr(L"菜单目录异常。"));
  }else{
   auto err=GetLastError();
   check(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND,tr(L"无法检查菜单目录。"));
  }
 }
 auto checkFile=[](const P& file){
  DWORD attr=GetFileAttributesW(file.c_str());
  if(attr!=INVALID_FILE_ATTRIBUTES)check(!(attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),tr(L"菜单文件异常。"));
 };
 checkFile(shellLibrary(dir));
 checkFile(dir/L"panZip.exe");
 if(!prev.empty()){
  checkFile(prev/(legacyFolder(prev)?L"FengZip.exe":L"panZip.exe"));checkFile(shellLibrary(prev));
 }
}
// Explorer 缓存的旧 DLL 仍按自身目录找图标和程序。先准备新入口，替换失败时保留原文件。
void linkCachedApp(const P& app,const P& target) noexcept{
 try{
  Stage stage(app.parent_path());
  auto temp=stage.path/L"panZip.exe";
  if(CreateHardLinkW(temp.c_str(),app.c_str(),nullptr))
   MoveFileExW(temp.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING);
 }catch(...){/* 不能因旧入口被占用而回滚已经切换的注册项。 */}
}
bool removeFiles(const P& dir,const P& replacement={}){
 auto app=dir/(legacyFolder(dir)?L"FengZip.exe":L"panZip.exe");
 error_code ec;
 fs::remove(shellLibrary(dir),ec);
 if(ec&&!replacement.empty()){
  linkCachedApp(replacement,app);
  return false;
 }
 fs::remove(app,ec);
 fs::remove(dir,ec);return !fs::exists(dir,ec)&&!ec;
}
// 连续升级时，资源管理器可能还在用更早的组件。只补缺失入口或更新指向上一版的硬链接。
void refreshCachedApps(const P& prev,const P& app) noexcept{
 try{
  auto root=app.parent_path().parent_path();
  auto old=prev/L"panZip.exe";
  for(auto version:earlierVersions){
   auto dir=root/version;
   if(dir==prev||dir==app.parent_path())continue;
   auto attr=GetFileAttributesW(dir.c_str());
   if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_REPARSE_POINT)||!(attr&FILE_ATTRIBUTE_DIRECTORY))continue;
   auto lib=shellLibrary(dir),target=dir/L"panZip.exe";
   attr=GetFileAttributesW(lib.c_str());
   if(attr==INVALID_FILE_ATTRIBUTES||(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))continue;
   attr=GetFileAttributesW(target.c_str());
   if(attr==INVALID_FILE_ATTRIBUTES){
    if(GetLastError()==ERROR_FILE_NOT_FOUND)CreateHardLinkW(target.c_str(),app.c_str(),nullptr);
   }else if(!(attr&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))){
    error_code ec;
    if(fs::equivalent(target,old,ec)&&!ec)linkCachedApp(app,target);
   }
  }
 }catch(...){/* 已注册的新版不依赖旧目录。 */}
}
bool remove(const P& dir){
 if(!registered(dir))return true;
 checkPaths(dir,{});
 clearZipDrop();
 if(compatible())clearSingle();
 else duplicateSingle(dir/L"panZip.exe",true);
 if(get(verb,L"ExplorerCommandHandler")==guid)drop(verb);
 if(!get(handler).empty()){drop(handler);drop(server);}
 else if(!hasKey(handler)&&hasKey(server))drop(server);
 return removeFiles(dir);
}
bool install(const P& dir,const P& source,string_view dll,const P& expectedPrev={}){
 auto prev=previousFolder(dir);
 check(expectedPrev.empty()||prev==expectedPrev,tr(L"右键菜单配置已改变。"));
 bool fresh=prev.empty()&&!registered(dir);
 if(prev.empty())menuState(dir);
 checkPaths(dir,prev);
 bool single=compatible();
 auto app=dir/L"panZip.exe",lib=dir/L"panZipShell.dll";
 fs::create_directories(dir);
 registrationError=0;
 bool newApp=false,newLib=false;
 try{
  if(fs::exists(lib)){
   check(fs::file_size(lib)==dll.size(),tr(L"已有其他版本的菜单组件。"));
   ifstream f(lib,ios::binary);string old(dll.size(),0);
   check(f.read(old.data(),old.size())&&old==dll,tr(L"已有其他版本的菜单组件。"));
  }else{
   Handle file(CreateFileW(lib.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
   if(file.h==INVALID_HANDLE_VALUE)registrationError=GetLastError();
   check(file.h!=INVALID_HANDLE_VALUE,tr(L"无法写入菜单组件。"));newLib=true;
   DWORD written=0;check(WriteFile(file,dll.data(),DWORD(dll.size()),&written,nullptr)&&written==dll.size(),tr(L"无法保存菜单组件。"));
  }
  if(fs::exists(app)){
   check(sameProgram(app,source),tr(L"已有不同的菜单程序，请先移除旧版。"));
  }else{
   if(!CopyFileW(source.c_str(),app.c_str(),TRUE)){
    registrationError=GetLastError();throw S(tr(L"无法复制主程序，请检查可用空间。"));
   }
   newApp=true;
  }
  // 各项齐备后再切换 COM 路径，修复时只补本程序拥有的注册项和文件。
  check(previousFolder(dir)==prev,tr(L"右键菜单配置已改变。"));
  auto icon=get(verb,L"Icon"),title=get(verb,L"MUIVerb");
  try{
   put(handler,L"ThreadingModel",L"Apartment");
   put(verb,L"ExplorerCommandHandler",guid);put(verb,L"MUIVerb",menu::title(menu::Root));
   put(verb,L"Icon",app.wstring()+L",0");put(verb,L"MultiSelectModel",L"Player");
   if(single)writeSingle(app);
   else{
    duplicateSingle(app,true);
    if(!prev.empty())duplicateSingle(prev/L"panZip.exe",true);
   }
   put(handler,nullptr,lib.wstring());
  }catch(...){
   if(!prev.empty()){
    put(verb,L"Icon",icon);put(verb,L"MUIVerb",title);
    if(single)writeSingle(prev/L"panZip.exe");
   }else if(fresh){
    drop(verb);drop(handler);drop(server);
   }
   throw;
  }
  if(!prev.empty()){
   refreshCachedApps(prev,app);
   return removeFiles(prev,app);
  }
 }catch(...){
  error_code ec;
  if(newApp)fs::remove(app,ec);
  if(newLib)fs::remove(lib,ec);
  fs::remove(dir,ec);throw;
 }
 return true;
}
// 只有用户主动移除才记为关闭。升级清理旧版、安装失败回滚都不能改变偏好。
constexpr wchar_t menuPreference[]=L"ExplorerMenu";
bool applyMenuChoice(bool enable,const P& dir,const P& source,string_view dll){
 auto old=legacy(source);
 bool clean=true;
 if(enable){
  clean=install(dir,source,dll);
  put(menu::settings,menuPreference,L"1");
 }else{
  put(menu::settings,menuPreference,L"0");
  auto prev=previousFolder(dir);
  clean=integration::remove(prev.empty()?dir:prev);
 }
 removeLegacy(old);
 return clean;
}
}
inline void shellIntegration(HWND parent){
 using namespace integration;
 Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\FengZip.Shell.2A103E05"));
 check(lock.h&&GetLastError()!=ERROR_ALREADY_EXISTS,tr(L"另一个窗口正在更改右键菜单。"));
 auto dir=folder();
 auto state=menuState(dir);
 bool single=state==MenuState::Single,active=single||state==MenuState::On;
 bool upgrade=state==MenuState::Upgrade||!legacy(executable).empty();
 auto title=tr(L"资源管理器右键菜单");
 auto question=single?tr(L"已启用兼容菜单"):active?tr(L"已启用标准菜单"):state==MenuState::Repair?tr(L"右键菜单需要修复"):
               upgrade?tr(L"升级旧版右键菜单？"):tr(L"添加 panZip 右键菜单？");
 auto details=single?tr(L"兼容菜单只支持单选。切回标准菜单可恢复多选和自定义命令。"):
  active?tr(L"Windows 11 请按 Shift + F10。仍看不到 panZip 时，可切换为仅支持单选的兼容菜单。"):
  tr(L"仅对当前用户生效，不修改默认打开方式。");
 constexpr int toggle=101,zipDrop=102;
 bool enabled=menu::zipDropEnabled();
 vector<TASKDIALOG_BUTTON> buttons;
 if(active)buttons.push_back({toggle,single?tr(L"切回标准菜单"):tr(L"切换兼容菜单")});
 else buttons.push_back({IDYES,state==MenuState::Repair?tr(L"修复"):upgrade?tr(L"升级"):tr(L"添加")});
 if(active)buttons.push_back({zipDrop,enabled?tr(L"关闭 ZIP 拖放"):tr(L"启用 ZIP 拖放")});
 if(state!=MenuState::Off||upgrade)buttons.push_back({IDNO,tr(L"移除菜单")});
 buttons.push_back({IDCANCEL,tr(L"取消")});
 int answer=chooseAction(parent,title,question,details,buttons,IDCANCEL,
   active?tr(L"用 panZip 打开 ZIP 时，可把文件拖到 ZIP 图标上，确认后添加。"):nullptr);
 if(answer==toggle&&active)switchSingle(dir,!single);
 else if(answer==zipDrop&&active){
  if(enabled)clearZipDrop();
  else{
   check(zipAssociated(),tr(L"请先在「工具 → 文件关联」中把 ZIP 的默认打开方式设为 panZip，再启用拖放。"));
   enableZipDrop(dir);
  }
 }
 else if(answer==IDYES||answer==IDNO){
  bool enable=answer==IDYES;
  bool clean=applyMenuChoice(enable,dir,executable,enable?resource(210):string_view{});
  if(!clean)MessageBoxW(parent,tr(L"设置已生效。部分旧文件仍在使用，请在重新登录后检查。"),title,MB_OK);
 }else return;
 SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
}
