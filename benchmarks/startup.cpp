// 与待测版本的 main.cpp、app.res 和静态库一起编译。只计主窗口初始化，不含进程加载。
#include "main.cpp"
#include "test_registry.hpp"
#include <psapi.h>
#include <iostream>

int wmain(){
 using Clock=chrono::steady_clock;
 auto name=L"panZip-bench-"+to_wstring(GetCurrentProcessId());
 auto desk=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
 if(!desk||!SetThreadDesktop(desk))return 1;
 appInst=GetModuleHandleW(nullptr);
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);
 executable=path;home=executable.parent_path();
 TestRegistry isolated;
 integration::put(menu::settings,integration::menuPreference,L"0");
 updates::enable(false);
 // runApp 内同步调用 UpdateWindow。消息循环开始时退出，不显示在用户桌面上。
 MSG msg;PeekMessageW(&msg,nullptr,0,0,PM_NOREMOVE);PostQuitMessage(0);
 auto start=Clock::now();
 int result=runApp(appInst,SW_SHOWNOACTIVATE,{});
 auto end=Clock::now();
 PROCESS_MEMORY_COUNTERS_EX memory{};
 if(result||!IsWindowVisible(win)||
    !GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory),sizeof(memory)))return 2;
 cout<<chrono::duration<double,milli>(end-start).count()<<" "<<memory.PrivateUsage<<" "
     <<memory.WorkingSetSize<<" "<<GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<<endl;
 DestroyWindow(win);
}
