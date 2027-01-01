#pragma once
#include "shell_install.hpp"
#include "shell_zip_request.hpp"

#include "test_registry.hpp"
#include "menu_trace.hpp"
IShellItemArray* selectionOf(vector<P> files){
 vector<PIDLIST_ABSOLUTE> ids;
 for(auto& file:files){
  PIDLIST_ABSOLUTE id=nullptr;check(SUCCEEDED(SHParseDisplayName(file.c_str(),nullptr,&id,0,nullptr)),L"item");ids.push_back(id);
 }
 IShellItemArray* result=nullptr;
 vector<PCIDLIST_ABSOLUTE> refs(ids.begin(),ids.end());
 auto hr=SHCreateShellItemArrayFromIDLists(UINT(ids.size()),refs.data(),&result);
 for(auto id:ids)CoTaskMemFree(id);
 check(SUCCEEDED(hr),L"selection");return result;
}
void testZipDrop(IExplorerCommand* cmd,IShellItemArray* selection,const P& zip,const P& a,const P& b){
 IDataObject* data=nullptr;IPersistFile* persist=nullptr;IDropTarget* drop=nullptr;
 check(SUCCEEDED(selection->BindToHandler(nullptr,BHID_DataObject,IID_PPV_ARGS(&data)))&&
       SUCCEEDED(cmd->QueryInterface(IID_PPV_ARGS(&persist)))&&SUCCEEDED(persist->QueryInterface(IID_PPV_ARGS(&drop))),L"ZIP drop interfaces");
 TestRegistry test;
 check(menu::parse(L"/dropzip")==menu::DropZip&&FAILED(persist->Load(zip.c_str(),STGM_READ)),L"disabled by default");
 integration::put(menu::zipDropKey,nullptr,integration::guid);
 check(FAILED(persist->Load(a.c_str(),STGM_READ))&&SUCCEEDED(persist->Load(zip.c_str(),STGM_READ)),L"ZIP target only");
 DWORD effect=DROPEFFECT_MOVE;
 check(drop->DragEnter(data,0,{},&effect)==S_OK&&!effect,L"never move originals");
 effect=DROPEFFECT_COPY|DROPEFFECT_MOVE;
 check(drop->DragOver(0,{},&effect)==S_OK&&effect==DROPEFFECT_COPY,L"copy hover");
 drop->DragLeave();
 check(drop->Drop(data,0,{},&effect)==S_OK&&!effect,L"cancelled drag");
 effect=DROPEFFECT_COPY;
 drop->DragEnter(data,0,{},&effect);integration::clearZipDrop();
 check(drop->Drop(data,0,{},&effect)==S_OK&&!effect,L"disabled during drag");
 integration::put(menu::zipDropKey,nullptr,integration::guid);
 effect=DROPEFFECT_COPY;
 check(drop->DragEnter(data,0,{},&effect)==S_OK&&drop->Drop(data,0,{},&effect)==S_OK&&effect==DROPEFFECT_COPY,L"launch ZIP drop");
 data->Release();drop->Release();persist->Release();
 auto work=a.parent_path();
 for(int i=0;i<100&&!fs::exists(work/L"drop.received");++i)Sleep(30);
 check(read(work/L"drop.received")==utf8(zip.native()+L"\n"+a.native()+L"\n"+b.native()),L"ZIP drop paths");
 auto target=work/L"目标.ZIP";
 fs::copy_file(zip,target);
 auto added=work/L"新文档.txt";write(added,"abc");
 ZipDropRequest stale({target,added});
 auto backup=ZipDropRequest({target,added}).add();
 check(read(backup)==read(zip)&&inspect(target).bytes==5&&read(added)=="abc",L"verified ZIP drop and backup");
 auto reject=[&](auto fn){
  auto before=read(target);
  bool refused=false;try{fn();}catch(const S&){refused=true;}
  check(refused&&read(target)==before,L"unsafe ZIP drop");
 };
 reject([&]{stale.add();});
 reject([&]{ZipDropRequest({target,added}).add();});
 reject([&]{ZipDropRequest({target,target}).add();});
 reject([&]{ZipDropRequest({target,a,target.parent_path().parent_path()/L"other"}).add();});
 integration::clearZipDrop();
 reject([&]{ZipDropRequest({target,a}).add();});
 cout<<"ZIP drop opt-in, copy-only COM, dispatch, backup, changed target and conflicts PASS"<<endl;
}
void testShell(const P& root){
 auto app=root/L"shell files",work=root/L"右键 & test";
 fs::create_directory(work);auto a=work/L"A & B.txt",b=work/L"说明.txt";
 write(a,"A");write(b,"B");
 auto zip=quickPack({a,b},false),seven=quickPack({a,b},true);
 check(zip.filename()==L"右键 & test.zip"&&seven.filename()==L"右键 & test.7z",L"pack name");
 check(quickPack({a,b},false).filename()==L"右键 & test (2).zip",L"duplicate zip");
 auto one=quickPack({a},false);
 auto single=inspect(one);
 auto place=[&](const Archive& arc,menu::Action mode){return unpack(arc,work,false,{},false,false,{},mode);};
 check(place(single,menu::Here)==work&&read(work/L"A & B (2).txt")=="A",L"current");
 auto folder=place(single,menu::Folder);
 check(folder.filename()==L"A & B"&&read(folder/a.filename())=="A",L"folder");
 check(read(place(single,menu::Smart))=="A",L"smart single");
 auto result=place(inspect(seven),menu::Smart);
 check(read(result/b.filename())=="B"&&read(result/a.filename())=="A",L"smart multi");
 place(inspect(zip),menu::Here);
 check(read(work/L"说明 (2).txt")=="B"&&read(a)=="A",L"no overwrite");
 cout<<"quick pack ZIP/7Z, 3 extraction modes, collisions PASS"<<endl;
 wchar_t self[32768];GetModuleFileNameW(nullptr,self,32768);
 auto dll=read(home/L"build/panZipShell.dll");
 auto previous=integration::classes+L"*\\shell\\FengZip.Pack";
 {
  TestRegistry test;
  integration::put(previous+L"\\command",nullptr,quote(self)+L" /pack \"%1\"");
  auto old=integration::legacy(self);check(old.size()==1,L"legacy");
  integration::install(app,self,dll);integration::install(app,self,dll);
  integration::removeLegacy(old);
  check(integration::legacy(self).empty()&&integration::registered(app)&&integration::get(integration::verb,L"MultiSelectModel")==L"Player",L"registered");
  auto before=i18n::active.exchange(i18n::Language::Simplified);
  integration::switchSingle(app,true);
  i18n::active=i18n::Language::English;
  check(integration::menuState(app)==integration::MenuState::Repair&&
        integration::singleValid(integration::singleKeys[0],app/L"panZip.exe",true),L"old menu language recognized");
  integration::install(app,self,dll);
  check(integration::menuState(app)==integration::MenuState::Single&&
        integration::get(integration::singleKeys[0]+L"\\shell\\01",L"MUIVerb")==L"Open archive",L"localize compatible menu");
  integration::switchSingle(app,false);i18n::active=before;
 }
 for(auto version:{"1.3.0","1.4.0","1.5.0","1.6.0","1.7.0"}){
  TestRegistry test;
  auto prev=root/L"FengZip/Shell"/version,next=root/L"panZip/Shell/3.12.0";
  auto setupLegacy=[&]{
   fs::create_directories(prev);
   write(prev/L"FengZip.exe","old");write(prev/L"FengZipShell.dll","old");
   integration::put(integration::verb,L"ExplorerCommandHandler",integration::guid);
   integration::put(integration::verb,L"MUIVerb",L"FengZip");
   integration::put(integration::handler,nullptr,(prev/L"FengZipShell.dll").wstring());
  };
  setupLegacy();
  check(integration::previousFolder(next)==prev,L"previous registration detection");
  bool failed=false;
  try{integration::install(next,root/L"missing.exe",dll);}catch(const S&){failed=true;}
  check(failed&&integration::registered(prev)&&fs::exists(prev/L"FengZip.exe"),L"keep old shell after failed upgrade");
  check(integration::get(integration::verb,L"MUIVerb")==L"FengZip",L"keep old title after failure");
  check(integration::install(next,self,dll)&&integration::registered(next)&&!fs::exists(prev),L"shell upgrade");
  check(integration::get(integration::verb,L"MUIVerb")==L"panZip",L"updated menu title");
  check(integration::remove(next),L"remove updated menu");
  setupLegacy();
  check(integration::remove(prev)&&!fs::exists(prev),L"remove legacy menu");
  cout<<"shell "<<version<<" upgrade and failure rollback PASS"<<endl;
 }
 for(auto version:{"1.7.1","1.8.0","1.8.1","1.8.2","1.9.0","2.0.0","2.0.1","2.0.2","2.1.0","2.2.0","2.3.0","2.3.1","2.3.2","2.3.3","2.4.0","2.4.1","2.4.2","2.4.3","2.5.0","2.5.1","2.5.2","2.5.3","2.5.4","2.5.5","2.6.0","2.6.1","2.7.0","2.8.0","3.0.0","3.0.1","3.1.0","3.1.1","3.2.0","3.2.1","3.3.0","3.3.1","3.3.2","3.3.3","3.4.0","3.4.1","3.4.2","3.4.3","3.4.4","3.4.5","3.4.6","3.5.0","3.5.1","3.5.2","3.5.3","3.5.4","3.5.5","3.5.6","3.5.7","3.6.0","3.7.0","3.8.0","3.9.0","3.10.0","3.11.0"}){
  TestRegistry test;
  auto prev=root/L"panZip/Shell"/version,next=root/L"panZip/Shell/3.12.0";
  integration::install(prev,self,dll);
  check(integration::previousFolder(next)==prev,L"detect panZip menu");
  bool dropping=string_view(version)=="3.7.0"||string_view(version)=="3.8.0"||string_view(version)=="3.9.0"||string_view(version)=="3.10.0"||string_view(version)=="3.11.0";
  if(dropping){
   check(!menu::zipDropEnabled(),L"default ZIP drop");
   integration::put(L"Software\\panZip\\Capabilities",L"Executable",self);
   integration::put(integration::classes+menu::zipClass+L"\\shell\\open\\command",nullptr,quote(self)+L" /view \"%1\"");
   integration::put(menu::zipDropKey,nullptr,L"other");
   bool blocked=false;try{integration::enableZipDrop(prev);}catch(const S&){blocked=true;}
   integration::clearZipDrop();
   check(blocked&&integration::get(menu::zipDropKey)==L"other",L"foreign ZIP handler preserved");
   integration::drop(menu::zipDropKey);
   integration::enableZipDrop(prev);
  }
  check(integration::install(next,self,dll)&&!fs::exists(prev)&&integration::registered(next),L"upgrade panZip menu");
  check(menu::zipDropEnabled()==dropping,L"upgrade preserves ZIP drop preference");
  check(integration::remove(next),L"remove panZip menu");
  check(!menu::zipDropEnabled(),L"remove ZIP drop");
  cout<<"shell "<<version<<" upgrade PASS"<<endl;
 }
 menuTrace::Reader trace,duplicate;
 check(trace.start(GetCurrentProcessId())&&!duplicate.start(GetCurrentProcessId()),L"exclusive observation");
 HMODULE mod=LoadLibraryW((app/L"panZipShell.dll").c_str());check(mod,L"load dll");
 auto factory=(decltype(&DllGetClassObject))GetProcAddress(mod,"DllGetClassObject");
 auto unload=(decltype(&DllCanUnloadNow))GetProcAddress(mod,"DllCanUnloadNow");
 IClassFactory* f=nullptr;
 check(factory&&unload&&SUCCEEDED(factory(menu::clsid,IID_PPV_ARGS(&f))),L"class factory");
 IExplorerCommand* cmd=nullptr;check(SUCCEEDED(f->CreateInstance(nullptr,IID_PPV_ARGS(&cmd))),L"root");
 f->Release();check(unload()==S_FALSE,L"lifetime");
 EXPCMDFLAGS flags;cmd->GetFlags(&flags);check(flags==ECF_HASSUBCOMMANDS,L"submenu");
 auto plain=selectionOf({a,b}),archives=selectionOf({zip,seven}),only=selectionOf({zip});
 testZipDrop(cmd,plain,zip,a,b);
 EXPCMDSTATE rootState;
 check(cmd->GetState(nullptr,TRUE,&rootState)==S_OK&&rootState==ECS_HIDDEN,L"hidden without selection");
 check(cmd->GetState(only,TRUE,&rootState)==S_OK&&rootState==ECS_ENABLED,L"root enabled");
 PWSTR label=nullptr;check(SUCCEEDED(cmd->GetTitle(plain,&label))&&S(label)==L"panZip",L"menu title");CoTaskMemFree(label);
 PWSTR icon=nullptr;check(SUCCEEDED(cmd->GetIcon(plain,&icon))&&S(icon)==(app/L"panZip.exe").wstring()+L",0",L"icon");CoTaskMemFree(icon);
 {
 TestRegistry menuTest;
 check(i18n::save(i18n::current()),L"isolated shell language");
 IEnumExplorerCommand* commands=nullptr;check(SUCCEEDED(cmd->EnumSubCommands(&commands)),L"enum");
 for(auto i:menu::defaults()){
  IExplorerCommand* item=nullptr;check(commands->Next(1,&item,nullptr)==S_OK,L"next");
  for(DWORD n=0;n<=DWORD(i18n::Language::Russian);++n){
   auto language=i18n::Language(n);
   check(i18n::save(language),L"switch language");
   PWSTR title=nullptr;
   check(SUCCEEDED(item->GetTitle(only,&title))&&title&&*title&&
         S(title)==menu::title(i,i18n::resolve(language)),L"live menu language");
   CoTaskMemFree(title);
  }
  check(i18n::save(i18n::current())&&menu::parse(menu::items[i].arg)==i,L"stable shell verbs");
  EXPCMDSTATE state;
  bool quick=i==menu::Zip||i==menu::Seven||i==menu::TarGz||i==menu::Separate;
  check(SUCCEEDED(item->GetState(only,TRUE,&state))&&state==(quick?ECS_HIDDEN:ECS_ENABLED),L"single archive");
  check(SUCCEEDED(item->GetState(plain,TRUE,&state))&&state==(i>=menu::Pack?ECS_ENABLED:ECS_HIDDEN),L"multi plain");
  check(SUCCEEDED(item->GetState(archives,TRUE,&state))&&state==(i==menu::Open||quick?ECS_HIDDEN:ECS_ENABLED),L"multi archives");
  if(i==menu::Zip)check(SUCCEEDED(item->Invoke(plain,nullptr)),L"invoke");
  item->Release();
 }
 commands->Release();
 {
  using namespace menuTrace;
  auto observed=trace.read();
  check(observed.flags==(Created|Properties|Title|Enabled|Hidden|Enumerated|Returned|Available|Extract|Invoked|Started)&&!observed.error,L"menu trace");
  check(cmd->Invoke(nullptr,nullptr)==E_INVALIDARG&&(trace.read().flags&Failed)&&trace.read().error==E_INVALIDARG,L"invoke failure");
  cout<<"Shell trace: activation, title, selection, enumeration, dispatch and failure PASS"<<endl;
 }
 auto order=menu::defaults();swap(order[0],order[7]);order[1]|=menu::hidden;
 check(menu::writeOrder(order)&&SUCCEEDED(cmd->EnumSubCommands(&commands)),L"menu reorder");
 for(auto value:order)if(!(value&menu::hidden)){
  IExplorerCommand* item=nullptr;check(commands->Next(1,&item,nullptr)==S_OK,L"visible item");
  PWSTR title=nullptr;check(SUCCEEDED(item->GetTitle(plain,&title))&&S(title)==menu::title(value),L"custom order");CoTaskMemFree(title);item->Release();
 }
 IExplorerCommand* end=nullptr;check(commands->Next(1,&end,nullptr)==S_FALSE,L"hidden item");
 commands->Release();
 {
  menu::Presets shortcuts;
  shortcuts.count=2;
  auto& extract=shortcuts.data[0];extract.position=0;extract.action=menu::Smart;wcscpy(extract.title,L"解压到桌面");
  auto& backup=shortcuts.data[1];backup.position=1;backup.date=1;wcscpy(backup.title,L"打包备份");
  check(menu::writePresets(shortcuts)&&SUCCEEDED(cmd->EnumSubCommands(&commands)),L"custom commands");
  IExplorerCommand* first=nullptr;
  check(commands->Next(1,&first,nullptr)==S_OK,L"first shortcut");
  EXPCMDSTATE state;PWSTR title=nullptr;GUID id{};
  check(SUCCEEDED(first->GetCanonicalName(&id))&&id.Data1==menu::clsid.Data1+menu::Count&&
        SUCCEEDED(first->GetTitle(only,&title))&&S(title)==extract.title,L"extract preset title");
  CoTaskMemFree(title);
  check(first->GetState(plain,TRUE,&state)==S_OK&&state==ECS_HIDDEN&&
        first->GetState(archives,TRUE,&state)==S_OK&&state==ECS_ENABLED,L"extract preset selection");
  first->Release();
  IEnumExplorerCommand* clone=nullptr;
  check(commands->Clone(&clone)==S_OK&&clone->Next(1,&first,nullptr)==S_OK,L"clone preset commands");
  check(SUCCEEDED(first->GetTitle(plain,&title))&&S(title)==backup.title&&
        first->GetState(plain,TRUE,&state)==S_OK&&state==ECS_ENABLED,L"pack preset");
  CoTaskMemFree(title);first->Release();clone->Release();
  check(commands->Skip(1)==S_OK&&commands->Next(1,&first,nullptr)==S_OK&&
        SUCCEEDED(first->GetTitle(only,&title))&&S(title)==menu::title(order.front()),L"preset skip");
  CoTaskMemFree(title);first->Release();commands->Release();
  cout<<"Shell custom commands, archive filtering and stable enumeration PASS"<<endl;
 }
 }
 cmd->Release();plain->Release();archives->Release();only->Release();
 check(unload()==S_OK,L"unload");FreeLibrary(mod);
 // 子进程重命名后文件可能短暂被占用。沿用原超时，只在读到数据后校验完整参数。
 string received;
 for(int i=0;i<100;++i){
  if(fs::exists(work/L"received")&&!(received=read(work/L"received")).empty())break;
  Sleep(30);
 }
 check(received==utf8(a.wstring()+L"\n"+b.wstring()),L"argv");
 // 参数文件就绪时，测试子进程可能仍在退出，等它释放 EXE 后再验证移除。
 auto pid=stoul(read(work/L"child.pid"));
 Handle child(OpenProcess(SYNCHRONIZE,FALSE,pid));
 if(child.h)check(WaitForSingleObject(child,5000)==WAIT_OBJECT_0,L"shell child exit");
 else check(GetLastError()==ERROR_INVALID_PARAMETER,L"shell child handle");
 cout<<"COM icon, 11 commands, reorder and hide, selection states, command line PASS"<<endl;
 {
  TestRegistry test;
  integration::put(integration::handler,nullptr,(app/L"panZipShell.dll").wstring());
  integration::put(integration::verb,L"ExplorerCommandHandler",integration::guid);
  check(integration::remove(app)&&!integration::registered(app)&&integration::remove(app),L"remove");
  integration::put(integration::handler,nullptr,L"other.dll");
  bool conflict=false;try{integration::install(app,self,dll);}catch(const S&){conflict=true;}
  check(conflict&&integration::get(integration::handler)==L"other.dll",L"foreign registration");
 }
 cout<<"isolated HKCU migration, removal and conflict PASS"<<endl;
}
