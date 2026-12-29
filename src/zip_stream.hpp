#pragma once
// 只允许打开经过续解目录检查的未完成条目。跨进程恢复时逐块对比，不盲信文件长度。
struct ZipPartial {
 map<const Entry*,U> sizes;
 U total=0;
 atomic<U>* reused=nullptr;
 HANDLE marker=nullptr;
};
inline void streamZipEntry(ZipReader& reader,const Entry& e,const P& file,bool test,
                           ZipWriteQueue& queue,ZipWritePacer& pacer,ZipPartial* partial){
 if(test){reader.stream(e,[](const unsigned char*,DWORD n){doneBytes+=n;});return;}
 if(pacer.space)pacer.space->admit();
 fs::create_directories(file.parent_path());
 U prefix=partial&&partial->sizes.contains(&e)?partial->sizes.at(&e):0;
 bool direct=!ZipReader::special(e)&&pacer.page&&e.size>=ZipWritePacer::chunk&&e.size<=INT64_MAX-4096;
 auto open=[&](DWORD access){
  return CreateFileW(file.c_str(),access,0,nullptr,prefix?OPEN_EXISTING:CREATE_NEW,
      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN|(direct?FILE_FLAG_NO_BUFFERING:0),nullptr);
 };
 DWORD access=GENERIC_WRITE|(prefix?GENERIC_READ:0);
 Handle dest(open(access|DELETE));
 if(dest.h==INVALID_HANDLE_VALUE&&direct&&(GetLastError()==ERROR_INVALID_PARAMETER||GetLastError()==ERROR_NOT_SUPPORTED)){
  direct=false;dest.h=open(access|DELETE);
 }
 bool discard=true;
 if(dest.h==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_ACCESS_DENIED){discard=false;dest.h=open(access);}
 check(dest.h!=INVALID_HANDLE_VALUE,L"无法创建或继续写入 ZIP 文件。");
 BY_HANDLE_FILE_INFORMATION info{};
 check(GetFileInformationByHandle(dest,&info)&&info.nNumberOfLinks==1&&
       !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))&&
       (U(info.nFileSizeHigh)<<32|info.nFileSizeLow)==prefix,L"续解文件已变化或包含链接。");
 FILE_IO_PRIORITY_HINT_INFO hint{IoPriorityHintLow};
 SetFileInformationByHandle(dest,FileIoPriorityHintInfo,&hint,sizeof(hint));
 bool allocated=false;
 if(e.size>=(256u<<10)&&e.size<=INT64_MAX-4096){
  FILE_ALLOCATION_INFO allocation{};allocation.AllocationSize.QuadPart=direct?
    ((e.size+pacer.sector-1)/pacer.sector)*pacer.sector:e.size;
  // 大文件预留会一次扣减卷可用空间。续解只需要为尚未保存的后缀申请。
  if(pacer.space)pacer.space->admit(e.size-prefix);
  allocated=SetFileInformationByHandle(dest,FileAllocationInfo,&allocation,sizeof(allocation));
 }
 U offset=0;
 // 直写恢复时只复用完整的对齐块。上次没写完的尾块在原位重写。
 if(direct)prefix-=prefix%deflateStream::block;
 vector<unsigned char> previous(prefix&&!direct?deflateStream::block:0);
 try{
  auto write=[&](const unsigned char* data,DWORD bytes){
   check(bytes<=e.size-offset,L"ZIP 文件长度异常。");
   if(offset<prefix){
    DWORD n=DWORD(min<U>(prefix-offset,bytes));
    auto saved=direct?pacer.page.get():previous.data();
    readExact(dest,saved,n);
    if(!memcmp(data,saved,n)){
     offset+=n;data+=n;bytes-=n;doneBytes+=n;
     if(partial->reused)*partial->reused+=n;
    }else{
     LARGE_INTEGER at{};at.QuadPart=offset;
     check(SetFilePointerEx(dest,at,nullptr,FILE_BEGIN)&&SetEndOfFile(dest),L"无法重写损坏的续解文件。");
     prefix=0;allocated=false;
    }
   }
   if(bytes)writeZipBlock(queue,pacer,dest,data,bytes,direct,offset+bytes==e.size?e.size:0,false,allocated);
   offset+=bytes;
  };
  // 普通大条目可在上一个块写盘时读入并校验下一块。保留原有的逐块续解和清理流程。
  if(!ZipReader::special(e)&&queue.limit>=(2u<<20)&&requestedThreads!=1){
   streamPipeline<deflateStream::block>([&](const auto& send){reader.stream(e,send);},write,true);
  }else reader.stream(e,write);
  check(offset==e.size,L"ZIP 文件长度异常。");
  setZipStamp(dest,e);
 }catch(...){
  // 用户停止时保留尚未完成的前缀。数据流或 CRC 异常时不能留下可复用的完整条目。
  if(!(partial&&cancelTask&&offset<e.size)){
   FILE_DISPOSITION_INFO remove{TRUE};
   if(!discard||!SetFileInformationByHandle(dest,FileDispositionInfo,&remove,sizeof(remove))){
    check(SetFilePointerEx(dest,LARGE_INTEGER{},nullptr,FILE_BEGIN)&&SetEndOfFile(dest),L"清理未校验的文件失败。");
   }
  }
  throw;
 }
}
inline void fastExtract(const Archive& a,const vector<const Entry*>& entries,const P& root,bool testing,
                        ZipPartial* partial=nullptr,outputFiles::SpaceGuard* space=nullptr,
                        const map<const Entry*,S>& streamNames={}){
 bool largeArchive=!testing&&max(a.diskSize,a.bytes)>=bulkZipBytes;
 vector<const Entry*> small,streams;
 U bytes=0;
 for(auto e:entries){
  if(!e->dir&&ZipReader::streaming(*e,largeArchive))streams.push_back(e);
  else small.push_back(e);
  bytes+=e->size;
 }
 if(streams.empty()){bufferedZipExtract(a,entries,root,testing,false,space);return;}
 bool bulk=!testing&&(bytes>=bulkZipBytes||a.diskSize>=bulkZipBytes);
 if(!small.empty())bufferedZipExtract(a,small,root,testing,bulk,space);
 workers=1;
 ZipBackground priority(!testing);
 ZipReader reader(a.file);
 ZipWriteQueue queue;ZipWritePacer pacer;
 if(!testing){
  fs::create_directories(root);pacer.space=space;pacer.start(root);
  FILE_IO_PRIORITY_HINT_INFO hint{IoPriorityHintLow};
  SetFileInformationByHandle(reader.f,FileIoPriorityHintInfo,&hint,sizeof(hint));
 }
 sort(streams.begin(),streams.end(),[](auto l,auto r){return l->offset<r->offset;});
 for(auto e:streams){
  checkpoint();auto name=streamNames.find(e);
  auto file=testing?P{}:root/(name==streamNames.end()?e->name:name->second);
  streamZipEntry(reader,*e,file,testing,queue,pacer,partial);
 }
}
