#pragma once
// 同一登录会话的解码进程共用提交内存上限，每个任务单独负责子进程的生命周期。
namespace decodeJob {
inline bool worker=false,enabled=false;
inline mutex inheritance;
constexpr U mib=1ull<<20;
constexpr U budget(U physical){return clamp<U>(physical/3,512*mib,4096*mib);}
inline U capacity(){
 MEMORYSTATUSEX info{};info.dwLength=sizeof(info);
 return budget(GlobalMemoryStatusEx(&info)?info.ullTotalPhys:1536*mib);
}
inline unsigned slots(U bytes){return unsigned(clamp<U>(bytes/(768*mib),2,4));}
inline U taskLimit(){auto n=capacity();return n/slots(n);}
struct Group{
 Handle task;
 bool pair=false;
 // 不同启动器可能已经分别在各自的 Windows 作业中，不能再共享同一父作业。
 // 用有名称的独立作业原子占用额度。最后一个句柄关闭时，系统收回额度并清理该任务。
 void acquire(unsigned processes=1,bool background=false){
  check(!worker&&(processes==1||processes==2),decodeSandbox::denied);
  decodeSandbox::notice();
  // Windows 7 不支持嵌套作业。两端仍受同一作业的进程数、内存与退出限制。
  pair=processes==2&&decodeSandbox::host()!=decodeSandbox::Host::Win7;
  auto total=capacity();auto count=slots(total);
  for(unsigned attempt=0;;++attempt){
   for(unsigned i=0;i<count;++i){
    auto name=L"Local\\panZip.Decode.Slot.v1."+to_wstring(i);
    SetLastError(ERROR_SUCCESS);
    task.h=CreateJobObjectW(nullptr,name.c_str());
    auto error=GetLastError();
    check(task.h,L"无法建立独立解码任务。");
    if(error==ERROR_ALREADY_EXISTS){task.close();continue;}
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
    info.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_JOB_MEMORY|JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE|
                                           JOB_OBJECT_LIMIT_DIE_ON_UNHANDLED_EXCEPTION|JOB_OBJECT_LIMIT_ACTIVE_PROCESS;
    info.BasicLimitInformation.ActiveProcessLimit=processes;
    info.JobMemoryLimit=background?min<U>(total/count,256*mib):total/count;
    check(SetInformationJobObject(task,JobObjectExtendedLimitInformation,&info,sizeof(info)),
          L"系统不允许设置解码内存上限。");
    return;
   }
   // 等待期间不能一直占用盘锁，避免与另一窗口的暂停任务相互等待。
   check(!background&&attempt<60,L"同时解压的任务较多，请等其他任务完成后重试。");
   checkpoint();Sleep(80);
  }
 }
 void start(HANDLE process,HANDLE thread,decodeSandbox::Profile* retire=nullptr){
  try{
   check(task.h&&AssignProcessToJobObject(task,process),L"系统不允许为解码进程设置资源限制。");
   if(pair){
    // 两路管道共用一个内存额度，各自的子作业只容纳当前进程。只有主进程能加入另一端。
    Handle leaf(CreateJobObjectW(nullptr,nullptr));
    JOBOBJECT_BASIC_LIMIT_INFORMATION one{};
    one.LimitFlags=JOB_OBJECT_LIMIT_ACTIVE_PROCESS;one.ActiveProcessLimit=1;
    check(leaf.h&&SetInformationJobObject(leaf,JobObjectBasicLimitInformation,&one,sizeof(one))&&
          AssignProcessToJobObject(leaf,process),decodeSandbox::denied);
   }
   if(retire)retire->retire();
   check(ResumeThread(thread)!=DWORD(-1),L"启动解码进程失败。");
  }catch(...){TerminateProcess(process,255);WaitForSingleObject(process,INFINITE);throw;}
 }
};
}
