// 分别包含对照版、新版的 main.cpp 并链接 app.res。只创建本进程的隐藏窗口。
#include "main.cpp"
#include <iostream>

int wmain(int argc,wchar_t** argv){
 if(argc!=3)return 2;
 try{
  P file=fs::absolute(argv[1]);int expected=stoi(argv[2]);
  appInst=GetModuleHandleW(nullptr);
  check(SUCCEEDED(OleInitialize(nullptr)),L"OLE");
  INITCOMMONCONTROLSEX classes{sizeof(classes),ICC_LISTVIEW_CLASSES|ICC_PROGRESS_CLASS};
  check(InitCommonControlsEx(&classes),L"controls");
  dpi=screenDpi();home=fs::current_path();
  EngineFiles runtime;
  ensureEngine=[&](int component){runtime.prepare(component);};
  WNDCLASSW wc{};wc.hInstance=appInst;wc.lpfnWndProc=proc;wc.lpszClassName=L"panZipListBenchmark";
  check(RegisterClassW(&wc),L"window class");
  auto w=CreateWindowW(wc.lpszClassName,L"panZip",WS_OVERLAPPEDWINDOW,0,0,px(900),px(600),
                       nullptr,nullptr,appInst,nullptr);
  check(w&&!IsWindowVisible(w)&&!current,L"hidden window");
  int first=0,rows=0;
  double ready=0;
  const auto start=chrono::steady_clock::now();
  auto ms=[&]{return chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();};
  load(file);
  while(busy){
   MSG msg;
   if(!PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
    check(MsgWaitForMultipleObjectsEx(0,nullptr,120000,QS_ALLINPUT,MWMO_INPUTAVAILABLE)==WAIT_OBJECT_0,L"timeout");
    continue;
   }
   DispatchMessageW(&msg);
   check(ms()<120000,L"timeout");
   if(first||!current||!listBox||!IsWindowEnabled(listBox)||!(GetWindowLongPtrW(listBox,GWL_STYLE)&WS_VISIBLE))continue;
   int count=ListView_GetItemCount(listBox);
   if(count<=0)continue;
   rows=min(count,int(ListView_GetCountPerPage(listBox)));
   check(rows>0&&visible.size()==size_t(count),L"unexpected list layout");
   // 虚拟列表由窗口回调填充。逐行取名称，不能只看有无占位行。
   for(int i=0;i<rows;++i){
    wchar_t text[256]{};
    NMLVDISPINFOW info{};
    info.hdr={listBox,60,LVN_GETDISPINFOW};
    info.item.mask=LVIF_TEXT;info.item.iItem=i;info.item.pszText=text;info.item.cchTextMax=256;
    SendMessageW(w,WM_NOTIFY,60,(LPARAM)&info);
    check(*text&&entryLeaf(current->files.at(visible.at(i)).name)==text,L"first screen text");
   }
   first=count;ready=ms();
  }
  auto complete=ms();
  check(first&&current&&current->file==file&&current->files.size()==size_t(expected)&&
        ListView_GetItemCount(listBox)==expected,L"incomplete list");
  cout<<"{\"ready_ms\":"<<ready<<",\"full_ms\":"<<complete<<",\"first_count\":"<<first
      <<",\"checked_rows\":"<<rows<<",\"files\":"<<expected<<"}"<<endl;
  DestroyWindow(w);OleUninitialize();return 0;
 }catch(...){
  cancelTask=true;pausedTask=false;
  if(task.joinable())task.join();
  cerr<<utf8(failure())<<endl;return 1;
 }
}
