#pragma once
#include <condition_variable>

namespace diskTasks {
// 一次只占用目标物理盘。两个任务互换源盘和目标盘时，也不需要等待对方释放源盘。
inline DWORD diskNumber(const wchar_t* root){
 wchar_t volumeName[MAX_PATH]=LR"(\\.\C:)";
 if(wcslen(root)==3&&root[1]==L':')volumeName[4]=root[0];
 else{
  // 挂在目录下的卷不能按父路径的盘符判断。
  if(!GetVolumeNameForVolumeMountPointW(root,volumeName,MAX_PATH))return MAXDWORD;
  size_t n=wcslen(volumeName);
  if(!n||volumeName[n-1]!=L'\\')return MAXDWORD;
  volumeName[n-1]=0;
 }
 Handle volume(CreateFileW(volumeName,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
 VOLUME_DISK_EXTENTS extents{};DWORD size=0;
 if(volume.h==INVALID_HANDLE_VALUE||
    !DeviceIoControl(volume,IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS,nullptr,0,&extents,sizeof(extents),&size,nullptr)||
    size<sizeof(extents)||extents.NumberOfDiskExtents!=1)return MAXDWORD;
 return extents.Extents[0].DiskNumber;
}
inline DWORD target(const P& path){
 wchar_t root[MAX_PATH]{};
 if(!GetVolumePathNameW(path.c_str(),root,MAX_PATH))return MAXDWORD;
 UINT type=GetDriveTypeW(root);
 return type==DRIVE_FIXED||type==DRIVE_REMOVABLE?diskNumber(root):MAXDWORD;
}
inline atomic_bool waiting=false;
inline constexpr auto message=L"正在等待同一硬盘上的解压任务…";

// 任务窗口的“暂停”和等待磁盘都阻止工作线程继续。点“继续”时，必须重新拿到盘锁才可写入。
struct PauseControl {
 mutex guard;
 condition_variable changed;
 bool paused=false,blocked=false;
 void pause(bool value){
  lock_guard lock(guard);
  paused=value;pausedTask=paused||blocked;
  changed.notify_all();
 }
 void queued(bool value){
  blocked=value;pausedTask=paused||blocked;waiting=value;
  changed.notify_all();
 }
};
inline thread_local PauseControl* task=nullptr;

struct Lease {
 Handle gate;
 bool held=false,finished=false;
 PauseControl* control=task;
 jthread owner;
 static bool acquired(DWORD code){return code==WAIT_OBJECT_0||code==WAIT_ABANDONED;}
 // Windows 互斥量必须由获得它的线程释放。只为可暂停的大任务保留一个等待线程。
 void watch(){
  unique_lock lock(control->guard);
  while(!finished){
   control->changed.wait(lock,[&]{return finished||!control->paused;});
   if(finished)break;
   lock.unlock();auto code=WaitForSingleObject(gate,80);lock.lock();
   if(code==WAIT_TIMEOUT)continue;
   if(!acquired(code))break;
   control->queued(false);
   control->changed.wait(lock,[&]{return finished||control->paused;});
   if(!finished)control->queued(true);
   ReleaseMutex(gate);
  }
  control->queued(false);
 }
 void enter(DWORD number){
  if(number==MAXDWORD)return;
  auto name=L"Local\\panZip.Extract.Disk."+to_wstring(number);
  gate.h=CreateMutexW(nullptr,FALSE,name.c_str());
  // 未知卷、无权打开互斥量或无法创建调度线程时，沿用各任务自己的调速器。
  if(!gate.h)return;
  if(control){
   unique_lock lock(control->guard);
   try{owner=jthread([this]{watch();});}catch(const system_error&){return;}
   control->queued(true);
   while(control->blocked&&!cancelTask)control->changed.wait_for(lock,chrono::milliseconds(80));
  }else{
   auto code=WaitForSingleObject(gate,0);
   while(code==WAIT_TIMEOUT&&!cancelTask){
    waiting=true;
    code=WaitForSingleObject(gate,80);
   }
   waiting=false;held=acquired(code);
  }
  checkpoint();
 }
 void acquire(const P& parent,U bytes){
  if(bytes>=bulkZipBytes)enter(target(parent));
 }
 void release(){
  if(owner.joinable()){
   {lock_guard lock(control->guard);finished=true;control->changed.notify_all();}
   owner.join();
  }
  if(held){ReleaseMutex(gate);held=false;}
 }
 ~Lease(){release();}
};
} // namespace diskTasks
