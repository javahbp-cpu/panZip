// 隐藏创建实际的任务对话框。仅在本进程中发消息，不操作用户桌面。
#include "main.cpp"
#include <iostream>
int wmain(){
 namespace t=extraction;
 try{
  appInst=GetModuleHandleW(nullptr);
  OleInitialize(nullptr);
  INITCOMMONCONTROLSEX classes{sizeof(classes),ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS};
  InitCommonControlsEx(&classes);
  dpi=screenDpi();home=fs::current_path();engineDir=home/L"7zip-26.06";
  Stage stage(home);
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
