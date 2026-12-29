#pragma once
// 任务窗口、--resume 和大 ZIP 整包解压共用同一份续解信息。
namespace resumeZip {
struct Progress{
 atomic_size_t reused=0;
 atomic_bool checking=false;
 atomic<U> reusedBytes=0;
};
inline bool supported(const Archive& a){
 return a.fast&&!a.locked&&!a.key&&lower(a.file.extension().wstring())==L".zip"&&!a.files.empty();
}
inline P workspace(const P& file,const P& parent){
 auto key=updates::hex(updates::digest(utf8(lower(file.lexically_normal().wstring()))));
 return stagingPath(parent/(L".panZip-"+key.substr(0,24)+L".partial"),4);
}
inline bool automatic(const Archive& a,const P& parent){
 if(!supported(a))return false;
 auto attr=GetFileAttributesW(parent.c_str());
 if(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_REPARSE_POINT))return false;
 return max(a.diskSize,a.bytes)>=bulkZipBytes||GetFileAttributesW(workspace(a.file,parent).c_str())!=INVALID_FILE_ATTRIBUTES;
}
inline void directory(const P& path){
 DWORD attr=GetFileAttributesW(path.c_str());
 check(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY)&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),
       L"续解目录无效或为链接，请更换保存位置。");
}
inline bool intact(const P& path,const Entry& e,vector<unsigned char>& buf,ZipPartial& partial,bool bulk){
 Handle h(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                      FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
 BY_HANDLE_FILE_INFORMATION info{};
 check(h.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(h,&info)&&info.nNumberOfLinks==1&&
       !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),
       L"续解文件被占用或包含链接，请检查续解目录。");
 U saved=U(info.nFileSizeHigh)<<32|info.nFileSizeLow;
 if(saved!=e.size){
  if(saved&&saved<e.size&&ZipReader::streaming(e,bulk)){partial.sizes.emplace(&e,saved);partial.total+=saved;}
  return false;
 }
 DWORD crc=0;
 for(U left=e.size;left;){
  checkpoint();DWORD len=DWORD(min<U>(left,buf.size()));
  readExact(h,buf.data(),len);
  crc=libdeflate_crc32(crc,buf.data(),len);left-=len;
 }
 return crc==e.crc;
}
inline map<S,const Entry*> manifest(const Archive& a){
 map<S,const Entry*> expected;
 for(auto& e:a.files){
  checkpoint();
  auto name=lower(e.name);
  for(size_t pos=0;(pos=name.find(L'\\',pos))!=S::npos;++pos){
   auto [it,inserted]=expected.emplace(name.substr(0,pos),nullptr);
   check(inserted||!it->second,L"ZIP 内的文件与目录同名。");
  }
  auto [it,inserted]=expected.emplace(name,e.dir?nullptr:&e);
  check(inserted||(e.dir&&!it->second),L"ZIP 内的文件与目录同名。");
 }
 return expected;
}
inline vector<const Entry*> remaining(const Archive& a,const P& data,Progress& progress,ZipPartial& partial){
 // 先检查整个目录树。拒绝额外文件、目录链接和硬链接，不把外来内容带到最终目录。
 auto expected=manifest(a);
 vector<unsigned char> buffer(1u<<20);
 vector<P> damaged;
 set<const Entry*> complete;
 for(auto& file:fs::recursive_directory_iterator(data)){
  checkpoint();
  auto path=file.path();
  auto attr=GetFileAttributesW(path.c_str());
  check(attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),L"续解目录包含链接或不可读的项目。");
  auto name=path.lexically_relative(data).wstring();
  auto it=expected.find(lower(name));
  check(it!=expected.end()&&bool(attr&FILE_ATTRIBUTE_DIRECTORY)==(it->second==nullptr),
        L"续解目录中有其他文件，请换一个目标目录。");
  auto e=it->second;
  if(!e)continue;
  check(e->name==name,L"续解文件名发生变化，请检查目录。");
  if(!intact(path,*e,buffer,partial,max(a.diskSize,a.bytes)>=bulkZipBytes)){if(!partial.sizes.contains(e))damaged.push_back(path);continue;}
  complete.insert(e);progress.reused++;progress.reusedBytes+=e->size;doneBytes+=e->size;
 }
 vector<const Entry*> pending;
 for(auto& e:a.files)if(!complete.contains(&e))pending.push_back(&e);
 // 只有清单中对应的、校验未通过的临时文件会重写，完成目录永远不覆盖。
 for(auto& path:damaged){checkpoint();check(DeleteFileW(path.c_str()),L"无法重建中断的临时文件。");}
 return pending;
}
// 校验目录元数据，避免同名、同大小、同时间的替换包沿用旧任务。
inline string fingerprint(const Archive& a){
 string index;
 for(auto& e:a.files){
  checkpoint();
  index+=utf8(e.name)+"\n"+to_string(e.offset)+" "+to_string(e.size)+" "+to_string(e.packed)+" "+
         to_string(e.crc)+" "+(e.dir?"D":utf8(e.method))+"\n";
 }
 auto time=chrono::duration_cast<chrono::nanoseconds>(a.modified.time_since_epoch()).count();
 return "panZip ZIP v1\n"+to_string(a.diskSize)+"\n"+to_string(time)+"\n"+updates::digest(index);
}
// 用户选择“跳过”后，清理暂存目录中未发布的条目。只处理原清单内的文件，绝不递归删除未知目录。
inline void discardSkipped(const Archive& a,const P& data){
 directory(data);
 auto expected=manifest(a);
 vector<P> files,dirs;
 for(auto& item:fs::recursive_directory_iterator(data)){
  auto path=item.path();
  auto attr=GetFileAttributesW(path.c_str());
  check(attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),L"跳过的文件包含链接，已保留进度。");
  auto name=path.lexically_relative(data).wstring();
  auto it=expected.find(lower(name));
  check(it!=expected.end()&&bool(attr&FILE_ATTRIBUTE_DIRECTORY)==(it->second==nullptr),
        L"续解目录中有其他项目，已保留进度。");
  if(attr&FILE_ATTRIBUTE_DIRECTORY)dirs.push_back(path);
  else{
   check(it->second->name==name,L"续解文件名发生变化，已保留进度。");
   files.push_back(path);
  }
 }
 for(auto& file:files)check(DeleteFileW(file.c_str()),L"无法清理跳过的临时文件。");
 for(auto it=dirs.rbegin();it!=dirs.rend();++it)RemoveDirectoryW(it->c_str());
}
inline P run(const Archive& a,const P& parent,Progress& progress,menu::Action output=menu::Smart,
             const outputFiles::Ask& ask={}){
 check(supported(a),L"断点续解仅适用于内置引擎可处理的普通 ZIP。");
 Handle source(CreateFileW(a.file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
 check(source.h!=INVALID_HANDLE_VALUE&&fs::file_size(a.file)==a.diskSize&&fs::last_write_time(a.file)==a.modified,
       L"压缩包不可用或已变化，请重新打开。");
 auto mark=motw::source(a);
 fs::create_directories(parent);directory(parent);
 size_t longest=0;
 for(const auto& entry:a.files)longest=max(longest,entry.name.size());
 P root=workspace(a.file,parent),data=stagingPath(root/L"data",longest),marker=root/L"task";
 string stamp=fingerprint(a);
 totalBytes=a.bytes;doneBytes=0;workers=0;
 progress.reused=0;progress.reusedBytes=0;progress.checking=false;
 checkpoint();
 if(!fs::exists(root))outputFiles::space(a.bytes,fs::space(parent).available);
 bool fresh=fs::create_directory(root);directory(root);
 // 独占清单锁跨进程生效。只在新建的空目录内创建清单。
 Handle lock(CreateFileW(marker.c_str(),GENERIC_READ|DELETE|(fresh?GENERIC_WRITE:0),0,nullptr,
                         fresh?CREATE_NEW:OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 BY_HANDLE_FILE_INFORMATION meta{};
 check(lock.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(lock,&meta)&&meta.nNumberOfLinks==1&&
       !(meta.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT),L"续解任务正在使用，或任务目录异常。");
 stamp+=to_string(meta.dwVolumeSerialNumber)+"-"+to_string(meta.nFileIndexHigh)+"-"+to_string(meta.nFileIndexLow);
 vector<const Entry*> pending;
 if(fresh){
  DWORD n=0;
  check(WriteFile(lock,stamp.data(),DWORD(stamp.size()),&n,nullptr)&&n==stamp.size()&&FlushFileBuffers(lock),
        L"无法保存续解信息。");
  for(auto& e:a.files)pending.push_back(&e);
 }else{
  constexpr auto changed=L"压缩包已改变，请选择新目录，原进度已保留。";
  check(!meta.nFileSizeHigh&&meta.nFileSizeLow==stamp.size(),changed);
  string saved(stamp.size(),0);readExact(lock,saved.data(),DWORD(saved.size()));check(saved==stamp,changed);
 }
 diskTasks::Lease lease;
 lease.acquire(parent,a.bytes);
 if(a.bytes>=bulkZipBytes){
  // 排队时由清单锁保护同一续解任务，轮到本任务后重新检查目录和剩余空间。
  directory(parent);directory(root);
 }
 bool created=fs::create_directory(data);directory(data);
 check(!fresh||created,L"续解目录已变化，请更换保存位置。");
 ZipPartial partial;partial.reused=&progress.reusedBytes;partial.marker=lock;
 if(!fresh){
  progress.checking=true;
  try{pending=remaining(a,data,progress,partial);}
  catch(...){progress.checking=false;throw;}
  progress.checking=false;
 }
 outputFiles::SpaceGuard space;
 outputFiles::space(a.bytes-doneBytes.load()-partial.total,space.start(parent));
 decodeJob::run(a,pending,data,false,&partial,&space);
 space.admit(0,false,true);
 lease.release();
 checkpoint();
 bool skipped=false;
 outputFiles::Ask decide;
 if(ask)decide=[&](const outputFiles::Conflict& c){
  auto choice=ask(c);if(choice==outputFiles::Skip)skipped=true;return choice;
 };
 auto result=publishTree(a,parent,data,mark,output,decide);
 if(skipped)discardSkipped(a,data);
 // 发布后仅移除空目录与本任务的清单，不递归删除已有目录。
 RemoveDirectoryW(data.c_str());
 FILE_DISPOSITION_INFO disposition{TRUE};
 SetFileInformationByHandle(lock,FileDispositionInfo,&disposition,sizeof(disposition));
 lock.close();RemoveDirectoryW(root.c_str());
 return result;
}
} // namespace resumeZip
