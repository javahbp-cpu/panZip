#pragma once
namespace sevenWin {
namespace sz=fengzip::seven;
Archive inspect(const P& path,BrowsePage* page){
 Archive a;a.file=path;tie(a.diskSize,a.modified)=decodeIO::info(path);
 decodeIO::Stream in(path);
 check(bool(in),L"无法读取 7Z 文件。");
 a.seven=make_shared<sz::Archive>(sz::inspect(in,{},checkpoint));
 a.bytes=a.seven->total;a.files.reserve(a.seven->files.size());
 for(const auto& file:a.seven->files){
  checkpoint();
  Entry e;e.name.assign(file.name.begin(),file.name.end());
  replace(e.name.begin(),e.name.end(),L'/',L'\\');
  check(safePath(e.name),L"7Z 内含不安全的路径。");
  e.dir=file.directory;e.size=file.size;e.packed=file.packed;
  e.hasCrc=file.crc.has_value();e.crc=file.crc.value_or(0);
  e.method=file.codec==sz::Lzma2?L"LZMA2":file.codec==sz::Lzma?L"LZMA":file.codec==sz::Bcj2?L"BCJ2":L"Copy";
  if(file.mtime){
   FILETIME ft{DWORD(file.mtime),DWORD(file.mtime>>32)},local;SYSTEMTIME time{};
   if(FileTimeToLocalFileTime(&ft,&local)&&FileTimeToSystemTime(&local,&time)){
    wchar_t text[40];
    swprintf(text,40,L"%04u-%02u-%02u %02u:%02u:%02u",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond);
    e.stamp=text;
   }
  }
  a.files.push_back(std::move(e));
  if(page&&a.seven->files.size()>BrowsePage::rows)page->offer(a);
 }
 archiveNames::inspect(a,true,L"7Z 内含重复的路径。");
 // 固实组的压缩大小属于整组，不能把组内后续文件显示成 0 B。
 for(auto& group:a.seven->folders)if(group.parts.size()>1)
  for(auto& part:group.parts)a.files.at(part.file).sharedPacked=true;
 return a;
}
} // namespace sevenWin
// 大包的解码线程各自持有文件，整块提交给同一个写盘调速器。锁只覆盖磁盘操作。
struct StreamDisk {
 mutex writer;
 ZipWriteQueue queue;
 ZipWritePacer pacer;
 explicit StreamDisk(const P& root){pacer.start(root);}
 bool direct(U n)const{
  // 机械盘只有一条写入流。大文件同步顺写，避免退出后仍有成批缓存占用磁头。
  return !pacer.fast&&pacer.page&&pacer.monitored()&&n>=ZipWritePacer::chunk/2&&n<=INT64_MAX-4096;
 }
 // Windows 延迟回写时，零星的元数据不能代表可持续写速，先按可用内存探测。
 U window()const{
  // 缓存成批回写会短时排队。先让出一次读请求的时间，避免每次都停下来排空四分之一窗口。
  if(pacer.busy){
   U reserve=pacer.limit/4;
   if(!pacer.pressure&&!pacer.stalls&&!pacer.slowSeconds)
    reserve=U(min(double(reserve),pacer.bandwidth*pacer.readBudget()));
   return max<U>(pacer.chunk,pacer.limit-reserve);
  }
  if(pacer.pressure||pacer.stalls||pacer.bandwidth*pacer.period>=pacer.chunk)
   return pacer.limit;
  return pacer.memoryCap;
 }
 void admit(DWORD count){
  auto wait=[&](DWORD ms){queue.checkRun(ms);};
  auto start=ZipWritePacer::Clock::now();
  for(;;){
   queue.checkRun();pacer.refresh();
   auto now=ZipWritePacer::Clock::now();
   if(!pacer.monitored()||now<pacer.retry)return;
   // 读请求受影响或队列持续不退时，回到 ZIP 调速器按实测盘速退让。
   if(pacer.pressure||pacer.stalls||now-start>=chrono::duration<double>(pacer.period))
    return pacer.admit(count,wait);
   auto limit=window();
   if(pacer.pending<=limit-count){pacer.pending+=count;return;}
   // 盘空闲且缓存仍未回写时，每个采样周期只放行一小批。
   if(!pacer.busy&&!pacer.last.QueueDepth&&now-start>=chrono::milliseconds(16)){
    pacer.pending=limit-max<U>(count,limit/20)+count;
    return;
   }
   pacer.waiter.sleep100ns(20000,wait);
   pacer.refresh(true);
  }
 }
 void write(HANDLE dest,const unsigned char* data,size_t n){
  lock_guard hold(writer);
  while(n){
   DWORD count=DWORD(min<size_t>(n,ZipWritePacer::chunk)),written=0;
   admit(count);
   check(WriteFile(dest,data,count,&written,nullptr)&&written==count,L"文件写入失败，请检查磁盘空间。");
   data+=count;n-=count;doneBytes+=count;
  }
 }
};
// 每个解码线程只持有自己当前文件的句柄，目录和空文件在分发前统一创建。
struct StreamOutput {
 const Archive& a;
 const archiveNames::Destinations& paths;
 bool testing;
 string* preview=nullptr;
 StreamDisk* disk=nullptr;
 outputFiles::SpaceGuard* space=nullptr;
 Handle dest;size_t active=SIZE_MAX;
 bool direct=false,allocated=false;
 U offset=0;
 void close(){
  if(dest.h&&dest.h!=INVALID_HANDLE_VALUE){
   if(direct)check(offset==a.files[active].size,L"解压文件长度不符。");
   auto stamp=a.rar?a.rar->files[active].mtime:a.seven->files[active].mtime;
   FILETIME ft{DWORD(stamp),DWORD(stamp>>32)};
   if(stamp)SetFileTime(dest,nullptr,nullptr,&ft);
   dest.close();
  }
 }
 void open(size_t i){
  close();active=i;allocated=false;
  if(space)space->admit();
  U size=a.files[i].size;
  DWORD flags=size>=(1u<<20)?FILE_FLAG_SEQUENTIAL_SCAN:FILE_ATTRIBUTE_NORMAL;
  offset=0;direct=disk&&disk->direct(size);
  auto create=[&]{
   return decodeIO::output(&a.files[i],paths.path(a.files[i]),GENERIC_WRITE|FILE_WRITE_ATTRIBUTES,
                           flags|(direct?FILE_FLAG_NO_BUFFERING:0));
  };
  dest.h=create();
  if(dest.h==INVALID_HANDLE_VALUE&&direct&&(GetLastError()==ERROR_INVALID_PARAMETER||GetLastError()==ERROR_NOT_SUPPORTED)){
   direct=false;dest.h=create();
  }
  check(dest.h!=INVALID_HANDLE_VALUE,L"无法创建文件："+a.files[i].name);
  if(disk){
   FILE_IO_PRIORITY_HINT_INFO hint{IoPriorityHintLow};
   SetFileInformationByHandle(dest,FileIoPriorityHintInfo,&hint,sizeof(hint));
   if(size>=ZipWritePacer::chunk&&size<=INT64_MAX-4096){
    auto sector=disk->pacer.sector;
    FILE_ALLOCATION_INFO allocation{};
    allocation.AllocationSize.QuadPart=direct?((size+sector-1)/sector)*sector:size;
    if(space)space->admit(size);
    allocated=SetFileInformationByHandle(dest,FileAllocationInfo,&allocation,sizeof(allocation));
   }
  }
 }
 void operator()(size_t i,const unsigned char* data,size_t n){
  if(preview)preview->append(reinterpret_cast<const char*>(data),n);
  else if(!testing){
   if(active!=i||!dest.h)open(i);
   if(direct){
    // 机械盘按文件分块，只有最后一块可以补齐扇区并截回实际长度。
    auto size=a.files[i].size;
    check(n<=size-offset&&n<=ZipWritePacer::streamBlock&&(n==ZipWritePacer::streamBlock||n==size-offset),L"解压文件分块长度不符。");
    offset+=n;
    return writeZipBlock(disk->queue,disk->pacer,dest,data,DWORD(n),true,offset==size?size:0,true,allocated);
   }
   if(space)space->admit(n,allocated);
   if(disk)return disk->write(dest,data,n);
   DWORD count=0;
   check(WriteFile(dest,data,DWORD(n),&count,nullptr)&&count==n,L"无法写入解压文件，请检查剩余空间。");
  }
  if(!preview)doneBytes+=n;
 }
};

namespace sevenWin {
// 组间没有字典依赖。单个固实组由 splitResets 另行确认是否有独立片段。
unsigned groupWorkers(const sz::Archive& archive,const vector<bool>& selected,
                      vector<const sz::Folder*>& groups,U available,bool testing=false){
 sz::require(selected.size()==archive.files.size());
 groups.clear();
 U largest=0,total=0,longest=0;
 if(archive.folders.size()<2||archive.total<(4u<<20))return 1;
 for(auto& f:archive.folders){
  checkpoint();
  if(!sz::wanted(f,selected))continue;
  if(f.codec.id!=sz::Lzma2&&f.codec.id!=sz::Lzma)return 1;
  groups.push_back(&f);total+=f.raw;
  longest=max(longest,f.raw);
  // LZMA1 允许更大的字面量概率表，另给输入缓冲和过滤器留出空间。
  U bytes=min(f.raw,sz::dictionarySize(f.codec))+(f.codec.id==sz::Lzma?8u<<20:2u<<20);
  largest=max(largest,bytes);
 }
 // 只有一个大组、其余很小时，保留原先的解码和写盘流水线。
 auto count=streamWorkers(groups.size(),total,longest,largest,available,testing?8:4);
 // 等大小的组按轮数收紧并发。比如九组用三路和四路都要三轮，少开一路可省一份字典。
 if(count>1&&longest==total/groups.size()){
  auto rounds=(groups.size()+count-1)/count;
  count=unsigned((groups.size()+rounds-1)/rounds);
 }
 return count;
}
template<class Extract>
void parallelStreams(const Archive& a,const archiveNames::Destinations& paths,bool testing,size_t tasks,unsigned count,istream& first,StreamDisk* disk,outputFiles::SpaceGuard* space,Extract extract){
 atomic_size_t next=0;atomic_bool failed=false;exception_ptr error;
 auto run=[&](istream* input){
  try{
   decodeIO::Stream local;
   if(!input){local.open(a.file);check(bool(local),L"无法打开压缩包。");input=&local;}
   ZipBackground priority(disk!=nullptr);
   StreamOutput out{a,paths,testing,nullptr,disk,space};
   auto poll=[&]{
    while(pausedTask&&!cancelTask&&!failed)Sleep(40);
    check(!cancelTask,L"操作已取消");check(!failed,L"解码已停止。");
   };
   while(!failed){
    auto i=next++;if(i>=tasks)break;
    poll();
    extract(*input,i,out,poll);
    out.close();
   }
  }catch(...){
   if(!failed.exchange(true)){
    error=current_exception();
    if(disk)disk->queue.fail(error);
   }
  }
 };
 vector<jthread> pool;
 try{
  for(unsigned i=1;i<count;++i)pool.emplace_back(run,nullptr);
  run(&first);
 }catch(...){failed=true;if(disk)disk->queue.fail(current_exception());throw;}
 pool.clear();
 if(error)rethrow_exception(error);
}
void parallelGroups(const Archive& a,const archiveNames::Destinations& paths,bool testing,const vector<bool>& selected,
                    const vector<const sz::Folder*>& groups,unsigned count,istream& first,StreamDisk* disk=nullptr,outputFiles::SpaceGuard* space=nullptr){
 parallelStreams(a,paths,testing,groups.size(),count,first,disk,space,[&](istream& input,size_t i,StreamOutput& out,const auto& poll){
  sz::extractFolder(input,*a.seven,*groups[i],selected,ref(out),poll);
 });
}
} // namespace sevenWin

// 两种流式解码器共享文件创建、时间戳、选中提取及内存预览。
void streamExtract(const Archive& a,const vector<const Entry*>& entries,const P& root,bool testing,string* preview=nullptr,outputFiles::SpaceGuard* space=nullptr){
 decodeIO::Stream in(a.file);check(bool(in),L"无法打开压缩包。");
 vector<bool> selected(a.files.size());
 archiveNames::Destinations paths(root,a,entries,testing);
 U bytes=0;
 set<P> dirs;P lastDir;
 for(auto e:entries){
  checkpoint();selected[size_t(e-a.files.data())]=true;bytes+=e->size;
  if(!testing){
   P dir=paths.path(*e);if(!e->dir)dir=dir.parent_path();
   if(dir!=lastDir){dirs.insert(dir);lastDir=std::move(dir);}
  }
 }
 for(const auto& dir:dirs){checkpoint();if(space)space->admit();decodeIO::directories(dir);}
 bool bulk=bytes>=bulkZipBytes&&!preview;
 unique_ptr<StreamDisk> disk;
 if(bulk&&!testing){disk=make_unique<StreamDisk>(root);disk->pacer.space=space;}
 bool parallel=!preview&&entries.size()>1&&(!bulk||((!disk||disk->pacer.fast)&&zipFastSeek(a.file)));
 ZipBackground priority{bool(disk)};
 StreamOutput out{a,paths,testing,preview,disk.get(),space};
 workers=1;
 if(!testing)for(auto e:entries)if(!e->dir&&!e->size){checkpoint();out.open(size_t(e-a.files.data()));out.close();}
 // 固实 RAR 共享同一本字典。解压单组 7Z 大包时也只保留一份字典，写入上一块时继续解码下一块。
 bool serialRar=disk&&a.rar&&requestedThreads!=1&&
  (entries.size()==1||any_of(a.rar->files.begin(),a.rar->files.end(),[](const auto& f){return f.solid;}));
 bool singleGroup=a.seven&&a.seven->folders.size()==1;
 if(disk&&(!disk->pacer.fast||serialRar||singleGroup)){
  // 同一时间只推进一个解码流。按文件切分后，由单个后台线程按顺序写盘。
  // 暂停期间任一端失败，都要唤醒另一端再等待线程退出。
  auto poll=[&]{disk->queue.checkRun();};
  streamFilePipeline<ZipWritePacer::streamBlock>([&](const auto& send){
   if(a.rar)rarWin::extract(in,a,selected,send,poll);
   else fengzip::seven::extract(in,*a.seven,selected,send,poll);
  },ref(out),true,poll,[&](exception_ptr e){disk->queue.fail(e);});
 }else if(a.rar){
  if(parallel){
   auto groups=rarWin::groups(*a.rar,selected,availablePhysicalMemory());
   if(groups.size()>1){
    workers=unsigned(groups.size());
    return sevenWin::parallelStreams(a,paths,testing,groups.size(),unsigned(groups.size()),in,disk.get(),space,
     [&](istream& input,size_t i,StreamOutput& sink,const auto& poll){
      rarWin::extract(input,a,groups[i],ref(sink),poll);
     });
   }
  }
  rarWin::extract(in,a,selected,ref(out));
 }else{
  vector<const sevenWin::sz::Folder*> groups;
  vector<sevenWin::sz::Folder> segments;
  auto available=availablePhysicalMemory();
  unsigned count=parallel?sevenWin::groupWorkers(*a.seven,selected,groups,available,testing):1;
  if(parallel&&singleGroup&&a.seven->folders.front().codec.id==sevenWin::sz::Lzma2&&
     entries.size()==a.files.size()&&bytes>=(64u<<20)&&
     (bulk||zipFastSeek(a.file))){
   auto& f=a.seven->folders.front();
   U memory=min(f.raw,sevenWin::sz::dictionarySize(f.codec))+(2u<<20);
   auto lanes=decoderCount(f.parts.size(),memory,available,testing?4:2);
   segments=sevenWin::sz::splitResets(in,f,lanes,checkpoint);
   if(segments.size()>1){
    for(auto& segment:segments)groups.push_back(&segment);
    count=unsigned(segments.size());
   }
  }
  if(count>1){
   workers=count;
   return sevenWin::parallelGroups(a,paths,testing,selected,groups,count,in,disk.get(),space);
  }
  sevenWin::sz::Pipeline pipeline;
  if(!preview&&!testing)pipeline=[&](const auto& produce,const auto& consume){
   streamPipeline<256u<<10>(produce,consume,bool(disk));
  };
  fengzip::seven::extract(in,*a.seven,selected,ref(out),checkpoint,pipeline);
 }
 out.close();
}
