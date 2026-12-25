#pragma once
// 只管理当前用户的 FengZip 注册项。先检查归属，再迁移旧版单项菜单。
namespace integration {
const S classes=L"Software\\Classes\\";
const S guid=L"{2A103E05-FC47-4BF1-8407-A8FB47D08BC9}";
const S server=classes+L"CLSID\\"+guid;
const S handler=server+L"\\InprocServer32";
const S verb=classes+L"AllFilesystemObjects\\shell\\FengZip";
S get(const S& key,LPCWSTR name=nullptr){
 wchar_t value[32768]{};DWORD size=sizeof(value);
 auto rc=RegGetValueW(HKEY_CURRENT_USER,key.c_str(),name,RRF_RT_REG_SZ,nullptr,value,&size);
 if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return {};
 check(rc==ERROR_SUCCESS,L"无法读取当前用户的系统集成设置。");return value;
}
void put(const S& key,LPCWSTR name,const S& value){
 check(RegSetKeyValueW(HKEY_CURRENT_USER,key.c_str(),name,REG_SZ,value.c_str(),DWORD(2*(value.size()+1)))==ERROR_SUCCESS,L"无法保存当前用户的系统集成设置。");
}
void drop(const S& key){
 auto rc=RegDeleteKeyW(HKEY_CURRENT_USER,key.c_str());
 check(rc==ERROR_SUCCESS||rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND,L"菜单项移除失败，请稍后重试。");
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
 check(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&raw)),L"无法获取本地应用目录。");
 P base(raw);CoTaskMemFree(raw);return base/L"panZip/Shell/2.3.2";
}
P previousFolder(const P& dir){
 if(get(verb,L"ExplorerCommandHandler")!=guid)return {};
 auto dll=P(get(handler));
 for(auto name:{L"1.7.1",L"1.8.0",L"1.8.1",L"1.8.2",L"1.9.0",L"2.0.0",L"2.0.1",L"2.0.2",L"2.1.0",L"2.2.0",L"2.3.0",L"2.3.1"}){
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
 check((dll.empty()||P(dll)==shellLibrary(dir))&&(id.empty()||id==guid),L"右键菜单已由其他版本注册，请先用该版本移除。");
 return !dll.empty()||!id.empty();
}
bool removeFiles(const P& dir){
 // Explorer 可能仍持有 DLL。允许注销立即生效，下次启用可复用相同文件。
 error_code ec;fs::remove(dir/(legacyFolder(dir)?L"FengZip.exe":L"panZip.exe"),ec);
 fs::remove(shellLibrary(dir),ec);
 fs::remove(dir,ec);return !fs::exists(dir,ec)&&!ec;
}
bool remove(const P& dir){
 if(!registered(dir))return true;
 if(get(verb,L"ExplorerCommandHandler")==guid)drop(verb);
 if(!get(handler).empty()){drop(handler);drop(server);}
 return removeFiles(dir);
}
bool install(const P& dir,const P& source,string_view dll,const P& expectedPrev={}){
 auto prev=previousFolder(dir);
 check(expectedPrev.empty()||prev==expectedPrev,L"右键菜单配置已改变。");
 if(prev.empty()&&registered(dir))return true;
 auto app=dir/L"panZip.exe",lib=dir/L"panZipShell.dll";
 fs::create_directories(dir);
 bool newApp=false,newLib=false;
 try{
  if(fs::exists(lib)){
   check(fs::file_size(lib)==dll.size(),L"已有其他版本的菜单组件。");
   ifstream f(lib,ios::binary);string old(dll.size(),0);
   check(f.read(old.data(),old.size())&&old==dll,L"已有其他版本的菜单组件。");
  }else{
   Handle file(CreateFileW(lib.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
   check(file.h!=INVALID_HANDLE_VALUE,L"无法写入菜单组件。");newLib=true;
   DWORD written=0;check(WriteFile(file,dll.data(),DWORD(dll.size()),&written,nullptr)&&written==dll.size(),L"无法保存菜单组件。");
  }
  check(CopyFileW(source.c_str(),app.c_str(),TRUE),L"无法复制主程序，可能存在旧文件或空间不足。");newApp=true;
  // 升级时先准备好新版文件，最后切换 COM 路径。失败时旧版继续可用。
  if(!prev.empty()){
   check(expectedPrev.empty()||previousFolder(dir)==expectedPrev,L"右键菜单配置已改变。");
   auto icon=get(verb,L"Icon"),title=get(verb,L"MUIVerb");
   put(verb,L"Icon",app.wstring()+L",0");
   try{put(verb,L"MUIVerb",menu::items[menu::Root].title);put(handler,nullptr,lib.wstring());}
   catch(...){put(verb,L"Icon",icon);put(verb,L"MUIVerb",title);throw;}
   return removeFiles(prev);
  }
  put(handler,nullptr,lib.wstring());put(handler,L"ThreadingModel",L"Apartment");
  put(verb,L"ExplorerCommandHandler",guid);put(verb,L"MUIVerb",menu::items[menu::Root].title);
  put(verb,L"Icon",app.wstring()+L",0");put(verb,L"MultiSelectModel",L"Player");
 }catch(...){
  error_code ec;
  if(newApp){if(prev.empty())integration::remove(dir);fs::remove(app,ec);}
  if(newLib)fs::remove(lib,ec);
  fs::remove(dir,ec);throw;
 }
 return true;
}
}
inline void shellIntegration(HWND parent){
 using namespace integration;
 Handle lock(CreateMutexW(nullptr,FALSE,L"Local\\FengZip.Shell.2A103E05"));
 check(lock.h&&GetLastError()!=ERROR_ALREADY_EXISTS,L"另一个窗口正在更改右键菜单。");
 auto dir=folder(),prev=previousFolder(dir);bool active=prev.empty()&&registered(dir);
 auto old=legacy(executable);
 bool upgrade=!active&&(!prev.empty()||!old.empty());
 auto title=L"资源管理器右键菜单";
 auto prompt=active?L"移除当前用户的 panZip 右键菜单？":
  upgrade?L"将资源管理器右键菜单升级至 panZip 2.3.2？\n\n是：将程序和组件复制到本地应用目录，替换旧菜单\n否：只移除旧菜单\n取消：保持原样":
  L"为当前用户添加 panZip 子菜单？\n会将主程序和菜单组件复制到本地应用目录，不修改默认应用。\nWindows 11 请在「显示更多选项」中使用。";
 int answer=MessageBoxW(parent,prompt,title,(upgrade?MB_YESNOCANCEL:MB_YESNO)|MB_ICONQUESTION);
 if(answer!=IDYES&&!(upgrade&&answer==IDNO))return;
 bool enable=!active&&answer==IDYES,clean=true;
 if(enable)clean=install(dir,executable,resource(210));
 else if(!prev.empty())clean=integration::remove(prev);
 else if(active)clean=integration::remove(dir);
 removeLegacy(old);
 SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
 MessageBoxW(parent,enable?(clean?L"已添加 panZip 子菜单。Windows 11 请按 Shift + F10 或选择「显示更多选项」。":L"已升级右键菜单，部分旧组件仍被占用。请在重新登录后检查本地应用目录。"):
  clean?L"已移除右键菜单。":L"已注销菜单，部分文件仍被占用。请关闭相关窗口后检查本地应用目录。",title,MB_OK);
}
