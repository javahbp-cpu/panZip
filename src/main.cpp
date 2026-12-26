#include "core.hpp"
#include "archive_ops.hpp"
S failure(){
 try{throw;}catch(const S& msg){return msg;}
 catch(const fs::filesystem_error& e){return L"文件操作失败，请检查路径、空间和权限。\n"+e.path1().wstring()+L"\n"+decode(e.code().message(),CP_ACP);}
 catch(const exception& e){return decode(e.what());}catch(...){return L"操作未完成";}
}
string_view resource(int id){
 auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
 auto data=res?LockResource(LoadResource(nullptr,res)):nullptr;
 check(data!=nullptr,L"内置资源损坏，请重新下载 panZip。");
 return {(const char*)data,SizeofResource(nullptr,res)};
}
// 不写入 EXE 所在目录，各进程使用独立的临时目录。
void prepareEngine(const P& dir){
 fs::create_directory(dir/L"Lang");
 int id=201;
 for(auto name:{L"7z.exe",L"7z.dll",L"7zG.exe",L"7z.sfx",L"Lang/zh-cn.txt",L"Lang/zh-tw.txt",L"License.txt"}){
  auto bytes=resource(id++);
  ofstream out(dir/name,ios::binary);out.write(bytes.data(),bytes.size());out.close();
  check(out.good(),L"临时目录写入失败，请检查磁盘空间和权限。");
 }
 engineDir=dir;
}
#ifndef CORE_TEST
#include "shell_install.hpp"
#include "update.hpp"
#include "shell_sync.hpp"
#include "menu_check.hpp"
#include "resume.hpp"
#include "window.hpp"
#endif
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show){
 // 未安装 KB2533623 的 Windows 7 不导出 SetDefaultDllDirectories。
 using SetDirs=BOOL(WINAPI*)(DWORD);
 auto setDirs=reinterpret_cast<SetDirs>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"SetDefaultDllDirectories"));
 if(!setDirs||!setDirs(LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_APPLICATION_DIR))SetDllDirectoryW(L"");
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);executable=path;home=executable.parent_path();
 int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);vector<S> args(argv+1,argv+argc);LocalFree(argv);
 try{
#ifndef CORE_TEST
  if(!args.empty()&&args[0]==L"--apply-update"){
   P updated;
   int code=updates::apply(args,updated);
   if(!code&&!updated.empty()){
    updates::rememberInstall(updated);
    integration::syncShell(updated,integration::ShellEvent::AfterUpdate);
   }
   return code;
  }
#endif
  // 只有操作确实需要兼容引擎时才释放组件，纯 7Z 读取不依赖临时目录。
  once_flag initialized;unique_ptr<Stage> runtime;
  ensureEngine=[&]{call_once(initialized,[&]{
   runtime=make_unique<Stage>(fs::temp_directory_path());prepareEngine(runtime->path);
  });};
  if(!args.empty()&&args[0].starts_with(L"--threads=")){
   auto value=args[0].substr(10);
   if(value.empty()||value.size()>2||value.find_first_not_of(L"0123456789")!=S::npos)return 2;
   requestedThreads=stoul(value);
   if(!requestedThreads||requestedThreads>fengzip::maxThreads||args.size()<3||(args[1]!=L"--test"&&args[1]!=L"--extract"&&args[1]!=L"--resume"))return 2;
   args.erase(args.begin());
  }
  if(args.size()>=2&&args[0].starts_with(L"--")){
   P file=fs::absolute(args[1]);
   if(args[0]==L"--test")unpack(inspect(file),{},true,{},false,false);
   else if(args[0]==L"--extract"&&args.size()==3)unpack(inspect(file),fs::absolute(args[2]),false,{},false,false);
#ifndef CORE_TEST
   else if(args[0]==L"--resume"&&args.size()==3){
    auto a=inspect(file);resumeZip::Progress progress;
    resumeZip::run(a,fs::absolute(args[2]),progress);
    auto info="reused_files="+to_string(progress.reused.load())+"\nreused_bytes="+to_string(progress.reusedBytes.load())+"\n";DWORD n;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),info.data(),DWORD(info.size()),&n,nullptr);
   }
#endif
   else if(args[0]==L"--repair"&&args.size()==3)repairZip(file,fs::absolute(args[2]));
   else if(args[0]==L"--pack"&&args.size()>=3){vector<P> paths;for(size_t i=2;i<args.size();i++)paths.push_back(fs::absolute(args[i]));pack(paths,file);}
   else return 2;
   if(requestedThreads){
    string info="zip_workers="+to_string(workers.load())+"\n";DWORD written;
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),info.data(),DWORD(info.size()),&written,nullptr);
   }
   return 0;
  }
#ifndef CORE_TEST
  return runApp(inst,show,args);
#endif
 }catch(...){
  S msg=failure();if(args.empty()||!args[0].starts_with(L"--"))MessageBoxW(nullptr,msg.c_str(),L"panZip",MB_ICONWARNING);
  else {DWORD len;WriteFile(GetStdHandle(STD_ERROR_HANDLE),msg.data(),DWORD(msg.size()*2),&len,nullptr);}
  return 1;
 }
 return 0;
}
