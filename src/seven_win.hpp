#pragma once
namespace sevenWin {
namespace sz=fengzip::seven;
Archive inspect(const P& path){
 Archive a;a.file=path;a.diskSize=fs::file_size(path);a.modified=fs::last_write_time(path);
 ifstream in(path,ios::binary);
 check(bool(in),L"无法读取 7Z 文件。");
 a.seven=make_shared<sz::Archive>(sz::inspect(in));
 a.bytes=a.seven->total;set<S> names;
 for(const auto& file:a.seven->files){
  checkpoint();
  Entry e;e.name.assign(file.name.begin(),file.name.end());
  replace(e.name.begin(),e.name.end(),L'/',L'\\');
  check(safePath(e.name)&&names.insert(lower(e.name)).second,L"7Z 内含不安全或重复的路径。");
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
 }
 // 固实组的压缩大小属于整组，不能把组内后续文件显示成 0 B。
 for(auto& group:a.seven->folders)if(group.parts.size()>1)
  for(auto& part:group.parts)a.files.at(part.file).sharedPacked=true;
 return a;
}
void pipeline(const sz::Producer& produce,const sz::Sink& consume){
 streamPipeline<256u<<10>(produce,consume,false);
}
} // namespace sevenWin
// 每个解码线程只持有自己当前文件的句柄，目录和空文件在分发前统一创建。
struct StreamOutput {
 const Archive& a;
 const P& root;
 bool testing;
 string* preview=nullptr;
 Handle dest;size_t active=SIZE_MAX;
 void close(){
  if(dest.h&&dest.h!=INVALID_HANDLE_VALUE){
   auto stamp=a.rar?a.rar->files[active].mtime:a.seven->files[active].mtime;
   FILETIME ft{DWORD(stamp),DWORD(stamp>>32)};
   if(stamp)SetFileTime(dest,nullptr,nullptr,&ft);
   dest.close();
  }
 }
 void open(size_t i){
  close();active=i;
  DWORD flags=a.files[i].size>=(1u<<20)?FILE_FLAG_SEQUENTIAL_SCAN:FILE_ATTRIBUTE_NORMAL;
  dest.h=CreateFileW((root/a.files[i].name).c_str(),GENERIC_WRITE|FILE_WRITE_ATTRIBUTES,0,nullptr,CREATE_NEW,flags,nullptr);
  check(dest.h!=INVALID_HANDLE_VALUE,L"无法创建文件："+a.files[i].name);
 }
 void operator()(size_t i,const unsigned char* data,size_t n){
  if(preview)preview->append(reinterpret_cast<const char*>(data),n);
  else if(!testing){
   if(active!=i||!dest.h)open(i);
   DWORD count=0;
   check(WriteFile(dest,data,DWORD(n),&count,nullptr)&&count==n,L"无法写入解压文件，请检查剩余空间。");
  }
  if(!preview)doneBytes+=n;
 }
};

namespace sevenWin {
// 同一固实组内有字典依赖，只在独立的 LZMA/LZMA2 组之间并行。大包避免并发写盘。
unsigned groupWorkers(const sz::Archive& archive,const vector<bool>& selected,
                      vector<const sz::Folder*>& groups,U available){
 sz::require(selected.size()==archive.files.size());
 groups.clear();
 U largest=0,total=0,longest=0;
 if(archive.folders.size()<2||archive.total<(4u<<20)||archive.total>=(2ull<<30))return 1;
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
 if(groups.size()<2||total<(4u<<20)||total-longest<longest/8)return 1;
 auto count=min(4u,fengzip::workerCount(groups.size(),largest));
 return unsigned(clamp<U>(available/16/largest,1,count));
}
template<class Extract>
void parallelStreams(const Archive& a,const P& root,bool testing,size_t tasks,unsigned count,ifstream& first,Extract extract){
 atomic_size_t next=0;atomic_bool failed=false;exception_ptr error;
 auto run=[&](ifstream* input){
  try{
   ifstream local;
   if(!input){local.open(a.file,ios::binary);check(bool(local),L"无法打开压缩包。");input=&local;}
   StreamOutput out{a,root,testing};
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
  }catch(...){if(!failed.exchange(true))error=current_exception();}
 };
 vector<jthread> pool;
 try{
  for(unsigned i=1;i<count;++i)pool.emplace_back(run,nullptr);
  run(&first);
 }catch(...){failed=true;throw;}
 pool.clear();
 if(error)rethrow_exception(error);
}
void parallelGroups(const Archive& a,const P& root,bool testing,const vector<bool>& selected,
                    const vector<const sz::Folder*>& groups,unsigned count,ifstream& first){
 parallelStreams(a,root,testing,groups.size(),count,first,[&](ifstream& input,size_t i,StreamOutput& out,const auto& poll){
  sz::extractFolder(input,*a.seven,*groups[i],selected,ref(out),poll);
 });
}
} // namespace sevenWin

// 两种流式解码器共享文件创建、时间戳、选中提取及内存预览。
void streamExtract(const Archive& a,const vector<const Entry*>& entries,const P& root,bool testing,string* preview=nullptr){
 ifstream in(a.file,ios::binary);check(bool(in),L"无法打开压缩包。");
 vector<bool> selected(a.files.size());
 set<P> dirs;P lastDir;
 for(auto e:entries){
  checkpoint();selected[size_t(e-a.files.data())]=true;
  if(!testing){
   P dir=e->dir?root/e->name:(root/e->name).parent_path();
   if(dir!=lastDir){dirs.insert(dir);lastDir=std::move(dir);}
  }
 }
 for(const auto& dir:dirs){checkpoint();fs::create_directories(dir);}
 StreamOutput out{a,root,testing,preview};
 workers=1;
 if(!testing)for(auto e:entries)if(!e->dir&&!e->size){checkpoint();out.open(size_t(e-a.files.data()));out.close();}
 if(a.rar){
  if(!preview&&entries.size()>1){
   auto groups=rarWin::groups(*a.rar,selected,availablePhysicalMemory());
   if(groups.size()>1){
    workers=unsigned(groups.size());
    return sevenWin::parallelStreams(a,root,testing,groups.size(),unsigned(groups.size()),in,
     [&](ifstream& input,size_t i,StreamOutput& sink,const auto& poll){
      rarWin::extract(input,a,groups[i],ref(sink),poll);
     });
   }
  }
  rarWin::extract(in,a,selected,ref(out));
 }else{
  vector<const sevenWin::sz::Folder*> groups;
  unsigned count=preview||a.seven->folders.size()<2?1:sevenWin::groupWorkers(*a.seven,selected,groups,availablePhysicalMemory());
  if(count>1){
   workers=count;
   return sevenWin::parallelGroups(a,root,testing,selected,groups,count,in);
  }
  fengzip::seven::extract(in,*a.seven,selected,ref(out),checkpoint,preview?fengzip::seven::Pipeline{}:sevenWin::pipeline);
 }
 out.close();
}
