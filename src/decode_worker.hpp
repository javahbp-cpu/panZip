#pragma once
#include "decode_content.hpp"
#include "content_hashes.hpp"
#include "thumbnail_pixels.hpp"
#include "decode_broker.hpp"
namespace decodeJob {
// 工作进程只解压到主进程已创建的暂存区。目标命名、覆盖确认、来源标记和发布仍由主进程负责。
struct Choice{U index,prefix,size;DWORD crc,name;};
inline DWORD nameCheck(const Entry& entry){
 return libdeflate_crc32(entry.dir,entry.name.data(),entry.name.size()*sizeof(wchar_t));
}
// TAR 的目录本身就需要一次完整解码。传递已审核的目录，避免子进程多解一次整包。
struct TarEntry{U size;DWORD crc;unsigned length;};
struct Request{
 static constexpr DWORD version=0x38001;
 DWORD magic=version;
 unsigned threads=0,volumes=1;
 decodeIO::Call io;
 int cp=0;
 Mode mode=Mode::Extract;
 DWORD payload=0;
 bool test=false,resume=false,tar=false;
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
 // 非 TAR 任务没有附带目录。载荷偏移必须和 bytes() 中的实际条目数一致。
 wchar_t* names(){return reinterpret_cast<wchar_t*>(directory()+(tar?files:0));}
 BYTE* buffer(){return reinterpret_cast<BYTE*>(names()+chars);}
 static U bytes(U count,U entries,U chars,U extra=0){
  return sizeof(Request)+count*sizeof(Choice)+entries*sizeof(TarEntry)+chars*sizeof(wchar_t)+extra;
 }
};
static_assert(atomic<U>::is_always_lock_free&&atomic_bool::is_always_lock_free&&atomic_int::is_always_lock_free);
constexpr auto invalid=L"解码任务无效或压缩包已发生变化。";
struct View{
 Request* r;
 BYTE* tail=nullptr;
 DWORD length=0;
 View(HANDLE map,size_t bytes):r(static_cast<Request*>(MapViewOfFile(map,FILE_MAP_READ|FILE_MAP_WRITE,0,0,bytes))){
  check(r!=nullptr,L"无法分配解码任务缓冲区。");
 }
 ~View(){
  SecureZeroMemory(r->password,sizeof(r->password));
  if(tail)SecureZeroMemory(tail,length);
  UnmapViewOfFile(r);
 }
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
 check(file.is_absolute()&&(r.test||root.is_absolute())&&r.volumes&&r.volumes<=fengzip::zipEntries,invalid);
 decodeIO::channel=&r.io;
 decodeIO::inputs.push_back(file);
 for(unsigned i=1;i<r.volumes;++i)decodeIO::inputs.push_back(rarWin::volumeName(file,i));
 Key key;
 if(*r.password){
  key=make_shared<Secret>();key->value=r.password;
  SecureZeroMemory(r.password,sizeof(r.password));
 }
 Archive a;
 if(r.mode==Mode::Cache||r.mode==Mode::Catalog||r.tar){
  a.file=file;tie(a.diskSize,a.modified)=decodeIO::info(file);a.cp=r.cp;
  check(a.diskSize==r.size&&a.modified.time_since_epoch().count()==r.modified,invalid);
  if(r.mode==Mode::Cache||r.mode==Mode::Catalog){
   decodeIO::Batch batch;
   if(r.tar){
    check(r.test&&r.mode==Mode::Catalog,invalid);
    tarStream::read(a,[&](const Entry& entry,U stamp){batch.add(entry,stamp);},{});
   }else{
    auto ext=lower(file.extension().native());
    decodeIO::Stream in(file);check(bool(in),invalid);
    if(ext==L".asar"){
     check(r.test&&r.mode==Mode::Catalog,invalid);
     nativeRead::parseAsar(a,in);
    }else{
     check(!r.test&&r.mode==Mode::Cache,invalid);
     nativeRead::Sink sink(a,root);
     if(ext==L".br"||ext==L".lz4"){nativeRead::readStream(a,in,ext==L".br",sink);return;}
     check(ext==L".uue"||ext==L".uu"||ext==L".xxe",invalid);
     nativeRead::readUue(a,in,ext==L".xxe",sink);
    }
    for(auto& entry:a.files)batch.add(entry,entry.offset);
   }
   batch.flush();return;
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
 }else if(r.mode==Mode::Repair)a=inspectRaw(file,0,{},true);
 else a=readArchiveDirectory(file,r.volumes>1?r.volumes:0,r.cp,key,nullptr);
 decodeIO::entries=a.files.data();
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
 if(r.mode==Mode::Hashes){
  check(r.test&&r.payload==list.size()*hashWidth,invalid);
  hashFiles(a,list,r.buffer());return;
 }
 if(r.mode==Mode::Thumbnails){
  check(r.test&&r.payload==list.size()*thumbnailPixels::slot,invalid);
  thumbnailPixels::decode(a,list,r.buffer());return;
 }
 if(r.mode==Mode::Preview){
  check(r.test&&list.size()==1&&list[0]->size==r.payload,invalid);
  string bytes;
  struct Clear{string& data;~Clear(){if(!data.empty())SecureZeroMemory(data.data(),data.size());}} clear{bytes};
  previewBytes(a,*list[0],bytes);
  if(!bytes.empty())memcpy(r.buffer(),bytes.data(),bytes.size());
  return;
 }
 if(r.mode==Mode::Search){
  check(r.test&&r.payload>=r.count&&(r.payload-r.count)%sizeof(wchar_t)==0,invalid);
  U len=r.payload-r.count;
  S term(reinterpret_cast<const wchar_t*>(r.buffer()),len/sizeof(wchar_t));
  findText(a,list,term,r.buffer()+len);
  return;
 }
 if(r.mode==Mode::Repair){
  check(!r.test&&r.payload==r.count,invalid);
  recover(a,list,root,r.buffer());return;
 }
 check(r.mode==Mode::Extract,invalid);
 decodeIO::smallFiles=a.fast&&!r.test&&!r.resume&&!requestedThreads;
 outputFiles::SpaceGuard disk;
 if(!r.test)disk.start(root);
 decode(a,list,root,r.test,r.resume?&partial:nullptr,r.test?nullptr:&disk);
 if(!r.test)disk.admit(0,false,true);
}
inline int child(const vector<S>& args,const function<S()>& describe){
 if(args.size()!=3)return 2;
 auto bytes=stoull(args[2]);
 if(bytes<sizeof(Request)||bytes>Request::bytes(fengzip::zipEntries,fengzip::zipEntries,32u<<20,maxTransfer))return 2;
 Handle mapping(reinterpret_cast<HANDLE>(uintptr_t(stoull(args[1]))));
 DWORD flags=0;BOOL assigned=FALSE;
 if(!GetHandleInformation(mapping,&flags)||!(flags&HANDLE_FLAG_INHERIT)||
    !IsProcessInJob(GetCurrentProcess(),nullptr,&assigned)||!assigned)return 2;
 SetHandleInformation(mapping,HANDLE_FLAG_INHERIT,0);
 View view(mapping,bytes);auto& r=*view.r;
 if(r.magic!=Request::version||r.count>fengzip::zipEntries||r.files>fengzip::zipEntries||
    r.chars>(32u<<20)||r.payload>maxTransfer||bytes!=Request::bytes(r.count,r.tar?r.files:0,r.chars,r.payload))return 2;
 // 子进程独立识别系统。现代系统不接受任何要求关闭隔离的启动参数。
 if(!decodeSandbox::legacy()){
  Handle token;DWORD app=0,size=0;
  if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token.h)||
     !GetTokenInformation(token,TokenIsAppContainer,&app,sizeof(app),&size)||!app)return 2;
 }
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
inline void launch(HANDLE map,size_t bytes,PROCESS_INFORMATION& pi,HANDLE marker,decodeIO::Broker& broker,
                   Request& request,PSID sid){
 auto inherit=[](HANDLE object,Handle& copy,DWORD access){
  check(DuplicateHandle(GetCurrentProcess(),object,GetCurrentProcess(),&copy.h,access,TRUE,0),invalid);
 };
 // 工作进程只继承一个读写映射、两个单向事件和可选的只同步续解锁。
 Handle shared,notify,ready,lease;
 inherit(map,shared,FILE_MAP_READ|FILE_MAP_WRITE);
 inherit(broker.request,notify,EVENT_MODIFY_STATE);inherit(broker.reply,ready,SYNCHRONIZE);
 if(marker)inherit(marker,lease,SYNCHRONIZE);
 request.io.request=notify;request.io.reply=ready;
 HANDLE handles[]={shared,notify,ready,lease};
 auto cmd=quote(executable.native())+L" --decode-worker "+to_wstring(uintptr_t(shared.h))+L" "+to_wstring(bytes);
 decodeSandbox::launch(executable,cmd,{},handles,marker?4:3,pi,sid);
}
inline void run(const Archive& a,const vector<const Entry*>& list,const P& root,bool test,
                ZipPartial* partial,outputFiles::SpaceGuard* space,Transfer extra={}){
 // 缓存已在沙箱解码，后续只按已核对的范围复制明文字节。
 if(extra.results)extra.results->assign(list.size(),Skipped);
 bool thumbnails=extra.mode==Mode::Thumbnails;
 if(extra.mode==Mode::Hashes){
  check(extra.hashes&&test&&list.size()<=maxTransfer/hashWidth,invalid);
  if(!enabled||worker){
   extra.hashes->resize(list.size()*hashWidth);return hashFiles(a,list,extra.hashes->data());
  }
 }
 if(thumbnails)check(extra.pictures&&test&&!extra.stop.stop_requested()&&enabled&&!worker&&
                     !list.empty()&&list.size()<=thumbnailPixels::batch&&thumbnailPixels::supported(a),invalid);
 if(!enabled||worker||(a.inner&&extra.mode==Mode::Extract)){
  if(extra.preview)return previewBytes(a,*list.at(0),*extra.preview);
  if(extra.term)return findText(a,list,*extra.term,extra.results->data());
  if(extra.mode==Mode::Repair)return recover(a,list,root,extra.results->data());
  return decode(a,list,root,test,partial,space);
 }
 checkpoint();
 check(list.size()<=fengzip::zipEntries,invalid);
 // 主进程锁定输入，密码和选择清单只进入匿名共享内存。
 decodeIO::Broker broker(a,root,list,test,partial,extra.mode);
 broker.catalog.target=extra.catalog;
 U chars=0;
 if(a.tar)for(auto& e:a.files)chars+=e.name.size();
 check(chars<=(32u<<20)&&a.files.size()<=fengzip::zipEntries,invalid);
 U payload=extra.preview?list.at(0)->size:extra.results?list.size():0;
 if(extra.mode==Mode::Hashes)payload=list.size()*hashWidth;
 if(thumbnails)payload=list.size()*thumbnailPixels::slot;
 if(extra.term)payload+=extra.term->size()*sizeof(wchar_t);
 check(payload<=maxTransfer,invalid);
 auto bytes=Request::bytes(list.size(),a.tar?a.files.size():0,chars,payload);
 Handle mapping(CreateFileMappingW(INVALID_HANDLE_VALUE,nullptr,PAGE_READWRITE,0,DWORD(bytes),nullptr));
 check(mapping.h,L"无法创建解码任务。");
 View view(mapping,bytes);
 auto& r=*new(view.r) Request{};
 copyText(r.file,fs::absolute(a.file).native());
 if(!test)copyText(r.root,fs::absolute(root).native());
 if(a.key)copyText(r.password,a.key->value);
 r.volumes=unsigned(broker.sources.size());
 r.threads=thumbnails?1:requestedThreads;r.cp=a.cp;r.size=a.diskSize;r.modified=a.modified.time_since_epoch().count();
 r.count=list.size();r.files=a.files.size();r.test=test;r.resume=partial!=nullptr;
 r.tar=a.tar;r.chars=chars;r.mode=extra.mode;r.payload=DWORD(payload);
 // 父进程单独保存输出边界，绝不按子进程可改写的长度或指针读取结果。
 view.tail=r.buffer();view.length=DWORD(payload);
 if(extra.term)memcpy(view.tail,extra.term->data(),extra.term->size()*sizeof(wchar_t));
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
 bool external=broker.needsEngine();
 decodeSandbox::Profile profile;
 Group group;group.acquire(external?2:1,thumbnails);profile.create();
 if(thumbnails)check(!extra.stop.stop_requested()&&!external,invalid);
 if(external)broker.prepare(group,list);
 PROCESS_INFORMATION pi{};
 {
  lock_guard lock(inheritance);
  launch(mapping,bytes,pi,partial?partial->marker:nullptr,broker,r,profile.sid);
 }
 Handle process(pi.hProcess),thread(pi.hThread);
 if(thumbnails)SetPriorityClass(process,BELOW_NORMAL_PRIORITY_CLASS);
 group.start(process,thread,&profile);
 auto launched=GetTickCount64();
 U initial=doneBytes.load(),reused=partial&&partial->reused?partial->reused->load():0;
 auto report=[&]{
  if(thumbnails)return;
  doneBytes=initial+r.done.load();workers=r.running.load();
  if(partial&&partial->reused)*partial->reused=reused+r.used.load();
 };
 HANDLE events[]={process,broker.request};
 ULONGLONG stopping=0;
 try{
  for(;;){
   auto status=WaitForMultipleObjects(2,events,FALSE,20);
   if(status==WAIT_OBJECT_0)break;
   check(status==WAIT_TIMEOUT||status==WAIT_OBJECT_0+1,L"无法读取解码进度。");
   if(thumbnails)check(!extra.stop.stop_requested()&&GetTickCount64()-launched<8000,invalid);
   r.pause=pausedTask.load();r.stop=cancelTask.load();
   if(!r.pause)report();
   if(cancelTask){
    if(!stopping)stopping=GetTickCount64();
    if(GetTickCount64()-stopping>=3000)checkpoint();
   }
   if(status==WAIT_OBJECT_0+1)broker.respond(r.io,process);
  }
 }catch(...){TerminateProcess(process,255);WaitForSingleObject(process,INFINITE);throw;}
 report();checkpoint();
 DWORD rc=1;
 if(!GetExitCodeProcess(process,&rc)||rc||!r.success||broker.helper.h){
  S error(r.error,find(r.error,r.error+1023,L'\0'));
  throw error.empty()?S(L"解码进程意外停止，可能内存不足。请关闭其他任务后重试。"):error;
 }
 if(extra.preview)extra.preview->assign(reinterpret_cast<const char*>(view.tail),view.length);
 if(extra.mode==Mode::Hashes)extra.hashes->assign(view.tail,view.tail+view.length);
 if(thumbnails)extra.pictures->assign(view.tail,view.tail+view.length);
 if(extra.results){
  auto end=view.tail+view.length;
  copy(end-list.size(),end,extra.results->begin());
  for(auto status:*extra.results)check(status<=Hit,invalid);
 }
 broker.verify(list,extra.results);
}
}
inline void decodeJob::scan(Archive& a){
 auto ext=lower(a.file.extension().native());
 if(a.tar||ext==L".asar"){
  run(a,{},{},true,nullptr,nullptr,{Mode::Catalog,nullptr,nullptr,nullptr,&a});
  if(a.tar&&ext==L".gz"&&!layered(a.file))check(a.files.size()==1,invalid);
  return;
 }
 bool stream=ext==L".br"||ext==L".lz4";
 a.inner=make_shared<Stage>(fs::temp_directory_path(),0,true);
 run(a,{},a.inner->path,false,nullptr,nullptr,{Mode::Cache,nullptr,nullptr,nullptr,stream?nullptr:&a});
 a.tarFile=a.inner->path/L"stream.bin";
 auto size=fs::file_size(a.tarFile);
 check(size<=nativeRead::maxDecodedBytes,L"解码缓存超过限制。");
 if(stream){a.bytes=size;nativeRead::streamInfo(a,ext==L".br");}
 else check(!a.files.empty()&&size==a.bytes,invalid);
}
