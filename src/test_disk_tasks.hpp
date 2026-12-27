#pragma once
namespace diskTest {
using namespace diskTasks;
inline S eventName(DWORD disk){return L"Local\\panZip.TestDisk."+to_wstring(disk);}
inline int child(DWORD disk){
 Handle ready(OpenEventW(EVENT_MODIFY_STATE,FALSE,eventName(disk).c_str()));
 Handle finish(OpenEventW(SYNCHRONIZE,FALSE,(eventName(disk)+L".done").c_str()));
 Lease lease;lease.enter(disk);
 if(!ready.h||!finish.h||!lease.held||!SetEvent(ready))return 2;
 // 模拟持有互斥量时进程异常结束，不运行 Lease 的析构。
 ExitProcess(WaitForSingleObject(finish,15000)==WAIT_OBJECT_0?0:3);
}
inline bool until(const auto& done){
 auto end=GetTickCount64()+3000;
 while(!done()&&GetTickCount64()<end)Sleep(1);
 return done();
}
inline void run(const P& app){
 // 使用合成磁盘编号，不占用本机任何实际解压任务的锁。
 DWORD disk=0x80000000u|GetCurrentProcessId();
 Handle ready(CreateEventW(nullptr,TRUE,FALSE,eventName(disk).c_str()));
 Handle finish(CreateEventW(nullptr,TRUE,FALSE,(eventName(disk)+L".done").c_str()));
 auto line=quote(app.native())+L" --disk-holder "+to_wstring(disk);
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 check(ready.h&&finish.h&&CreateProcessW(app.c_str(),line.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,
       nullptr,nullptr,&si,&pi),L"start disk test child");
 Handle process(pi.hProcess),thread(pi.hThread);
 check(WaitForSingleObject(ready,5000)==WAIT_OBJECT_0,L"disk owner ready");
 Lease other;other.enter(disk+1);check(other.held&&!waiting,L"different disk can run");
 Lease skipped;skipped.acquire(app.parent_path(),bulkZipBytes-1);skipped.enter(MAXDWORD);
 check(!skipped.gate.h,L"small and unknown disk bypass");
 PauseControl control;
 Lease direct;
 for(bool pausable:{false,true}){
  Lease managed;managed.control=&control;
  auto& contender=pausable?managed:direct;
  bool seen=false,stopped=false;
  jthread cancel([&]{
   seen=until([]{return waiting.load();});
   cancelTask=true;if(pausable)control.pause(false);
  });
  try{contender.enter(disk);}catch(const S& e){stopped=e==L"操作已取消";}
  cancel.join();contender.release();cancelTask=false;
  check(seen&&stopped&&!waiting&&!pausedTask,L"cancel queued extraction");
 }
 // direct 保留了同一互斥量的句柄，确保走 WAIT_ABANDONED 而非新建锁。
 SetEvent(finish);
 DWORD code=1;
 check(WaitForSingleObject(process,5000)==WAIT_OBJECT_0&&GetExitCodeProcess(process,&code)&&!code,L"disk child exit");
 Lease recovered;recovered.enter(disk);check(recovered.held,L"take over abandoned disk");recovered.release();
 Lease active;active.control=&control;active.enter(disk);
 check(WaitForSingleObject(direct.gate,0)==WAIT_TIMEOUT,L"pausable extraction owns disk");
 control.pause(true);
 check(WaitForSingleObject(direct.gate,3000)==WAIT_OBJECT_0,L"pause releases disk");
 control.pause(false);
 check(waiting&&pausedTask,L"resume must re-acquire disk before writing");
 ReleaseMutex(direct.gate);
 check(until([]{return !waiting&&!pausedTask;}),L"resume after other task");
 check(WaitForSingleObject(direct.gate,0)==WAIT_TIMEOUT,L"resumed task owns disk");
 control.pause(true);active.release();control.pause(false);
 check(!waiting&&!pausedTask,L"cancel paused task");
 cout<<"Disk tasks: same/different disks, cancel, abandoned owner, pause and resume PASS"<<endl;
}
} // namespace diskTest
