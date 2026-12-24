#include "core.hpp"
#include "archive_ops.hpp"
S failure(){
 try{throw;}catch(const S& msg){return msg;}
 catch(const fs::filesystem_error& e){return L"文件操作失败，请检查路径、空间和权限。\n"+e.path1().wstring()+L"\n"+decode(e.code().message(),CP_ACP);}
 catch(const exception& e){return decode(e.what());}catch(...){return L"操作未完成";}
}
#ifndef CORE_TEST
#include "window.hpp"
#endif
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR,int show){
 SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32|LOAD_LIBRARY_SEARCH_APPLICATION_DIR);
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);home=P(path).parent_path();
 int argc=0;auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);vector<S> args(argv+1,argv+argc);LocalFree(argv);
 try{
  if(args.size()>=2&&args[0].starts_with(L"--")){
   P file=fs::absolute(args[1]);
   if(args[0]==L"--test")unpack(inspect(file),{},true,{},false,false);
   else if(args[0]==L"--extract"&&args.size()==3)unpack(inspect(file),fs::absolute(args[2]),false,{},false,false);
   else if(args[0]==L"--repair"&&args.size()==3)repairZip(file,fs::absolute(args[2]));
   else if(args[0]==L"--pack"&&args.size()>=3){vector<P> paths;for(size_t i=2;i<args.size();i++)paths.push_back(fs::absolute(args[i]));pack(paths,file);}
   else return 2;
   return 0;
  }
#ifndef CORE_TEST
  return runApp(inst,show,args);
#endif
 }catch(...){
  S msg=failure();if(args.empty()||!args[0].starts_with(L"--"))MessageBoxW(nullptr,msg.c_str(),L"风帆压缩",MB_ICONWARNING);
  else {DWORD len;WriteFile(GetStdHandle(STD_ERROR_HANDLE),msg.data(),DWORD(msg.size()*2),&len,nullptr);}
  return 1;
 }
 return 0;
}
