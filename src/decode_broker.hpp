#pragma once
#include "decode_catalog.hpp"
namespace decodeIO {
// 只保留父进程已审核的条目和卷。不把主进程句柄、目录句柄或打开任意路径的接口交给解码器。
struct Broker {
 const Archive& archive;
 const P& root;
 const ZipPartial* partial;
 bool cache,test,repair;
 Catalog catalog;
 unique_ptr<ZipWritePacer> disk;
 archiveNames::Destinations paths;
 vector<unique_ptr<ArchiveLock>> sources;
 vector<bool> allowed;
 Handle request,reply;
 Broker(const Archive& a,const P& dir,const vector<const Entry*>& list,bool testing,
        const ZipPartial* resume,decodeJob::Mode mode):archive(a),root(dir),partial(resume),
   cache(mode==decodeJob::Mode::Cache),test(testing),repair(mode==decodeJob::Mode::Repair),
   paths(dir,a,list,testing||repair),allowed(cache?1:a.files.size(),cache),
   request(CreateEventW(nullptr,FALSE,FALSE,nullptr)),reply(CreateEventW(nullptr,FALSE,FALSE,nullptr)){
  check(request.h&&reply.h,badRequest);
  sources.push_back(make_unique<ArchiveLock>(a));
  for(size_t i=1;i<a.rarVolumes.size();++i){
   checkpoint();
   P file=rarWin::volumeName(a.file,i);
   rarWin::regular(file);
   sources.push_back(make_unique<ArchiveLock>(file));
   check(info(file)==a.rarVolumes[i],L"RAR 分卷已变化，请重新打开。");
  }
  if(test||cache)return;
  // 已选文件的父目录及显式空目录由主进程创建。由这里统一计算重名编号。
  set<P> dirs;
  for(auto entry:list){
   checkpoint();
   if(repair){allowed.at(size_t(entry-a.files.data()))=true;continue;}
   P path=paths.path(*entry);
   if(entry->dir)dirs.insert(std::move(path));
   else{
    allowed.at(size_t(entry-a.files.data()))=true;
    dirs.insert(path.parent_path());
   }
  }
  for(auto& path:dirs){checkpoint();fs::create_directories(path);}
 }
 // 兼容流只能由父进程按已审核的目录生成命令。两个进程共享作业内存限额，
 // 使用不同的沙箱身份，工作进程只拿到只读管道，拿不到引擎的文件或进程句柄。
 decodeSandbox::Profile profile;
 decodeSandbox::Components tools;
 decodeJob::Group* group=nullptr;
 Handle helper;
 bool listing=false,tar=false;
 size_t remaining=0;
 vector<bool> special;
 bool needsEngine()const{
  if(!archive.tar)return archive.fromEngine;
  auto type=tarStream::codec(archive.file);
  return type!=L"tar"&&type!=L"gzip";
 }
 void prepare(decodeJob::Group& budget,const vector<const Entry*>& list){
  group=&budget;
  ensureEngine(201);profile.create();tools.prepare(profile.sid,archive.file,false);
  tar=archive.tar;listing=archive.fromEngine;
  if(listing){
   special.resize(archive.files.size());
   for(auto e:list)if(!e->dir&&!e->enc&&zipStreamMethod(*e)){
    special.at(size_t(e-archive.files.data()))=true;++remaining;
   }
  }
 }
 Call::Result stream(Op op,DWORD index,HANDLE process){
  check(group&&!helper.h,badRequest);
  vector<S> args;
  if(op==Op::Tar&&tar){tar=false;args=tarStream::streamArgs(tools.input);}
  else if(op==Op::List&&listing){listing=false;args=listArgs(tools.input,archive.cp);}
  else{
   check(op==Op::Member&&index<special.size()&&special[index],badRequest);
   special[index]=false;--remaining;args=memberArgs(tools.input,archive.files[index]);
  }
  auto app=tools.bin/L"7z.exe";
  S cmd=quote(app.native());
  for(const auto& arg:args)cmd+=L" "+quote(arg);
  check(cmd.size()<32760,L"路径总长度超出限制。");
  lock_guard lock(decodeJob::inheritance);
  SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
  Handle rd,wr,in(CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr));
  check(in.h!=INVALID_HANDLE_VALUE&&CreatePipe(&rd.h,&wr.h,&sa,256u<<10)&&SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0),badRequest);
  STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
  si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=in;si.hStdOutput=wr;si.hStdError=wr;
  HANDLE handles[]={in,wr};
  decodeSandbox::launch(app,cmd,si,handles,2,pi,profile.sid);
  helper.h=pi.hProcess;Handle thread(pi.hThread);
  group->start(helper,thread,!listing&&!tar&&!remaining?&profile:nullptr);
  Call::Result result;
  check(DuplicateHandle(GetCurrentProcess(),rd,process,&result.file,0,FALSE,DUPLICATE_SAME_ACCESS),badRequest);
  return result;
 }
 Call::Result finish(){
  check(helper.h,badRequest);
  Call::Result result;
  DWORD code=1,status=WaitForSingleObject(helper,0);
  if(status==WAIT_TIMEOUT)result.size=UINT64_MAX;
  else{
   check(status==WAIT_OBJECT_0&&GetExitCodeProcess(helper,&code),badRequest);
   result.size=code;helper.close();
  }
  return result;
 }
 Call::Result serve(Op op,DWORD index,DWORD access,DWORD flags,HANDLE process){
  Call::Result result;
  Handle file;
  if(op==Op::List||op==Op::Tar||op==Op::Member)return stream(op,index,process);
  if(op==Op::Exit)return finish();
  if(op==Op::SourceSeek){result.fast=zipFastSeek(archive.file);return result;}
  if(op==Op::LocalOutput){check(!test,badRequest);result.fast=localZipOutput(root);return result;}
  if(op==Op::Disk){
   check(!test&&!cache,badRequest);
   if(!disk){disk=make_unique<ZipWritePacer>();disk->start(root);}
   result.disk=disk->last;result.monitored=disk->monitored();result.fast=disk->fast;
   result.sector=disk->page?disk->sector:0;
   return result;
  }
  if(op==Op::Sample){
   check(disk&&disk->monitored(),badRequest);
   result.monitored=disk->sample(result.disk);return result;
  }
  if(op==Op::Space){
   check(!test,badRequest);
   result.size=fs::space(root).available;
   return result;
  }
  if(op==Op::Info||op==Op::Input){
   check(index<sources.size(),badRequest);
   if(index)tie(result.size,result.modified)=archive.rarVolumes.at(index);
   else{result.size=archive.diskSize;result.modified=archive.modified;}
   if(op==Op::Info)return result;
   check(!access&&(flags==FILE_ATTRIBUTE_NORMAL||flags==FILE_FLAG_SEQUENTIAL_SCAN),badRequest);
   file.h=ReOpenFile(sources[index]->file,GENERIC_READ,FILE_SHARE_READ,flags&FILE_FLAG_SEQUENTIAL_SCAN);
  }else{
   check(op==Op::Output&&!test&&index<allowed.size()&&allowed[index],badRequest);
   constexpr DWORD write=GENERIC_WRITE|GENERIC_READ|DELETE|FILE_WRITE_ATTRIBUTES;
   constexpr DWORD options=FILE_ATTRIBUTE_NORMAL|FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_NO_BUFFERING|FILE_FLAG_OPEN_REPARSE_POINT;
   check((access&GENERIC_WRITE)&&!(access&~write)&&!(flags&~options),badRequest);
   const auto* entry=cache?nullptr:&archive.files[index];
   P path=cache?root/L"stream.bin":repair?root/to_wstring(index):paths.path(*entry);
   const bool reuse=partial&&partial->sizes.contains(entry);
   file.h=CreateFileW(path.c_str(),access,0,nullptr,reuse?OPEN_EXISTING:CREATE_NEW,
                      flags|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
   if(file.h!=INVALID_HANDLE_VALUE&&reuse){
    BY_HANDLE_FILE_INFORMATION meta{};
    check(GetFileInformationByHandle(file,&meta)&&meta.nNumberOfLinks==1&&
          !(meta.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
          (U(meta.nFileSizeHigh)<<32|meta.nFileSizeLow)==partial->sizes.at(entry),badRequest);
   }
  }
  if(file.h==INVALID_HANDLE_VALUE){result.error=GetLastError();return result;}
  check(DuplicateHandle(GetCurrentProcess(),file,process,&result.file,0,FALSE,DUPLICATE_SAME_ACCESS),badRequest);
  if(op==Op::Output)allowed[index]=false;
  return result;
 }
 void verify(const vector<const Entry*>& list,const vector<BYTE>* results)const{
  if(test)return;
  if(!repair)check(find(allowed.begin(),allowed.end(),true)==allowed.end(),badRequest);
  auto verifyFile=[](const P& path,U size){
   WIN32_FILE_ATTRIBUTE_DATA meta{};
   check(outputFiles::attributes(path,meta)&&!(meta.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
         (size==UINT64_MAX||outputFiles::bytes(meta)==size),L"解码结果缺失、长度不符或包含链接。");
  };
  if(cache)return verifyFile(root/L"stream.bin",UINT64_MAX);
  for(size_t i=0;i<list.size();++i){
   checkpoint();auto e=list[i];
   if(e->dir||(repair&&results->at(i)!=decodeJob::Hit))continue;
   auto index=size_t(e-archive.files.data());
   check(!allowed.at(index),badRequest);
   verifyFile(repair?root/to_wstring(index):paths.path(*e),e->size);
  }
 }
 void respond(Call& call,HANDLE process){
  // 不信任子进程可改写的映射。只用本次快照做范围检查，事件句柄始终来自父进程。
  auto op=call.op.load();
  if(op==Op::Catalog){catalog.accept(call,call.index.load());call.result={};}
  else call.result=serve(op,call.index.load(),call.access.load(),call.flags.load(),process);
  check(SetEvent(reply),badRequest);
 }
};
} // namespace decodeIO
