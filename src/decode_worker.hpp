#pragma once
namespace decodeJob {
// 工作进程只解压到主进程已创建的暂存区。目标命名、覆盖确认、来源标记和发布仍由主进程负责。
struct Choice{U index,prefix,size;DWORD crc,name;};
inline DWORD nameCheck(const Entry& entry){
 return libdeflate_crc32(entry.dir,entry.name.data(),entry.name.size()*sizeof(wchar_t));
}
// TAR 的目录本身就需要一次完整解码。传递已审核的目录，避免子进程多解一次整包。
struct TarEntry{U size;DWORD crc;unsigned length;};
struct Request{
 static constexpr DWORD version=0x34002;
 DWORD magic=version;
 unsigned threads=0;
 int cp=0;
 bool test=false,resume=false,cache=false,tar=false;
 bool nameClashes=false,folderClashes=false;
 U chars=0;
 U size=0,count=0,files=0;
 long long modified=0;
 wchar_t file[32768]{},root[32768]{},password[513]{},error[1024]{};
 atomic_bool stop=false,pause=false,success=false;
 atomic<U> done=0,used=0;
 atomic_int running=0;
 Choice* choices(){return reinterpret_cast<Choice*>(this+1);}
 TarEntry* directory(){return reinterpret_cast<TarEntry*>(choices()+count);}
 wchar_t* names(){return reinterpret_cast<wchar_t*>(directory()+files);}
 static U bytes(U count,U entries,U chars){
  return sizeof(Request)+count*sizeof(Choice)+entries*sizeof(TarEntry)+chars*sizeof(wchar_t);
 }
};
static_assert(atomic<U>::is_always_lock_free&&atomic_bool::is_always_lock_free&&atomic_int::is_always_lock_free);
constexpr auto invalid=L"解码任务无效或压缩包已发生变化。";
struct View{
 Request* r;
 View(HANDLE map,size_t bytes):r(static_cast<Request*>(MapViewOfFile(map,FILE_MAP_ALL_ACCESS,0,0,bytes))){
  check(r!=nullptr,L"无法分配解码任务缓冲区。");
 }
 ~View(){SecureZeroMemory(r->password,sizeof(r->password));UnmapViewOfFile(r);}
};
template<size_t N> void copyText(wchar_t (&to)[N],const S& from){
 check(from.size()<N,invalid);copy(from.begin(),from.end(),to);to[from.size()]=0;
}
inline void decode(const Archive& a,const vector<const Entry*>& list,const P& root,bool test,
                   ZipPartial* partial,outputFiles::SpaceGuard* space){
 if(a.rar||a.seven)streamExtract(a,list,root,test,nullptr,space);
 else if(a.fast||zipSelection::indexed(a,list)){
  check(!partial||a.fast,invalid);
  fastExtract(a,list,root,test,partial,space);
 }
 else if(a.tar)tarStream::extract(a,list,root,test,nullptr,{},space);
 else if(a.native)nativeRead::extract(a,list,root,test,space);
 else throw S(invalid);
}
inline void execute(Request& r){
 check(r.threads<=fengzip::maxThreads&&!r.file[32767]&&!r.root[32767]&&!r.password[512],invalid);
 requestedThreads=r.threads;
 P file=r.file,root=r.root;
 check(file.is_absolute()&&(r.test||root.is_absolute()),invalid);
 Key key;
 if(*r.password){
  key=make_shared<Secret>();key->value=r.password;
  SecureZeroMemory(r.password,sizeof(r.password));
 }
 Archive a;
 if(r.cache||r.tar){
  a.file=file;a.diskSize=fs::file_size(file);a.modified=fs::last_write_time(file);a.cp=r.cp;
  check(a.diskSize==r.size&&a.modified.time_since_epoch().count()==r.modified,invalid);
  if(r.cache){
   auto ext=lower(file.extension().native());
   check(!r.test&&!r.tar&&(ext==L".br"||ext==L".lz4"),invalid);
   ifstream in(file,ios::binary);check(bool(in),invalid);
   nativeRead::Sink sink(a,root);nativeRead::readStream(a,in,ext==L".br",sink);
   return;
  }
  a.tar=true;a.nameClashes=r.nameClashes;a.folderClashes=r.folderClashes;
  a.files.reserve(r.files);
  U pos=0;
  for(U i=0;i<r.files;++i){
   checkpoint();auto item=r.directory()[i];
   auto length=item.length>>1;
   check(length<=30000&&length<=r.chars-pos&&item.size<=INT64_MAX-a.bytes,invalid);
   auto& e=a.files.emplace_back();e.name.assign(r.names()+pos,length);
   check(safePath(e.name),invalid);
   e.size=item.size;e.crc=item.crc;e.dir=item.length&1;
   pos+=length;a.bytes+=e.size;
  }
  check(pos==r.chars,invalid);
 }else a=inspect(file,r.cp,key);
 check(a.diskSize==r.size&&a.modified.time_since_epoch().count()==r.modified&&a.files.size()==r.files&&
       !a.locked&&(!r.resume||a.fast),invalid);
 vector<const Entry*> list;list.reserve(r.count);
 ZipPartial partial;partial.reused=&r.used;
 for(U i=0;i<r.count;++i){
  auto [index,prefix,size,crc,name]=r.choices()[i];
  check(index<a.files.size(),invalid);
  auto e=&a.files[index];
  check(e->size==size&&e->crc==crc&&nameCheck(*e)==name,invalid);
  list.push_back(e);
  if(prefix){
   check(r.resume&&prefix<e->size&&!e->dir,invalid);
   partial.sizes.emplace(e,prefix);
  }
 }
 outputFiles::SpaceGuard disk;
 if(!r.test)disk.start(root);
 decode(a,list,root,r.test,r.resume?&partial:nullptr,r.test?nullptr:&disk);
 if(!r.test)disk.admit(0,false,true);
}
inline int child(const vector<S>& args,const function<S()>& describe){
 if(args.size()!=3)return 2;
 auto bytes=stoull(args[2]);
 if(bytes<sizeof(Request)||bytes>Request::bytes(fengzip::zipEntries,fengzip::zipEntries,32u<<20))return 2;
 Handle mapping(reinterpret_cast<HANDLE>(uintptr_t(stoull(args[1]))));
 DWORD flags=0;BOOL assigned=FALSE;
 if(!GetHandleInformation(mapping,&flags)||!(flags&HANDLE_FLAG_INHERIT)||
    !IsProcessInJob(GetCurrentProcess(),nullptr,&assigned)||!assigned)return 2;
 SetHandleInformation(mapping,HANDLE_FLAG_INHERIT,0);
 View view(mapping,bytes);auto& r=*view.r;
 if(r.magic!=Request::version||r.count>fengzip::zipEntries||r.files>fengzip::zipEntries||
    r.chars>(32u<<20)||bytes!=Request::bytes(r.count,r.tar?r.files:0,r.chars))return 2;
 worker=true;
 SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX);
 try{
  // 不让 IPC 等待留在每个解码块的热路径上。
  Handle finish(CreateEventW(nullptr,TRUE,FALSE,nullptr));check(finish.h,invalid);
  jthread updates([&](stop_token stop){
   while(!stop.stop_requested()){
    cancelTask=r.stop.load();pausedTask=r.pause.load();
    r.done=doneBytes.load();r.running=workers.load();
    if(WaitForSingleObject(finish,20)!=WAIT_TIMEOUT)break;
   }
  });
  execute(r);
  SetEvent(finish);updates.join();
  r.done=doneBytes.load();r.running=workers.load();r.success=true;return 0;
 }catch(...){copyText(r.error,describe().substr(0,1023));return 1;}
}
inline void launch(HANDLE map,size_t bytes,PROCESS_INFORMATION& pi,HANDLE marker){
 // 主程序被强制结束时，子进程也持有续解锁，防止另一窗口提前接管目录。
 Handle lease;
 if(marker)check(DuplicateHandle(GetCurrentProcess(),marker,GetCurrentProcess(),&lease.h,SYNCHRONIZE,TRUE,0),invalid);
 HANDLE handles[]={map,lease.h};
 STARTUPINFOEXW si{};si.StartupInfo.cb=sizeof(si);
 SIZE_T n=0;InitializeProcThreadAttributeList(nullptr,1,0,&n);
 vector<unsigned char> storage(n);
 si.lpAttributeList=reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
 auto cmd=quote(executable.native())+L" --decode-worker "+to_wstring(uintptr_t(map))+L" "+to_wstring(bytes);
 check(InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&n),invalid);
 bool ok=UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,handles,
                             marker?sizeof(handles):sizeof(map),nullptr,nullptr)&&
  CreateProcessW(executable.c_str(),cmd.data(),nullptr,nullptr,TRUE,
                 EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|CREATE_SUSPENDED,nullptr,home.c_str(),&si.StartupInfo,&pi);
 DeleteProcThreadAttributeList(si.lpAttributeList);
 check(ok,L"无法启动独立解码进程，请检查程序权限。");
}
inline void run(const Archive& a,const vector<const Entry*>& list,const P& root,bool test,
                ZipPartial* partial,outputFiles::SpaceGuard* space,bool cache=false){
 if(!enabled||worker||(a.inner&&!cache))return decode(a,list,root,test,partial,space);
 checkpoint();
 check(list.size()<=fengzip::zipEntries,invalid);
 // 在子进程重新打开源包前保持只读锁。密码和选择清单只进入匿名共享内存。
 Handle source(CreateFileW(a.file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
 check(source.h!=INVALID_HANDLE_VALUE,invalid);
 U chars=0;
 if(a.tar)for(auto& e:a.files)chars+=e.name.size();
 check(chars<=(32u<<20)&&a.files.size()<=fengzip::zipEntries,invalid);
 auto bytes=Request::bytes(list.size(),a.tar?a.files.size():0,chars);
 Handle mapping(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,DWORD(bytes),nullptr));
 check(mapping.h,L"无法创建解码任务。");
 View view(mapping,bytes);
 auto& r=*new(view.r) Request{};
 copyText(r.file,fs::absolute(a.file).native());
 if(!test)copyText(r.root,fs::absolute(root).native());
 if(a.key)copyText(r.password,a.key->value);
 r.threads=requestedThreads;r.cp=a.cp;r.size=a.diskSize;r.modified=a.modified.time_since_epoch().count();
 r.count=list.size();r.files=a.files.size();r.test=test;r.resume=partial!=nullptr;
 r.tar=a.tar;r.chars=chars;r.cache=cache;
 if(a.tar){
  // 保留父进程对完整目录的判断。工作进程按原名校验输入，只对选中的输出重新编号。
  r.nameClashes=a.nameClashes;r.folderClashes=a.folderClashes;
  auto names=r.names();
  for(size_t i=0;i<a.files.size();++i){
   checkpoint();auto& e=a.files[i];
   r.directory()[i]={e.size,e.crc,unsigned(e.name.size()*2+e.dir)};
   names=copy(e.name.begin(),e.name.end(),names);
  }
 }
 for(size_t i=0;i<list.size();++i){
  auto e=list[i];
  if(i%1024==0)checkpoint();
  r.choices()[i]={U(e-a.files.data()),partial&&partial->sizes.contains(e)?partial->sizes.at(e):0,e->size,e->crc,nameCheck(*e)};
 }
 Group group;group.acquire();PROCESS_INFORMATION pi{};
 {
  lock_guard lock(inheritance);
  check(SetHandleInformation(mapping,HANDLE_FLAG_INHERIT,HANDLE_FLAG_INHERIT),invalid);
  launch(mapping,bytes,pi,partial?partial->marker:nullptr);SetHandleInformation(mapping,HANDLE_FLAG_INHERIT,0);
 }
 Handle process(pi.hProcess),thread(pi.hThread);
 group.start(process,thread);
 U initial=doneBytes.load(),reused=partial&&partial->reused?partial->reused->load():0;
 auto report=[&]{
  doneBytes=initial+r.done.load();workers=r.running.load();
  if(partial&&partial->reused)*partial->reused=reused+r.used.load();
 };
 unsigned stopping=0;
 for(;;){
  auto status=WaitForSingleObject(process,20);
  if(status==WAIT_OBJECT_0)break;
  check(status==WAIT_TIMEOUT,L"无法读取解码进度。");
  r.pause=pausedTask.load();r.stop=cancelTask.load();
  if(!r.pause)report();
  if(r.stop&&++stopping>=150){TerminateProcess(process,255);WaitForSingleObject(process,INFINITE);break;}
 }
 report();checkpoint();
 DWORD rc=1;
 if(!GetExitCodeProcess(process,&rc)||rc||!r.success){
  r.error[1023]=0;
  throw S(*r.error?r.error:L"解码进程意外停止，可能内存不足。请关闭其他任务后重试。");
 }
}
}
inline void nativeRead::cacheStream(Archive& a,bool br){
 a.inner=make_shared<Stage>(fs::temp_directory_path(),0,true);
 decodeJob::run(a,{},a.inner->path,false,nullptr,nullptr,true);
 a.tarFile=a.inner->path/L"stream.bin";a.bytes=fs::file_size(a.tarFile);
 check(a.bytes<=maxDecodedBytes,L"解码缓存超过限制。");
 streamInfo(a,br);
}
