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
 P old=dir.parent_path()/L"2.0.1",legacy=root/L"FengZip/Shell/1.3.0";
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
