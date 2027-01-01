#pragma once
#include <deque>

// 仅由写线程更新。卷计数也包含其他程序的 I/O，pending 是估算，不代表持久化保证。
struct ZipDiskModel {
 static constexpr U MiB=1ull<<20;
 static constexpr DWORD chunk=512u<<10;
 static constexpr double period=0.125,ticks=1e7;
 DISK_PERFORMANCE last{};
 U pending=0,limit=32*MiB,memoryCap=32*MiB,observed=0,directBytes=0;
 double bandwidth=0,rate=0,seconds=0,idleSeconds=0,queuedSeconds=0,measured=0;
 bool fast=false,busy=false;
 // 队列拥塞时立即让行。只有磁盘持续繁忙且读请求受影响时才延长退让。
 double pressure=0,slowSeconds=0,stalls=0,readHold=0;
 // SSD 回收期间，即使队列为空也可能刚结束一次长阻塞。连续慢读累积，安静后渐退。
 void observeRead(double elapsed,double latency){
  stalls=max(0.,stalls-elapsed/(16*period));
  auto budget=readBudget();
  if(latency>4*budget)stalls=min(1.,stalls+0.5);
  // 读请求完成时卷队列可能已经清空。连续慢读时暂留调度余量，安静两个采样周期后恢复。
  if(latency>budget&&(stalls>0.5||pressure>0))readHold=2*period;
  else readHold=max(0.,readHold-elapsed);
 }
 bool protectReads()const{return fast&&readHold>0&&(pressure>0||stalls>0.5);}
 bool paceBursts()const{return fast&&stalls>0.5;}
 static constexpr double ssdMargin=0.008;
 double readBudget()const{return fast?baseline()*6+ssdMargin:baseline()*3+0.025;}
 // 采样发生在同步写之间。只有卷上仍有请求且反复发生慢读，才切到后台。
 bool deferWrites()const{return fast&&last.QueueDepth&&busy&&pressure>0&&stalls>0.5;}
 void feedback(double elapsed,bool saturated,bool slow){
  if(!saturated){pressure=0;return;}
  pressure=slow?min(1.,pressure+elapsed/period):max(0.,pressure-elapsed/(period*2));
 }
 // 优先采用单读延迟。保留当前秒和前一秒的最小值，缓存命中不再永久拉低基线。
 struct ReadFloor {
  double single=0,mean=0;
  static double lower(double a,double b){return a&&b?min(a,b):max(a,b);}
  void record(double read,DWORD count){
   if(count==1)single=lower(single,read);
   mean=lower(mean,read);
  }
 } current,previous;
 double age=0;
 double baseline()const{
  auto single=ReadFloor::lower(current.single,previous.single);
  return single?single:ReadFloor::lower(current.mean,previous.mean);
 }
 void resize(){
  limit=U(clamp(2.5*bandwidth,double(min(32*MiB,memoryCap)),double(memoryCap)));
 }
 void memory(U available){
  memoryCap=max<U>(chunk,available/16);
  resize();
 }
 unsigned depthLimit()const{
  // 高吞吐设备可以在一次正常读取期间消化更多块。
  return fast?2+unsigned(min(6.,bandwidth*baseline()/chunk)):2;
 }
 void adjust(const DISK_PERFORMANCE& info){
  auto dt=info.QueryTime.QuadPart-last.QueryTime.QuadPart;
  if(!dt)return;
  if(dt<0||info.BytesWritten.QuadPart<last.BytesWritten.QuadPart||info.ReadTime.QuadPart<last.ReadTime.QuadPart||
     info.IdleTime.QuadPart<last.IdleTime.QuadPart){
   last=info;seconds=idleSeconds=queuedSeconds=age=0;observed=0;
   current=previous={};directBytes=0;busy=false;pressure=slowSeconds=stalls=readHold=0;rate=0;return;
  }
  double elapsed=dt/ticks;
  U written=U(info.BytesWritten.QuadPart-last.BytesWritten.QuadPart);
  // 同步直写已经完成，不能把它再算作缓存回写。
  auto paid=min(written,directBytes);directBytes-=paid;
  pending-=min(pending,written-paid);
  auto reads=info.ReadCount-last.ReadCount;
  double read=reads?(info.ReadTime.QuadPart-last.ReadTime.QuadPart)/ticks/reads:0;
  age+=elapsed;
  if(age>=1){
   previous=age<2?current:ReadFloor{};
   current={};age-=static_cast<U>(age);
  }
  observeRead(elapsed,read);
  bool slow=read>readBudget();
  auto idle=min(info.IdleTime.QuadPart-last.IdleTime.QuadPart,dt)/ticks;
  // 写满时的排队时间不代表设备的正常读延迟，不能在旧基线过期后不断抬高判定门槛。
  if(read>0&&!slow&&(!fast||idle>=elapsed*0.25||read*6<=ssdMargin))current.record(read,reads);
  auto depth=depthLimit();
  bool queued=info.QueueDepth>=depth;
  busy=slow||queued;
  if(slow)slowSeconds+=elapsed;
  if(queued&&last.QueueDepth>=depth)queuedSeconds+=elapsed;
  observed+=written;seconds+=elapsed;
  idleSeconds+=idle;
  // 吞吐只在供给充分时下调，避免把缓存延后写回误判成磁盘持续降速。
  if(seconds>=period){
   bool saturated=idleSeconds<=seconds*0.25||queuedSeconds>=seconds*0.5;
   feedback(seconds,saturated,slowSeconds>0);slowSeconds=0;
   measured=observed/seconds;
   if(observed){
    // 冷启动只见到零星元数据时不锁定低速。空闲期由直写完成时间自然定速。
    if(!bandwidth||measured>bandwidth)bandwidth=measured;
    else if(saturated)bandwidth+=0.5*(measured-bandwidth);
    resize();
   }
   seconds=idleSeconds=queuedSeconds=0;observed=0;
  }
  rate=(busy||protectReads())?0.75*(measured?min(measured,bandwidth):bandwidth):1.2*bandwidth;
  last=info;
 }
 bool fits(DWORD bytes)const{return pending<=limit&&bytes<=limit-pending;}
};
struct ZipWaiter {
 Handle timer;
 using ArmFn=BOOL(WINAPI*)(HANDLE,const LARGE_INTEGER*,LONG,PTIMERAPCROUTINE,LPVOID,BOOL);
 ArmFn arm=nullptr;
 ZipWaiter(){
  auto k=GetModuleHandleW(L"kernel32.dll");
  using CreateFn=HANDLE(WINAPI*)(LPSECURITY_ATTRIBUTES,LPCWSTR,DWORD,DWORD);
  auto create=reinterpret_cast<CreateFn>(k?GetProcAddress(k,"CreateWaitableTimerExW"):nullptr);
  arm=reinterpret_cast<ArmFn>(k?GetProcAddress(k,"SetWaitableTimer"):nullptr);
  // 仅当前工作线程使用高分辨率等待定时器（标志 2），不修改系统全局时钟，旧系统自动回退到条件变量。
  if(create&&arm)timer.h=create(nullptr,nullptr,2,TIMER_MODIFY_STATE|SYNCHRONIZE);
 }
 template<class Wait> void sleep100ns(long long units,Wait wait){
  long long clamped=clamp(units,1ll,150000ll);
  if(timer.h&&arm){
   LARGE_INTEGER due{};due.QuadPart=-clamped;
   if(arm(timer,&due,0,nullptr,nullptr,FALSE)&&WaitForSingleObject(timer,30)==WAIT_OBJECT_0)return;
   timer.close();
  }
  wait(DWORD(max(1ll,(clamped+9999)/10000)));
 }
};
struct ZipWritePacer:ZipDiskModel {
 outputFiles::SpaceGuard* space=nullptr;
 static constexpr DWORD pageAlignment=4096;
 ZipWaiter waiter;
 Handle volume;
 bool remote=false;
 bool monitored()const{return remote||volume.h;}
 using Clock=chrono::steady_clock;
 Clock::time_point stamp=Clock::now(),sampled=stamp,memSample=stamp,retry{};
 double credit=chunk;
 // 只有写线程使用这一个页对齐缓冲区。解码线程永远不打开输出文件。
 struct FreePage{void operator()(unsigned char* p)const{VirtualFree(p,0,MEM_RELEASE);}};
 unique_ptr<unsigned char,FreePage> page;
 DWORD sector=0;
 // 512e 盘尾块只对齐逻辑扇区时可能引起读改写。只采用与卷相符、缓冲区能满足的物理对齐。
 void alignSector(const STORAGE_ACCESS_ALIGNMENT_DESCRIPTOR& info){
  auto physical=info.BytesPerPhysicalSector;
  if(sector&&info.BytesPerLogicalSector==sector&&!info.BytesOffsetForSectorAlignment&&
     physical>sector&&physical<=pageAlignment&&!(physical%sector)&&!(pageAlignment%physical))
   sector=physical;
 }
 bool sample(DISK_PERFORMANCE& info){
  if(remote){
   auto status=decodeIO::ask(decodeIO::Op::Sample);
   info=status.disk;return status.monitored;
  }
  DWORD got=0;
  return volume.h&&volume.h!=INVALID_HANDLE_VALUE&&
   DeviceIoControl(volume,IOCTL_DISK_PERFORMANCE,nullptr,0,&info,sizeof(info),&got,nullptr)&&got>=sizeof(info);
 }
 void start(const P& root){
  // 受限进程只接收当前输出卷的对齐与负载数据，不直接打开磁盘设备。
  if(decodeIO::channel){
   auto status=decodeIO::ask(decodeIO::Op::Disk);
   fast=status.fast;remote=status.monitored;last=status.disk;sector=status.sector;
   if(sector&&sector<=pageAlignment&&chunk%sector==0)
    page.reset(static_cast<unsigned char*>(VirtualAlloc(nullptr,chunk,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE)));
   memory(availablePhysicalMemory());
   sampled=memSample=stamp=Clock::now();return;
  }
  wchar_t path[MAX_PATH]{};
  if(volumeRoot(root,path)&&wcslen(path)==3&&path[1]==L':'){
   wchar_t device[]=LR"(\\.\C:)";device[4]=path[0];
   DWORD sectors,free,total;
   wchar_t type[32]{};
   if(GetDriveTypeW(path)==DRIVE_FIXED&&GetVolumeInformationW(path,nullptr,0,nullptr,nullptr,nullptr,type,32)&&
      !wcscmp(type,L"NTFS")&&GetDiskFreeSpaceW(path,&sectors,&sector,&free,&total)&&sector&&sector<=pageAlignment&&chunk%sector==0)
    page.reset(static_cast<unsigned char*>(VirtualAlloc(nullptr,chunk,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE)));
   volume.h=CreateFileW(device,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
  }
  if(!sample(last))volume.close();
  fast=volume.h&&zipFastSeek(root);
  if(fast&&page&&sector<pageAlignment){
   STORAGE_PROPERTY_QUERY query{};query.PropertyId=StorageAccessAlignmentProperty;
   STORAGE_ACCESS_ALIGNMENT_DESCRIPTOR info{};DWORD got=0;
   if(DeviceIoControl(volume,IOCTL_STORAGE_QUERY_PROPERTY,&query,sizeof(query),&info,sizeof(info),&got,nullptr)&&got>=sizeof(info))
    alignSector(info);
  }
  memory(availablePhysicalMemory());
  sampled=memSample=stamp=Clock::now();
 }
 void refresh(bool polling=false){
  auto now=Clock::now();
  if(now-memSample>=chrono::seconds(1)){memory(availablePhysicalMemory());memSample=now;}
  if(!monitored()||now<retry||(!polling&&now-sampled<chrono::milliseconds(16)))return;
  DISK_PERFORMANCE info{};
  if(sample(info)){adjust(info);sampled=now;retry={};}
  else{busy=false;pressure=slowSeconds=stalls=readHold=0;rate=0;retry=now+chrono::milliseconds(250);}
 }
 bool direct(DWORD size)const{
  // 固态盘上避免成批小文件集中回写。不满一页的文件仍尽量合并，机械盘沿用原门槛。
  return page&&size&&(size>=(fast?pageAlignment:chunk/2)||!fits(size));
 }
 // 单路直写已限制并发。按当前盘的服务时长调节块长，避免慢读后长时间消耗小块写入。
 DWORD block=chunk;
 // 单路机械盘流式输出。两块能在正常读延迟预算的三分之一内写完时，合并一次请求。
 static constexpr DWORD streamBlock=2*chunk;
 bool mergeStreamBlocks()const{
  return !fast&&monitored()&&retry==Clock::time_point{}&&!busy&&!pressure&&!stalls&&!last.QueueDepth&&
         serviceRate*readBudget()>=3*streamBlock;
 }
 double debt=0,serviceSeconds=0,serviceRate=0,recovery=0;
 U serviceBytes=0;
 Clock::time_point served{};
 void service(DWORD bytes,double spent){
  // 只统计同步 WriteFile 的实际服务时间，不能把主动退让算成设备变慢。
  serviceBytes+=bytes;serviceSeconds+=spent;
  if(serviceSeconds>=period){
   double speed=serviceBytes/serviceSeconds;
   // 长写占用的时间更长。按实际采样时长加权，避免随后几次缓存命中高估服务能力。
   serviceRate=serviceRate?serviceRate+(speed-serviceRate)*serviceSeconds/(3*period+serviceSeconds):speed;
   serviceSeconds=0;serviceBytes=0;
  }
  if(!fast||!sector||spent<=0)return;
  auto budget=readBudget();
  // 同步写返回时排队数可能已归零。单次耗时远超常态时，给后续读取留出调度机会。
  if(serviceRate>0){
   if(spent>budget&&spent>2*bytes/serviceRate)recovery=period;
   else recovery=max(0.,recovery-spent);
   if(recovery>0){
    // 按盘的实测速率分块，块长保持扇区对齐。正常写满一个采样周期再逐步恢复。
    auto room=serviceRate*budget/8;
    block=chunk;
    while(block>chunk/8&&block>room)block/=2;
    return;
   }
  }
  if(bytes<block)return;
  auto target=budget/2;
  if(pressure>0&&spent>target)block=max(chunk/4,block/2);
  else if(!pressure||spent<target/2)block=min(chunk,block*2);
 }
 double spacing(DWORD bytes,double spent,double gap){
  double load=max(busy||protectReads()?1.:pressure/2,stalls);
  if(!load)return debt=0;
  // 长写已经耗尽本块的时间，不再追加等待。短写只按实际耗时退让。
  double cost=serviceRate?bytes/serviceRate:min(spent,readBudget());
  double extra=min(cost,spent)*load/3-max(0.,spent-cost);
  // 连续慢读后即使一次写入很快返回，也按实测服务时间给读取留空档。恢复时逐步缩短。
  if(paceBursts()&&serviceRate)extra=min(readBudget(),cost)*(protectReads()?1./3:stalls/6)-max(0.,spent-cost);
  // 旧系统的定时器可能多睡一个时钟周期。只抵扣真实空档，不让一次慢写积累突发额度。
  debt=clamp(debt-gap,-0.015,0.015);
  debt=min(0.015,max(min(debt,0.),debt+extra));
  return debt;
 }
 template<class Wait> void yieldDisk(DWORD bytes,double spent,Wait wait){
  auto now=Clock::now();
  double gap=served==Clock::time_point{}?0.:max(0.,chrono::duration<double>(now-served).count()-spent);
  served=now;
  if(spacing(bytes,spent,gap)>=0.0005)waiter.sleep100ns(static_cast<long long>(debt*ticks),wait);
 }
 // 不支持直写的卷沿用缓存写入。缓存回写延迟时保留监测与背压。
 template<class Wait> void admit(DWORD n,Wait wait){
  check(n<=chunk,L"ZIP 写入块过大。");
  auto start=Clock::now();
  for(;;){
   wait(0);refresh();
   auto now=Clock::now();
   if(!monitored()||now<retry)return;
   if(!fits(n)){
    // 低负载下缓存可能长时间不回写。按时间窗分批探测，不能每块都等满整个窗口。
    if(!busy&&!pressure&&!stalls&&last.QueueDepth<=1&&now-start>=chrono::duration<double>(period)){
     pending=min(pending,limit)-min({pending,limit,max<U>(n,limit/20)});
     pending+=n;return;
    }
    if(now-start<chrono::milliseconds(2500)){wait(8);continue;}
    // 窗口耗尽且长时间没有可用计数时，仅放行一个探测块。
    pending+=n;return;
   }
   if(rate&&(busy||protectReads()||stalls>0||pending>limit/2)){
    auto allowed=stalls>0?min(rate,bandwidth/(1+stalls)):rate;
    double elapsed=chrono::duration<double>(now-stamp).count();
    credit=min(double(chunk)*2,credit+elapsed*allowed);
    stamp=now;
    if(credit<n&&now-start<chrono::milliseconds(2500)){
     waiter.sleep100ns(static_cast<long long>(min(0.015,(n-credit)/allowed)*ticks),wait);
     continue;
    }
    credit=max(0.,credit-n);
   }
   pending+=n;return;
  }
 }
};
// 解码前预留空间，计入正在解码、排队和写入的输出缓冲。超出预算的单项独占通道，
// 解码校验后直接交给写线程，不再复制一份。超过缓冲上限的文件另走流式路径。
struct ZipWriteQueue {
 U limit=clamp<U>(availablePhysicalMemory()/16,ZipWritePacer::chunk,ZipReader::bufferLimit);
 static constexpr size_t slots=256;
 struct Job {
  const Entry* entry=nullptr;
  unique_ptr<unsigned char[]> bytes;
  size_t shift=0;
  bool compact=false;
  const unsigned char* data()const{return bytes.get()+shift;}
 };
 SRWLOCK guard=SRWLOCK_INIT;
 CONDITION_VARIABLE ready=CONDITION_VARIABLE_INIT,room=CONDITION_VARIABLE_INIT,stop=CONDITION_VARIABLE_INIT;
 deque<Job> jobs;
 size_t next=0,active=0;
 U reserved=0;
 exception_ptr error;
 atomic_bool failed=false;
 void lock(){AcquireSRWLockExclusive(&guard);}
 void unlock(){ReleaseSRWLockExclusive(&guard);}
 void wait(CONDITION_VARIABLE& cv,DWORD ms=INFINITE){
  if(!SleepConditionVariableSRW(&cv,&guard,ms,0))check(GetLastError()==ERROR_TIMEOUT,L"等待 ZIP 任务失败。");
 }
 void fail(exception_ptr cause){
  lock_guard hold(*this);
  if(!error)error=cause;
  failed=true;
  WakeAllConditionVariable(&ready);WakeAllConditionVariable(&room);WakeAllConditionVariable(&stop);
 }
 void checkRun(DWORD delay=0){
  if(delay||pausedTask||failed){
   lock_guard hold(*this);
   if(delay&&!error&&!cancelTask)wait(stop,delay);
   while(pausedTask&&!error&&!cancelTask)wait(stop,40);
   if(error)rethrow_exception(error);
  }
  check(!cancelTask,L"操作已取消");
 }
 bool fits(U size)const{
  return active<slots&&(!active||(size<=limit&&reserved<=limit-size));
 }
 bool direct=false;
 size_t alignment(const Entry& e)const{return direct&&e.size>=ZipWritePacer::chunk/2?ZipWritePacer::pageAlignment:1;}
 U cost(const Entry& e)const{return e.size+(e.method==L"Deflate"?e.packed:0)+alignment(e)-1;}
 // 大输入在解码后立即释放，队列只为仍持有的输出保留空间。小输入由解码线程复用。
 U returnedInput(const Entry& e)const{return e.method==L"Deflate"&&e.packed>=(1u<<20)?e.packed:0;}
 // 128 KiB 输入、512 KiB 输出和 32 KiB 回溯窗口共用这笔预留，不另存整份压缩输入。
 static constexpr U scratch=1u<<20;
 Job claim(const vector<const Entry*>& todo){
  lock_guard hold(*this);
  while(!error&&next<todo.size()){
   auto e=todo[next];auto bytes=cost(*e);
   bool compact=!fits(bytes);
   if(compact){
    if(returnedInput(*e)<=scratch||!fits(bytes-e->packed+scratch)){wait(room);continue;}
    bytes=bytes-e->packed+scratch;
   }
   ++next;++active;reserved+=bytes;
   return {e,{},0,compact};
  }
  return {};
 }
 void submit(Job job){
  lock_guard hold(*this);
  if(error)return;
  auto freed=job.compact?scratch:returnedInput(*job.entry);
  jobs.push_back(std::move(job));WakeConditionVariable(&ready);
  if(freed){reserved-=freed;WakeAllConditionVariable(&room);}
 }
 Job take(){
  lock_guard hold(*this);
  while(jobs.empty()&&!error)wait(ready);
  if(error)rethrow_exception(error);
  auto job=std::move(jobs.front());jobs.pop_front();return job;
 }
 void release(const Entry& e){
  lock_guard hold(*this);
  reserved-=cost(e)-returnedInput(e);--active;WakeAllConditionVariable(&room);
 }
};
// 只配对结束本线程成功开启的后台模式。写入失败或取消时也要恢复原优先级。
struct ZipDiskPriority {
 bool active=false;
 void update(bool defer){
  if(active==defer)return;
  auto mode=defer?THREAD_MODE_BACKGROUND_BEGIN:THREAD_MODE_BACKGROUND_END;
  if(SetThreadPriority(GetCurrentThread(),mode))active=defer;
 }
 ~ZipDiskPriority(){update(false);}
};
// 可用于完整的小条目或流式大文件。只有最后一块允许补零并截回精确长度。
inline void writeZipBlock(ZipWriteQueue& queue,ZipWritePacer& pacer,HANDLE dest,const unsigned char* data,
                          DWORD bytes,bool direct,U totalSize,bool stream=false,bool allocated=false){
  auto roundUp=[&](DWORD n){return ((n+pacer.sector-1)/pacer.sector)*pacer.sector;};
  ZipDiskPriority priority;
  for(DWORD offset=0;offset<bytes;){
   queue.checkRun();
   DWORD n=min(direct?pacer.block:ZipWritePacer::chunk,bytes-offset),written=0;
   auto wait=[&](DWORD ms){queue.checkRun(ms);};
   if(direct){
    pacer.refresh();
    priority.update(pacer.deferWrites());
    // 只有页对齐的完整块能合并。尾部和未对齐地址仍用原来的 512 KiB 中转页。
    if(stream&&bytes-offset>=pacer.streamBlock&&
       reinterpret_cast<uintptr_t>(data+offset)%pacer.pageAlignment==0&&pacer.mergeStreamBlocks())
     n=pacer.streamBlock;
    // 尾块填零到扇区边界，写完后恢复 ZIP 的精确长度。
    DWORD count=roundUp(n);
    if(pacer.space)pacer.space->admit(count,allocated);
    // 同步写入期间队列仍持有原缓冲，只有尾块补零或地址未对齐时才中转。
    auto source=data+offset;
    if(count!=n||reinterpret_cast<uintptr_t>(source)%ZipWritePacer::pageAlignment){
     memcpy(pacer.page.get(),source,n);
     memset(pacer.page.get()+n,0,count-n);
     source=pacer.page.get();
    }
    auto start=ZipWritePacer::Clock::now();
    check(WriteFile(dest,source,count,&written,nullptr)&&written==count,L"文件写入失败，请检查磁盘空间。");
    pacer.directBytes+=count;
    double elapsed=chrono::duration<double>(ZipWritePacer::Clock::now()-start).count();
    pacer.service(count,elapsed);
    if(elapsed>pacer.readBudget())pacer.refresh();
    // 系统已接管让行时，不叠加定时等待。队列刚清空但仍有连续慢读时保留短暂退让。
    if(priority.active||(pacer.fast&&!pacer.last.QueueDepth&&!pacer.protectReads()&&!pacer.paceBursts())){pacer.served={};pacer.debt=0;}
    else pacer.yieldDisk(count,elapsed,wait);
   }else{
    pacer.admit(n,wait);
    if(pacer.space)pacer.space->admit(n,allocated);
    check(WriteFile(dest,data+offset,n,&written,nullptr)&&written==n,L"文件写入失败，请检查磁盘空间。");
   }
   offset+=n;doneBytes+=n;
  }
  if(direct&&totalSize&&totalSize%pacer.sector){
   FILE_END_OF_FILE_INFO end{};end.EndOfFile.QuadPart=totalSize;
   check(SetFileInformationByHandle(dest,FileEndOfFileInfo,&end,sizeof(end)),L"无法设置解压文件长度。");
  }
}
void writeBulkZip(ZipWriteQueue& queue,ZipWritePacer& pacer,const P& path,const ZipWriteQueue::Job& job){
 const auto& e=*job.entry;
 pacer.refresh();
 bool direct=pacer.direct(DWORD(e.size)),allocated=false;
 if(pacer.space)pacer.space->admit(e.size);
 auto create=[&](DWORD access){return decodeIO::output(&e,path,access,FILE_FLAG_SEQUENTIAL_SCAN|(direct?FILE_FLAG_NO_BUFFERING:0));};
 Handle dest(create(GENERIC_WRITE|DELETE));
 if(dest.h==INVALID_HANDLE_VALUE&&direct&&(GetLastError()==ERROR_INVALID_PARAMETER||GetLastError()==ERROR_NOT_SUPPORTED)){
  direct=false;dest.h=create(GENERIC_WRITE|DELETE);
 }
 bool discard=true;
 if(dest.h==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_ACCESS_DENIED){
  discard=false;dest.h=create(GENERIC_WRITE);
 }
 if(dest.h==INVALID_HANDLE_VALUE)throw S(L"无法新建文件，可能有重名或权限限制。\n")+e.name;
 try{
  FILE_IO_PRIORITY_HINT_INFO hint{IoPriorityHintLow};
  SetFileInformationByHandle(dest,FileIoPriorityHintInfo,&hint,sizeof(hint));
  auto roundUp=[&](DWORD n){return ((n+pacer.sector-1)/pacer.sector)*pacer.sector;};
  if(e.size>=(256u<<10)){
   // 只预留空间，不修改有效长度。文件系统不支持时由 WriteFile 正常扩展。
   FILE_ALLOCATION_INFO allocation{};allocation.AllocationSize.QuadPart=direct?roundUp(DWORD(e.size)):e.size;
   allocated=SetFileInformationByHandle(dest,FileAllocationInfo,&allocation,sizeof(allocation));
  }
  writeZipBlock(queue,pacer,dest,job.data(),DWORD(e.size),direct,e.size,false,allocated);
  setZipStamp(dest,e);
 }catch(...){
  if(discard){
   FILE_DISPOSITION_INFO remove{TRUE};
   SetFileInformationByHandle(dest,FileDispositionInfo,&remove,sizeof(remove));
  }
  throw;
 }
}
void bulkExtract(const P& file,const vector<const Entry*>& todo,const archiveNames::Destinations& paths,unsigned count,outputFiles::SpaceGuard* space=nullptr){
 ZipWriteQueue queue;
 auto decode=[&]{
  try{
   ZipBackground priority(true);
   ZipReader reader(file);
   FILE_IO_PRIORITY_HINT_INFO hint{IoPriorityHintLow};
   SetFileInformationByHandle(reader.f,FileIoPriorityHintInfo,&hint,sizeof(hint));
   for(;;){
    auto job=queue.claim(todo);
    auto e=job.entry;if(!e)break;
    queue.checkRun();
    // 避免把上个 Deflate 文件的大输入缓冲当作小 Store 文件长期留在队列。
    if(reader.ic>e->packed+1&&e->method==L"Store"){reader.in.reset();reader.ic=0;}
    bool shareInput=queue.cost(*e)>queue.limit&&e->packed>=min<U>(1u<<20,queue.limit/2);
    auto data=job.compact?reader.readCompact(*e,queue.alignment(*e),[&]{queue.checkRun();}):
                           reader.read(*e,nullptr,shareInput,queue.alignment(*e));
    // Store 直接移交输入，Deflate 只移交完成 CRC 校验的输出。
    bool stored=e->method==L"Store";
    auto& bytes=stored?reader.in:reader.out;
    job.shift=data-bytes.get();
    if(stored)reader.ic=0;
    else{
     reader.oc=0;
     if(reader.ic>(1u<<20)){reader.in.reset();reader.ic=0;}
    }
    job.bytes=std::move(bytes);queue.submit(std::move(job));
   }
  }catch(...){queue.fail(current_exception());}
 };
 ZipWritePacer pacer;
 vector<jthread> pool;
 try{
  // 当前任务线程专职顺序写盘。启动部分线程后若创建失败，也要先唤醒再 join。
  ZipBackground priority(true);
  pacer.space=space;pacer.start(paths.root);
  queue.direct=bool(pacer.page);
  for(unsigned i=0;i<count;++i)pool.emplace_back(decode);
  for(size_t i=0;i<todo.size();++i){
   auto job=queue.take();
   queue.checkRun();
   writeBulkZip(queue,pacer,paths.path(*job.entry),job);
   job.bytes.reset();queue.release(*job.entry);
  }
 }catch(...){queue.fail(current_exception());}
 pool.clear();
 if(queue.error)rethrow_exception(queue.error);
}
