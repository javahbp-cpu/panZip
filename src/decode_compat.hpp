#pragma once
// 7-Zip 的文件名接口不接受随机访问句柄。只复制本次输入到临时的只读目录，
// 程序和可写输出分别放到独立目录。子进程不能查看压缩包所在目录或接触最终目标。
namespace decodeSandbox {
constexpr auto transferError=L"无法准备兼容解码沙箱，请检查临时目录的权限和剩余空间。";
inline void transfer(const P& from,const P& to,bool publish=false,outputFiles::SpaceGuard* disk=nullptr){
 checkpoint();
 auto flags=FILE_FLAG_SEQUENTIAL_SCAN|(publish?FILE_FLAG_OPEN_REPARSE_POINT:0);
 Handle src(CreateFileW(from.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,flags,nullptr));
 BY_HANDLE_FILE_INFORMATION meta{};
 check(src.h!=INVALID_HANDLE_VALUE&&GetFileType(src)==FILE_TYPE_DISK&&GetFileInformationByHandle(src,&meta)&&
       !(meta.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY))&&
       (!publish||meta.nNumberOfLinks==1),transferError);
 U remaining=U(meta.nFileSizeHigh)<<32|meta.nFileSizeLow;
 Handle dst(CreateFileW(to.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
 check(dst.h!=INVALID_HANDLE_VALUE,transferError);
 auto chunk=DWORD(min<U>(remaining,512u<<10));
 auto buffer=make_unique_for_overwrite<unsigned char[]>(chunk);
 while(remaining){
  checkpoint();DWORD n=DWORD(min<U>(remaining,chunk)),got=0,put=0;
  if(disk)disk->admit(n);
  check(ReadFile(src,buffer.get(),n,&got,nullptr)&&got==n&&
        WriteFile(dst,buffer.get(),n,&put,nullptr)&&put==n,transferError);
  remaining-=n;
 }
 SetFileTime(dst,nullptr,nullptr,&meta.ftLastWriteTime);
 dst.close();
 if(publish&&(meta.dwFileAttributes&FILE_ATTRIBUTE_READONLY))
  check(SetFileAttributesW(to.c_str(),FILE_ATTRIBUTE_READONLY),transferError);
}
inline void Components::prepare(PSID sid,const P& source,bool write){
 work=make_shared<Stage>(fs::temp_directory_path(),0,true);
 work->containsEngine=true;
 bin=work->path/L"bin";
 auto data=work->path/L"in";
 // 旧系统没有 LPAC 身份，仍将临时副本限制为当前用户和系统可访问。
 auto create=[&](const P& dir,privateTemp::Access access){
  return legacy()?privateTemp::create(dir):privateTemp::create(dir,access,sid);
 };
 check(create(bin,privateTemp::Access::Program)&&create(data,privateTemp::Access::Input),transferError);
 for(auto name:{L"7z.exe",L"7z.dll"})transfer(engineDir/name,bin/name);
 if(write){
  output=work->path/L"out";
  check(create(output,privateTemp::Access::Output),transferError);
 }
 unsigned count=1;
 auto first=volumes::resolve(source,&count);
 input=ioPath(data/first.filename());
 transfer(first,input);
 auto part=menu::part(first);
 for(unsigned i=2;i<=count;++i){
  auto name=part.name(i);
  transfer(ioPath(first.parent_path()/name),ioPath(data/name));
 }
}
inline void Components::redirect(PSID sid,vector<S>& args){
 auto sep=find(args.begin(),args.end(),L"--");
 check(args.end()-sep>=2,denied);
 auto dest=find_if(args.begin()+1,sep,[](const S& arg){return arg.starts_with(L"-o");});
 bool write=dest!=sep;
 check(!write||(args.front()==L"x"&&dest->size()>2),denied);
 if(write){
  target=dest->substr(2);
  check(target.is_absolute()&&fs::is_empty(target),denied);
 }
 prepare(sid,*(sep+1),write);
 *(sep+1)=input.native();
 if(write)*dest=L"-o"+output.native();
}
inline void Components::includeList(vector<S>& args,const Stage& list){
 auto it=find(args.begin(),args.end(),L"-i@"+(list.path/L"names.txt").native());
 check(it!=args.end(),denied);
 auto file=bin/L"names.txt";
 transfer(list.path/L"names.txt",file);*it=L"-i@"+file.native();
}
// 兼容引擎只能发布已选名称及它们的父目录。-aou 会把同名文件改为 name_1.ext。
struct Selection {
 map<S,size_t> wanted;
 S single;
 Selection(const vector<const Entry*>& list,const P& input){
  // XZ、BZ2 等单流格式的技术清单可能只有大小。只允许一个以包名去掉后缀命名的文件。
  if(list.empty())single=lower(input.stem().native());
  for(auto e:list){
   checkpoint();
   wanted[lower(e->name)]+=!e->dir;
  }
 }
 bool take(const P& relative,bool dir){
  S name=lower(relative.native());
  if(!dir&&!single.empty()&&name==single){single.clear();return true;}
  auto match=wanted.find(name);
  if(dir){
   if(match!=wanted.end()&&!match->second)return true;
   auto prefix=name+L"\\";
   auto child=wanted.lower_bound(prefix);
   return child!=wanted.end()&&child->first.starts_with(prefix);
  }
  if(match==wanted.end()||!match->second){
   auto dot=name.rfind(L'.'),at=name.rfind(L'_');
   if(at==S::npos)return false;
   if(dot==S::npos||dot<at)dot=name.size();
   if(at+1>=dot||name.find_first_not_of(L"0123456789",at+1)<dot)return false;
   name.erase(at,dot-at);match=wanted.find(name);
  }
  if(match==wanted.end()||!match->second)return false;
  --match->second;return true;
 }
 void complete()const{
  for(auto& [name,count]:wanted)check(!count,L"兼容解码未返回所有选中的文件。");
 }
};
inline void Components::collect(outputFiles::SpaceGuard* disk,const vector<const Entry*>* selected){
 if(output.empty())return;
 check(selected,denied);
 Selection approved(*selected,input);
 // 解码器已退出。只传回普通文件的主数据流，不传回沙箱里的 ACL、低完整性标签或链接。
 auto dir=extendedPath(output),dest=extendedPath(target);
 Handle root(CreateFileW(dir.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ,nullptr,OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,nullptr));
 BY_HANDLE_FILE_INFORMATION info{};
 check(root.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(root,&info)&&
       (info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))==FILE_ATTRIBUTE_DIRECTORY,denied);
 for(auto& item:fs::recursive_directory_iterator(dir)){
  checkpoint();
  auto file=item.path(),name=file.lexically_relative(dir);
  DWORD attr=GetFileAttributesW(file.c_str());
  check(attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT)&&safePath(name.native())&&
        approved.take(name,(attr&FILE_ATTRIBUTE_DIRECTORY)!=0),
        L"解码沙箱返回了无效路径或链接。");
  if(attr&FILE_ATTRIBUTE_DIRECTORY)fs::create_directory(dest/name);
  else transfer(file,dest/name,true,disk);
 }
 approved.complete();
}
} // namespace decodeSandbox
