#include "core.hpp"
#include "archive_ops.hpp"
S failure(){
 try{throw;}catch(const S& msg){
  // 解码器仍以原始错误工作，只有呈现时才翻译，换行之后的路径原样保留。
  if(msg==L"操作已取消")return msg;
  if(auto label=i18n::lookup(msg))return label;
  auto end=msg.find_first_of(L"\n：");
  if(end!=S::npos)if(auto label=i18n::lookup(wstring_view(msg).substr(0,end+1)))
   return label+msg.substr(end+1);
  return msg;
 }
 catch(const fs::filesystem_error& e){return tr(L"文件操作失败，请检查路径、空间和权限。")+S(L"\n")+e.path1().wstring()+L"\n"+decode(e.code().message(),CP_ACP);}
 catch(const exception& e){return decode(e.what());}catch(...){return tr(L"操作未完成");}
}
string_view rawResource(int id){
 auto res=FindResourceW(nullptr,MAKEINTRESOURCEW(id),RT_RCDATA);
 auto data=res?LockResource(LoadResource(nullptr,res)):nullptr;
 check(data!=nullptr,L"内置资源损坏，请重新下载 panZip。");
 return {(const char*)data,SizeofResource(nullptr,res)};
}
string decodeResource(int id){
 auto raw=rawResource(id==203?201:id);
 constexpr auto bad=L"内置组件校验失败，请重新下载 panZip。";
 if(id>=201&&id<=204){
  // 只解到内存，输出名由 EngineFiles 固定。解码器校验头、文件长度和 CRC。
  namespace sz=fengzip::seven;
  istringstream in(string(raw),ios::binary);
  auto a=sz::inspect(in,{4u<<20,64u<<10,2});
  bool pair=id==201||id==203;
  check(a.files.size()==(pair?2u:1u)&&a.total<=(4u<<20),bad);
  if(pair)check(a.files[0].name==u"7z.exe"&&a.files[1].name==u"7zG.exe",bad);
  auto index=id==203?1u:0u;
  const auto& entry=a.files[index];
  check(!entry.directory&&entry.crc&&entry.size,bad);
  vector<bool> selected(a.files.size());selected[index]=true;
  string data;data.reserve(size_t(entry.size));
  sz::extract(in,a,selected,[&](size_t,const unsigned char* p,size_t n){data.append(reinterpret_cast<const char*>(p),n);});
  check(data.size()==entry.size,bad);
  return data;
 }
 check(raw.size()>8,bad);
 auto p=reinterpret_cast<const unsigned char*>(raw.data());
 auto size=zipDirectory::dword(p);
 check(size&&size<=(16u<<20),bad);
 string bytes(size,0);
 unique_ptr<libdeflate_decompressor,decltype(&libdeflate_free_decompressor)> dec(
  libdeflate_alloc_decompressor(),libdeflate_free_decompressor);
 size_t used=0;
 check(dec&&libdeflate_deflate_decompress_ex(dec.get(),p+8,raw.size()-8,bytes.data(),size,&used,nullptr)==LIBDEFLATE_SUCCESS&&
       used==raw.size()-8&&libdeflate_crc32(0,bytes.data(),size)==zipDirectory::dword(p+4),bad);
 return bytes;
}
string_view resource(int id){
 if(id!=210)return rawResource(id);
 static const auto shell=decodeResource(210);
 return shell;
}
// 一个进程只建一个组件目录。普通解压不释放高级压缩窗口、自解压模板或语言文件。
struct EngineFiles{
 once_flag initialized,parts[7];
 unique_ptr<Stage> temp;
 void prepare(int component){
  call_once(initialized,[&]{
   temp=make_unique<Stage>(fs::temp_directory_path());
   temp->containsEngine=true;
   fs::create_directory(temp->path/L"Lang");engineDir=temp->path;
  });
  auto write=[&](int id){
   call_once(parts[id-201],[&]{
    static constexpr const wchar_t* names[]={L"7z.exe",L"7z.dll",L"7zG.exe",L"7z.sfx",L"Lang/zh-cn.txt",L"Lang/zh-tw.txt",L"License.txt"};
    string decoded;
    string_view bytes;
    if(id<=206){decoded=decodeResource(id);bytes=decoded;}
    else bytes=rawResource(id);
    ofstream out(engineDir/names[id-201],ios::binary);out.write(bytes.data(),bytes.size());out.close();
    check(out.good(),L"临时目录写入失败，请检查磁盘空间和权限。");
   });
  };
  write(207);
  if(component!=204)write(202);
  if(component==203){write(205);write(206);}
  write(component);
 }
};
#ifndef CORE_TEST
namespace i18n {
inline void load(Language lang){
 if(lang==Language::Simplified)return;
 auto& table=catalogs[DWORD(lang)];
 if(!table.text.empty())return;
 if(keys.empty())keys=readIndex(decode(decodeResource(221)));
 table=readCatalog(decode(decodeResource(220+int(lang))),keys.size());
}
inline void selectLanguage(Language pref,bool persist){
 auto lang=resolve(pref);load(lang);
 if(persist&&!save(pref))throw S(tr(L"无法保存语言设置。"));
 active.store(lang);
}
}
// 窗口和设置代码优先减小体积，解码和写盘路径保留原有速度优化。
#ifdef __clang__
#pragma clang attribute push(__attribute__((minsize)), apply_to=function)
#endif
#include "shell_install.hpp"
#include "update.hpp"
#include "shell_sync.hpp"
#include "menu_check.hpp"
#include "resume.hpp"
#include "window.hpp"
#ifdef __clang__
#pragma clang attribute pop
#endif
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
  if(args.empty()||!args[0].starts_with(L"--")||args[0]==L"--apply-update")i18n::selectLanguage(i18n::preference(),false);
  if(!args.empty()&&args[0]==L"--apply-update"){
   P updated;
   int code=updates::apply(args,updated);
   if(!code&&!updated.empty()){
    updates::rememberInstall(updated);
    associations::updated(updated);
    integration::syncShell(updated,integration::ShellEvent::AfterUpdate);
   }
   return code;
  }
#endif
  // 只有操作确实需要兼容引擎时才释放组件，纯 7Z 读取不依赖临时目录。
  EngineFiles runtime;
  ensureEngine=[&](int component){runtime.prepare(component);};
  if(!args.empty()&&args[0]==L"--decode-worker")return decodeJob::child(args,failure);
  decodeJob::enabled=true;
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
   else if((args[0]==L"--compare"&&args.size()==3)||(args[0]==L"--delta"&&args.size()==4)){
    archiveDiff::Comparison diff(file,fs::absolute(args[2]));
    if(args[0]==L"--delta")diff.extract(fs::absolute(args[3]));
    else diff.print();
   }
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
