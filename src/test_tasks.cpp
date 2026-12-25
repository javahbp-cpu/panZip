// 隐藏创建实际的任务对话框。仅在本进程中发消息，不操作用户桌面。
#include "main.cpp"
#include <iostream>
#include "test_registry.hpp"
// 用临时 HKCU 和测试目录模拟旧菜单，不碰机器上已安装的副本。
void testShellSync(const P& root){
 namespace shell=integration;
 TestRegistry registry;
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);
 P source=path,dir=root/L"panZip/Shell"/updates::version;
 P old=dir.parent_path()/L"2.0.2",legacy=root/L"FengZip/Shell/1.3.0";
 auto dll=resource(210);
 auto sync=[&]{return shell::syncEnabled(dir,source,dll);};
 check(!sync()&&!fs::exists(dir),L"never enabled");
 shell::install(old,source,dll);
 shell::put(shell::handler,nullptr,L"other.dll");
 check(!sync()&&shell::get(shell::handler)==L"other.dll",L"foreign menu");
 shell::put(shell::handler,nullptr,shell::shellLibrary(old).wstring());
 shell::drop(shell::verb);
 check(!sync()&&!fs::exists(dir),L"missing menu verb");
 shell::put(shell::verb,L"ExplorerCommandHandler",shell::guid);
 fs::create_directories(dir);
 P conflict=dir/L"panZip.exe";ofstream(conflict)<<"keep";
 bool failed=false;
 try{sync();}catch(const S&){failed=true;}
 check(failed&&fs::file_size(conflict)==4&&shell::registered(old)&&fs::exists(old/L"panZip.exe"),L"sync rollback");
 fs::remove(conflict);
 check(sync()&&!fs::exists(old)&&shell::registered(dir),L"retry menu sync");
 check(!sync()&&fs::file_size(conflict)==fs::file_size(source),L"idempotent");
 check(shell::remove(dir)&&!sync()&&!fs::exists(dir),L"stay disabled");
 fs::create_directories(legacy);
 fs::copy_file(source,legacy/L"FengZip.exe");
 ofstream(shell::shellLibrary(legacy),ios::binary).write(dll.data(),dll.size());
 shell::put(shell::verb,L"ExplorerCommandHandler",shell::guid);
 shell::put(shell::handler,nullptr,shell::shellLibrary(legacy).wstring());
 check(sync()&&shell::registered(dir)&&!fs::exists(legacy),L"legacy menu sync");
 check(shell::remove(dir),L"remove synced legacy menu");
 cout<<"Menu sync: disabled, foreign, incomplete, conflict, retry, repeat, removal and legacy PASS"<<endl;
}
void testEngineCleanup(const P& root){
 auto saved=engineDir;
 P folder;jthread release;
 {
  Stage stage(root);folder=stage.path;engineDir=folder;
  auto file=folder/L"component";ofstream(file)<<"test";
  HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
  check(h!=INVALID_HANDLE_VALUE,L"lock component");
  release=jthread([h]{Sleep(45);CloseHandle(h);});
 }
 release.join();engineDir=saved;
 check(!fs::exists(folder),L"temporary component cleanup");
 cout<<"Temporary engine lock cleanup PASS"<<endl;
}
void testPacking(const P& root){
 namespace p=packing;
 TestRegistry registry;
 P dir=root/L"报表";fs::create_directory(dir);
 vector<P> files={dir/L"一月.csv",dir/L"二月.csv"};
 ofstream(files[0])<<"abc";ofstream(files[1])<<"defg";
 p::Dialog d{files};
 HWND w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(107),nullptr,p::dialogProc,(LPARAM)&d);
 check(w&&!IsWindowVisible(w)&&d.suffix()==L".zip"&&d.level()==3,L"pack dialog");
 auto set=[&](int id,const wchar_t* value){SetDlgItemTextW(w,id,value);};
 auto click=[&](int id){SendDlgItemMessageW(w,id,BM_CLICK,0,0);};
 auto rejected=[&]{try{d.accept();}catch(const S&){return true;}return false;};
 d.select(p::Format,4);d.command(p::Format,CBN_SELCHANGE);
 check(field(d.control(p::Name))==L"报表.tar.gz",L"format");
 set(p::Name,L"春季.zip");d.command(p::Name,EN_KILLFOCUS);
 check(d.suffix()==L".zip",L"typed suffix");
 click(p::Recommend);
 check(d.level()==5&&field(d.control(p::Name))==L"春季.7z",L"recommend");
 check(p::suggest({L"test.jpg"},false).choice.level==0&&p::suggest({L"a.sh"},false).choice.suffix==L".tar.gz",L"file types");
 click(p::More);click(p::Encrypt);
 set(1101,L"dummy");set(1103,L"different");check(rejected(),L"password mismatch");
 d.chooseFormat({L".tar.gz",3});
 check(!IsWindowEnabled(d.control(IDOK))&&rejected(),L"no silent downgrade");
 click(p::Encrypt);click(p::Recommend);set(p::Volume,L"0");check(rejected(),L"zero volume");
 set(p::Volume,L"");click(p::Separate);
 check(field(d.control(p::Preview)).find(L"一月.7z")!=S::npos,L"preview");
 d.accept();DestroyWindow(w);
 check(d.plan.separate&&!d.plan.key&&p::preference().suffix==L".7z"&&p::preference().level==5,L"remember");
 p::remember({},false);check(p::preference().suffix==L".zip",L"forget");
 Result result;
 packPlan(files,d.plan,result);packPlan(files,d.plan,result);
 check(result.error.empty()&&inspect(dir/L"一月.7z").bytes==3&&inspect(dir/L"二月 (2).7z").bytes==4,L"separate");
 check(quickPack(files,false,true)==dir/L"报表.tar.gz",L"quick tar.gz");
 P data=root/L"large.bin";ofstream(data,ios::binary)<<string(2200000,'v');
 for(S ext:{L".zip",L".7z"}){
  auto create=[&]{return pack({data},root/(L"part"+ext),false,{},PackOptions{0,1});};
  auto first=create(),again=create();
  check(first.parent_path()!=again.parent_path()&&first.filename()==L"part"+ext+L".001"&&
        fs::file_size(first)==1048576&&fs::exists(first.parent_path()/(L"part"+ext+L".003")),L"volume group");
  success(engine({L"t",L"--",first.wstring()}));
  unpack(inspect(again),root,true);
 }
 vector<pair<int,S>> tools={{CLEAR,L"close"},{CPAUTO,L"encoding"},{CUSTOM_MENU,L"customize"}};
 auto menuHandle=buildMenu(tools);
 check(GetMenuItemCount(menuHandle)==1&&GetMenuItemID(menuHandle,0)==CUSTOM_MENU,L"home menu");
 DestroyMenu(menuHandle);
 current=make_shared<Archive>();current->cp=65001;
 menuHandle=buildMenu(tools);auto codes=GetSubMenu(menuHandle,1);
 check(GetMenuItemCount(codes)==4&&(GetMenuState(codes,CPUTF,MF_BYCOMMAND)&MF_CHECKED),L"encoding menu");
 DestroyMenu(menuHandle);current.reset();
 menuEditor::Dialog editor;
 w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(108),nullptr,menuEditor::dialogProc,(LPARAM)&editor);
 check(w&&editor.list&&!IsWindowVisible(w),L"menu editor");
 ListView_SetCheckState(editor.list,0,FALSE);editor.command(menuEditor::Down);
 check(editor.order[1]==(menu::Open|menu::hidden)&&editor.selected()==1,L"move hidden");
 editor.command(menuEditor::Up);editor.command(menuEditor::Reset);editor.read();
 check(editor.order==menu::defaults(),L"reset order");DestroyWindow(w);
 cout<<"Compression dialog, preferences, separate archives, ZIP/7Z volumes and menu editor PASS"<<endl;
}
int wmain(){
 namespace t=extraction;
 try{
  appInst=GetModuleHandleW(nullptr);
  OleInitialize(nullptr);
  INITCOMMONCONTROLSEX classes{sizeof(classes),ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS};
  InitCommonControlsEx(&classes);
  dpi=screenDpi();home=fs::current_path();engineDir=home/L"7zip-26.06";
  Stage stage(home);
  testShellSync(stage.path);
  testEngineCleanup(stage.path);
  testPacking(stage.path);
  P src=stage.path/L"资料",out=stage.path/L"输出",missing=stage.path/L"缺失.zip";
  fs::create_directory(src);
  for(int i=0;i<400;++i)ofstream(src/to_wstring(i))<<string(16384,'a');
  auto zip=pack({src},stage.path/L"任务.zip");
  auto seven=pack({src},stage.path/L"文档.7z");
  requestedThreads=1;
  t::Dialog d;
  struct StopOnError{~StopOnError(){if(uncaught_exceptions()){cancelTask=true;pausedTask=false;}}} guard;
  HWND w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(106),nullptr,t::dialogProc,(LPARAM)&d);
  check(w&&d.list&&!IsWindowVisible(w),L"dialog");
  for(int id=t::Add;id<=t::Retry;++id)check(GetDlgItem(w,id),L"control");
  auto command=[&](int id){SendMessageW(w,WM_COMMAND,id,0);};
  auto wait=[&](auto condition){
   U end=GetTickCount64()+30000;
   while(!condition()){
    MSG msg;
    if(PeekMessageW(&msg,w,0,0,PM_REMOVE))DispatchMessageW(&msg);
    else Sleep(1);
    if(GetTickCount64()>end){cancelTask=true;pausedTask=false;throw S(L"timeout");}
   }
  };
  auto idle=[&]{return d.active<0;};
  d.add({zip,missing,seven,zip});
  check(d.jobs.size()==3&&ListView_GetItemCount(d.list)==3,L"duplicate");
  SetDlgItemTextW(w,t::Folder,out.c_str());command(IDOK);
  wait([&]{return d.mode==t::Dialog::Durable&&doneBytes>0;});
  command(t::Pause);Sleep(80);U bytes=doneBytes;Sleep(90);
  check(pausedTask&&bytes==doneBytes,L"pause");
  command(t::Pause);wait([&]{return doneBytes>bytes;});
  command(t::Pause);command(t::Stop);wait(idle);
  check(!pausedTask&&!cancelTask&&d.jobs[0].state==t::Stopped&&d.jobs[1].state==t::Waiting,L"stop");
  command(IDOK);
  wait([&]{return d.active==2&&d.mode==t::Dialog::Direct;});
  command(t::Pause);check(pausedTask,L"7Z pause");command(t::Pause);wait(idle);
  check(d.jobs[0].state==t::Complete&&d.jobs[0].detail.starts_with(L"复用")&&
        d.jobs[1].state==t::Failed&&d.jobs[2].state==t::Complete,L"continue");
  check(IsWindowEnabled(GetDlgItem(w,t::Retry))&&!IsWindowEnabled(GetDlgItem(w,IDOK)),L"retry button");
  fs::copy_file(zip,missing);
  command(t::Retry);wait(idle);
  check(d.jobs[1].state==t::Complete&&!fs::exists(out/L"资料 (4)")&&fs::exists(out/L"资料 (3)/399"),L"retry");
  DestroyWindow(w);
  cout<<"Task dialog: duplicate, pause, continue, stop, resume, 7Z, failure, retry only PASS"<<endl;
 }catch(...){cerr<<utf8(failure())<<endl;return 2;}
 return 0;
}
