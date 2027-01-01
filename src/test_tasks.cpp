// 隐藏创建实际的任务对话框。仅在本进程中发消息，不操作用户桌面。
#include <winsock2.h>
#include "main.cpp"
#include <iostream>
#include "test_registry.hpp"
#include "test_password_match.hpp"
#include "test_preview312.hpp"
#include "test_undo_history.hpp"
#include "test_drag_target.hpp"
#include "test_nested_extract.hpp"
#include "test_names.hpp"
#include "test_conflict312.hpp"
#include "test_space.hpp"
#include "test_network.hpp"
#include "test_sandbox.hpp"
#include <lz4.h>
void testSevenResets(){
 namespace sz=fengzip::seven;
 // 使用原样块，精确安排每个重置控制字的位置，覆盖同一固实组的独立片段。
 sz::Folder f;f.codec={sz::Lzma2,{0}};
 string packed;
 for(size_t i=0;i<4;++i){
  string data(3,char('a'+i));sz::Crc sum;
  sum.add(reinterpret_cast<const unsigned char*>(data.data()),data.size());
  f.parts.push_back({3,sum.get(),i});f.raw+=3;
  packed.append("\1\0\2",3);packed+=data;
 }
 packed+='\0';f.packed=packed.size();
 auto split=[&](const sz::Folder& group,unsigned lanes){
  istringstream in(packed,ios::binary);return sz::splitResets(in,group,lanes,{});
 };
 auto parts=split(f,2);
 check(parts.size()==2&&parts[0].beforeReset&&!parts[1].beforeReset&&
       parts[0].packed==parts[1].offset+1,L"7Z reset boundary");
 auto decode=[&](const sz::Folder& group){
  istringstream in(packed,ios::binary);string result;
  sz::extractFolder(in,{},group,vector<bool>(4,true),[&](size_t,const unsigned char* p,size_t n){
   result.append(reinterpret_cast<const char*>(p),n);
  },{});
  return result;
 };
 check(decode(parts[1])=="cccddd"&&decode(parts[0])=="aaabbb",L"independent LZMA2 fragments");
 auto invalid=[&](const sz::Folder& group){
  try{decode(group);}catch(const sz::Invalid&){return;}
  throw S(L"accepted a malformed LZMA2 fragment");
 };
 auto bad=f;bad.packed--;invalid(bad);
 packed[12]=2;invalid(parts[0]);check(split(f,2).empty(),L"7Z continuation is not a reset");
 packed[12]=1;packed[15]^=1;invalid(parts[1]);packed[15]^=1;
 check(split(f,1).empty(),L"single worker avoids prescan");
 check(split(f,4).size()==4,L"four independent parts");
 bad=f;bad.parts[1].crc.reset();check(split(bad,2).empty(),L"missing per-file CRC");
 bad=f;bad.crc=0;check(split(bad,2).empty(),L"preserve folder CRC");
 bad=f;bad.packedCrc=0;check(split(bad,2).empty(),L"preserve input CRC");
 bad=f;bad.filter.id=sz::X86;check(split(bad,2).empty(),L"preserve filter state");
 bad=f;bad.parts[1].size++;bad.parts[2].size--;
 check(split(bad,2).empty(),L"do not split inside a file");
 // 唯一的边界在一半略偏前，紧接最后一块，不能因为没有正中切点而错过。
 packed=string("\1\0\4aaaaa\1\0\6bbbbbbb\0",19);
 bad=f;bad.parts.resize(2);bad.parts[0].size=5;bad.parts[1].size=7;bad.packed=packed.size();
 auto uneven=split(bad,2);
 check(uneven.size()==2&&uneven[0].raw==5&&uneven[1].raw==7,L"uneven LZMA2 split");
 cout<<"LZMA2 dictionary reset, boundaries, filter, CRC and truncation PASS"<<endl;
}
void testArchiveLimits(const P& seven){
 testSevenResets();
 fengzip::DirectoryBudget budget{2,4};
 check(!budget.take(UINT64_MAX)&&budget.take(4)&&!budget.take(1)&&budget.take(0)&&!budget.take(0),L"directory quota");
 constexpr U mib=1ull<<20;
 check(fengzip::writableBytes(100*mib)==99*mib&&
       fengzip::writableBytes(UINT64_MAX)==UINT64_MAX-512*mib,L"disk reserve");
 outputFiles::space(0,0);outputFiles::space(99*mib,100*mib);
 bool rejected=false;
 try{outputFiles::space(99*mib+1,100*mib);}catch(const S&){rejected=true;}
 check(rejected,L"space limit");
 namespace sz=fengzip::seven;
 auto blocked=[&](sz::Limits limits){
  ifstream input(seven,ios::binary);
  try{sz::inspect(input,limits);}
  catch(const sz::LimitExceeded&){return;}
  throw S(L"7Z quota not enforced");
 };
 // 用普通归档和缩小的测试预算，避免真的占满内存或磁盘。
 sz::Limits limits;limits.header=1;blocked(limits);
 limits={};limits.entries=1;blocked(limits);
 limits={};limits.dictionary=1;blocked(limits);
 bool stopped=false;ifstream input(seven,ios::binary);
 try{sz::inspect(input,{},[]{throw S(L"stop");});}
 catch(const S& reason){stopped=reason==L"stop";}
 check(stopped,L"7Z directory cancellation");
 cout<<"Directory budgets, disk reserve and 7Z limits/cancellation PASS"<<endl;
}
void testLogo(){
 // 在内存画布上比较浅色、深色背景与不同缩放比例，不依赖桌面截图。
 auto dib=decodeResource(212);
 for(int size:{32,48,64,80,96,112,128,160,192,256}){
  auto original=(HICON)LoadImageW(appInst,MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,0);
  auto startup=loadLogo(size);
  // 单独检查快速路径，避免回退到原图标后比较仍通过。
  auto direct=CreateIconFromResourceEx(reinterpret_cast<BYTE*>(dib.data()),DWORD(dib.size()),TRUE,0x30000,size,size,0);
  BITMAPINFO info{};info.bmiHeader={sizeof(BITMAPINFOHEADER),size,-size,1,32,BI_RGB};
  auto dc=CreateCompatibleDC(nullptr);unsigned* pixels=nullptr;
  auto surface=CreateDIBSection(dc,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&pixels),nullptr,0);
  check(original&&startup&&direct&&dc&&surface,L"application icon resources");
  auto prior=SelectObject(dc,surface);
  for(unsigned background:{0xff223344u,0xffffffffu}){
   auto render=[&](HICON icon){
    fill_n(pixels,size*size,background);
    check(DrawIconEx(dc,0,0,icon,size,size,0,nullptr,DI_NORMAL)&&GdiFlush(),L"render icon");
    return vector<unsigned>(pixels,pixels+size*size);
   };
   auto a=render(original),b=render(startup);
   check(b==render(direct),L"startup icon fast path");
   for(size_t i=0;i<a.size();++i)check(!((a[i]^b[i])&0xffffff),L"startup icon colors");
  }
  SelectObject(dc,prior);DeleteObject(surface);DeleteDC(dc);
  DestroyIcon(original);DestroyIcon(startup);DestroyIcon(direct);
 }
 cout<<"Startup icon, original RGB at 10 sizes on light and dark backgrounds PASS"<<endl;
}
void testUpdateDownload(){
 using namespace updates;
 const string data="new version";
 Release rel{updates::version,digest(data),unsigned(data.size())};
 const S url=S(releases)+L"v"+decode(rel.tag)+L"/panZip.exe";
 DownloadProgress meter;meter.reset(0);
 int calls=0,percent=-1;
 auto attempt=[&](auto send,stop_token token={}){
  calls=0;
  return fetch(rel,[&](const S& target,size_t cap){
   check(target==url&&cap==data.size(),L"retry must pin target and size");
   return requestWithRetry(target,token,[&](bool retry){
    check(retry==bool(calls++),L"unexpected retry");
    return send(retry);
   },cap,&meter.received);
  });
 };
 auto failed=[&](auto send,int count,const S& reason,stop_token token={}){
  try{attempt(send,token);}catch(const S& msg){
   check(calls==count&&msg.find(reason)!=S::npos,L"unexpected transfer result: "+msg);
   return;
  }
  throw S(L"bad download accepted");
 };
 auto fixed=attempt([&](bool retry){
  if(!retry){meter.received=4;meter.describe(rel.size,100,percent);return data.substr(0,4);}
  check(meter.describe(rel.size,460,percent).find(L"重新连接")!=S::npos&&percent==0&&!meter.speed,L"reset on retry");
  meter.received=rel.size;return data;
 });
 check(calls==2&&fixed.data==data,L"restart from scratch after truncated response");
 auto connected=attempt([&](bool retry){
  if(!retry)throw RequestFailure{ERROR_WINHTTP_CONNECTION_ERROR,L"接收数据"};
  return data;
 });
 check(calls==2&&connected.data==data,L"retry dropped connection");
 failed([](bool){return string("cut");},2,L"3 / 11 字节");
 failed([&](bool){return string(data.size(),'x');},1,L"SHA-256");
 failed([&](bool){return data+"x";},1,L"超过预期");
 failed([](bool)->string{throw RequestFailure{ERROR_WINHTTP_SECURE_FAILURE,L"接收响应"};},1,to_wstring(ERROR_WINHTTP_SECURE_FAILURE));
 failed([](bool)->string{throw S(L"HTTP error");},1,L"HTTP error");
 stop_source stopping;
 failed([&](bool){stopping.request_stop();return string();},1,L"取消",stopping.get_token());
 meter.reset(0);meter.received=3;meter.describe(20,100,percent);
 meter.received=9;meter.describe(20,900,percent);check(meter.speed>0,L"measured rate");
 meter.received=2;meter.describe(20,1600,percent);
 check(!meter.speed&&meter.seen==2&&percent==10,L"skip stale rate after missed retry tick");
 cout<<"Approved EXE retry, short download, progress reset, cancellation and verification PASS"<<endl;
}
void testEvidence(){
 using namespace menuCheck::evidence;
 Targets target(P(L"C:\\Users\\sample_name\\panZip\\Shell\\3.12.0"));
 U time=parseLocal(L"2026-12-25 20:11:30");
 Window period{time-10,time+10};
 check(time>1000&&!parseLocal(L"2026-02-30 20:11:30"),L"invalid local date");
 S stamp=L"2026-12-25 20:11:30",head=L"时间,操作进程,目标文件,处理结果,概要\r\n";
 auto log=[&](const S& file,const S& action,const S& when){
  return analyze(head+when+L",C:\\Windows\\explorer.exe,\""+file+L"\","+action+L",\"a,b\"\r\n",target,period);
 };
 auto hit=log(target.dll,L"已阻止",stamp);
 check(hit.hits==1&&hit.text().find(L"sample_name")==S::npos,L"full path and redaction");
 for(auto action:{L"仅记录",L"已允许",L"放行",L"阻止失败",L"未拦截",L"自动处理"})
  check(!log(target.dll,action,stamp).hits,L"non-block action");
 check(!log(target.dll,L"已拦截",L"2026-12-24 20:11:30").hits,L"stale");
 check(!log(target.dll+L".bak",L"阻止",stamp).hits&&!log(L"D:\\other\\panZipShell.dll",L"拦截",stamp).hits,L"path collision");
 check(!log(L"panZipShell.dll",L"已阻止",stamp).suspect.empty(),L"partial evidence");
 check(!analyze(L"时间,目标,处理方式\n"+stamp+L","+target.dll+L",阻止",target,period).hits,L"configuration only");
 S tab=L"时间\t目标路径\t操作结果\r\n"+stamp+L"\t"+target.app+L"\t已隔离";
 check(analyze(logText(utf8(tab)),target,period).hits==1,L"UTF-8 TSV");
 string utf16="\xff\xfe";utf16.append((const char*)tab.data(),tab.size()*sizeof(wchar_t));
 check(analyze(logText(utf16),target,period).hits==1,L"UTF16 TSV");
 auto n=WideCharToMultiByte(936,0,tab.data(),int(tab.size()),nullptr,0,nullptr,nullptr);
 string gbk(n,0);WideCharToMultiByte(936,0,tab.data(),int(tab.size()),gbk.data(),n,nullptr,nullptr);
 check(analyze(logText(gbk),target,period).hits==1,L"GBK TSV");
 S rec=L"时间："+stamp+L"\n操作对象：HKCU\\"+integration::verb+L"\n防御结果：阻止";
 check(analyze(rec,target,period).hits==1&&!analyze(L"其他内容",target,period).hits,L"text record");
 menuCheck::evidence::Result events;
 map<unsigned,S> data;
 auto add=[&](int source,int id){classify(events,target,logs[source].provider,id,time,[&](unsigned i){return data[i];});};
 data[1]=target.dll;add(1,3076);add(1,3077);
 data.clear();data[17]=target.app;add(0,8003);add(0,8004);
 data.clear();data[7]=target.app;add(2,1121);
 data[6]=target.app;add(2,1121);add(2,1122);add(2,1123);
 data.clear();data[21]=L"file:_"+target.dll;data[30]=L"Quarantine";data[32]=L"5";add(2,1117);
 data[32]=L"0x00000000";add(2,1117);add(2,1116);
 check(events.hits==5&&events.text().find(L"sample_name")==S::npos,L"Windows audit, target, failed action");
 for(auto& source:logs){
  menuCheck::evidence::Result r;auto end=now();scan(r,target,{end-600,end},source);
  check(!r.notes.empty()||r.hits,L"event status");
  cout<<utf8(r.notes);
 }
 cout<<"Menu evidence: event providers, audit exclusions, scope, redaction, CSV, TSV, text and encoding PASS"<<endl;
}
// 用临时 HKCU 和测试目录模拟旧菜单，不碰机器上已安装的副本。
void testShellSync(const P& root){
 namespace shell=integration;
 TestRegistry registry;
 wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);
 P source=path,dir=root/L"panZip/Shell"/updates::version;
 P old=dir.parent_path()/L"3.5.2",legacy=root/L"FengZip/Shell/1.3.0";
 auto dll=resource(210);
 using Event=shell::ShellEvent;
 auto sync=[&](Event event=Event::OpenApp){return shell::syncEnabled(dir,source,dll,event);};
 auto flags=[&](bool installed,bool autoCheck,LPCWSTR suffix=L""){
  auto h=buildMenu({{SHELLMENU,L"菜单"},{AUTO_UPDATE,L"更新"},{ZIP_THREADS,L"线程"}},dir);
  auto checked=[](HMENU menu,int id){
   UINT state=GetMenuState(menu,id,MF_BYCOMMAND);
   check(state!=UINT(-1),L"missing menu item");return bool(state&MF_CHECKED);
  };
  wchar_t text[100]{};
  check(GetMenuStringW(h,SHELLMENU,text,100,MF_BYCOMMAND)&&S(text).find(suffix)!=S::npos,L"shell label");
  check(checked(h,SHELLMENU)==installed&&checked(h,AUTO_UPDATE)==autoCheck,L"settings checks");
  auto choices=GetSubMenu(h,2);int count=0;
  for(int i=0;i<GetMenuItemCount(choices);i++)count+=checked(choices,GetMenuItemID(choices,i));
  check(count==1&&checked(choices,THREAD_BASE+requestedThreads),L"one active thread option");
  DestroyMenu(h);
 };
 auto diagnose=[&](const S& needle){
  auto report=menuCheck::inspectMenu(dir,source,dll,false);
  check(report.details.find(needle)!=S::npos,L"diagnostic: "+needle+L"\n"+report.details);
  check(report.details.find(root.wstring())==S::npos,L"diagnostic local path");
  return report;
 };
 diagnose(L"尚未注册");
 HWND view=CreateDialogW(appInst,MAKEINTRESOURCEW(111),nullptr,menuCheck::dialog);
 check(view&&GetDlgItem(view,1705)&&GetDlgItem(view,1704)&&GetWindowTextLengthW(GetDlgItem(view,1702))>40,L"diagnosis dialog");
 SendMessageW(view,WM_COMMAND,1703,0);
 check(GetWindowTextLengthW(GetDlgItem(view,1701))>5,L"diagnostic summary");
 SendMessageW(view,WM_COMMAND,1706,0);
 check(!IsWindowEnabled(GetDlgItem(view,1707)),L"observation active");
 shell::put(shell::verb,L"MUIVerb",L"test");
 SendMessageW(view,WM_COMMAND,1706,0);
 auto session=reinterpret_cast<menuCheck::Diagnosis*>(GetWindowLongPtrW(view,DWLP_USER));
 check(session&&session->compared&&session->difference.find(L"注册项")!=S::npos&&IsWindowEnabled(GetDlgItem(view,1707)),L"before/after");
 check(session->observer.hosts.empty(),L"observation ended");
 SendMessageW(view,WM_COMMAND,1706,0);
 check(!session->observer.hosts.count(GetCurrentProcessId()),L"diagnostic self-check excluded");
 session->observer.deadline=0;
 SendMessageW(view,WM_TIMER,menuCheck::Observer::timer,0);
 check(!session->watching&&session->observer.hosts.empty(),L"observation timeout");
 shell::drop(shell::verb);
 DestroyWindow(view);
 flags(false,true);
 updates::enable(false);requestedThreads=64;flags(false,false);requestedThreads=0;updates::enable(true);
 check(!sync(Event::ExplorerCommand)&&!fs::exists(dir),L"no first install from Explorer command");
 check(sync(Event::AfterUpdate)&&shell::registered(dir)&&fs::exists(dir/L"panZip.exe"),L"auto update adds menu without restart");
 check(!sync(Event::AfterUpdate)&&!sync(),L"update and restart are idempotent");
 flags(true,true);
 diagnose(L"枚举 11 条命令");
 auto blockedKey=S(L"Software\\Microsoft\\Windows\\CurrentVersion\\Shell Extensions\\Blocked");
 shell::put(blockedKey,shell::guid.c_str(),L"test");
 diagnose(L"列入 Shell Extensions");
 check(shell::hasValue(blockedKey,shell::guid.c_str()),L"blocked policy changed");
 shell::drop(blockedKey);
 shell::drop(shell::handler);flags(false,true,L"需修复");
 diagnose(L"缺少菜单入口");
 check(shell::applyMenuChoice(true,dir,source,dll),L"manual repair missing handler");
 shell::drop(shell::verb);flags(false,true,L"需修复");
 check(shell::applyMenuChoice(true,dir,source,dll),L"manual repair missing verb");
 fs::remove(dir/L"panZip.exe");flags(false,true,L"需修复");
 diagnose(L"panZip.exe 缺失");
 check(sync()&&fs::exists(dir/L"panZip.exe"),L"repair missing executable");
 fs::remove(shell::shellLibrary(dir));flags(false,true,L"需修复");
 diagnose(L"panZipShell.dll 缺失");
 ofstream(shell::shellLibrary(dir),ios::binary)<<"not a DLL";
 diagnose(L"已跳过加载");fs::remove(shell::shellLibrary(dir));
 check(sync(),L"repair missing DLL");flags(true,true);
 shell::put(shell::verb,L"Icon",L"obsolete");flags(false,true,L"需修复");
 diagnose(L"图标路径错误");
 check(sync()&&!sync(),L"repair icon once");
 shell::put(shell::verb,L"LegacyDisable",L"");flags(false,true,L"请检查");
 diagnose(L"LegacyDisable");
 check(!sync(),L"respect hidden menu");
 RegDeleteKeyValueW(HKEY_CURRENT_USER,shell::verb.c_str(),L"LegacyDisable");
 shell::put(shell::singleKeys[1],L"Owner",L"other");
 bool foreign=false;try{shell::switchSingle(dir,true);}catch(const S&){foreign=true;}
 check(foreign&&!shell::compatible()&&!shell::hasKey(shell::singleKeys[0]),L"keep foreign static menu");
 shell::drop(shell::singleKeys[1]);
 shell::switchSingle(dir,true);flags(true,true,L"兼容");
 diagnose(L"9 条命令参数正确");diagnose(L"5 条命令参数正确");
 shell::put(shell::singleKeys[0]+L"\\shell\\08\\command",nullptr,L"stale");
 diagnose(L"压缩为 TAR.GZ");flags(false,true,L"需修复");
 check(sync()&&shell::compatible(),L"repair late command");diagnose(L"9 条命令参数正确");
 shell::put(shell::singleKeys[1]+L"\\shell\\05",L"Extended",L"");
 diagnose(L"加密压缩");
 for(auto& key:shell::singleKeys){
  auto cmd=shell::get(key+L"\\shell\\01\\command");
  S sample=L"C:\\示例 & test\\文件 A.zip";
  cmd.replace(cmd.find(L"%1"),2,sample);
  int n=0;auto args=CommandLineToArgvW(cmd.c_str(),&n);
  check(args&&n==3&&args[0]==dir/L"panZip.exe"&&menu::parse(args[1])==(key==shell::singleKeys[0]?menu::Open:menu::Pack)&&args[2]==sample,L"compat arguments");LocalFree(args);
 }
 shell::switchSingle(dir,false);flags(true,true);
 check(!shell::hasKey(shell::singleKeys[0])&&!shell::hasKey(shell::singleKeys[1]),L"switch back");
 shell::writeSingle(dir/L"panZip.exe");
 diagnose(L"标准菜单和兼容菜单同时存在");
 shell::put(shell::singleKeys[1],L"Owner",L"other");
 check(sync()&&!sync()&&!shell::hasKey(shell::singleKeys[0])&&shell::get(shell::singleKeys[1],L"Owner")==L"other",
       L"repair duplicate once, keep unrelated static menu");
 shell::put(shell::singleKeys[1],L"Owner",shell::singleOwner);
 check(sync()&&!shell::hasKey(shell::singleKeys[1]),L"repair remaining duplicate directory menu");
 check(shell::remove(dir),L"reset isolated first launch");flags(false,true);
 cout<<"Menu checks, missing registration, EXE, DLL, icon, hidden state, compatibility mode PASS"<<endl;
 auto order=menu::defaults();order[1]|=menu::hidden;swap(order[0],order[4]);
 check(menu::writeOrder(order),L"customize before first launch");
 shell::put(shell::classes+L".zip",nullptr,L"Other.Zip");
 shell::put(shell::verb,L"MUIVerb",L"Other");
 check(!sync()&&shell::get(shell::verb,L"MUIVerb")==L"Other",L"keep existing verb");
 shell::drop(shell::verb);
 auto legacyKey=shell::classes+L"*\\shell\\FengZip.Pack";
 shell::put(legacyKey+L"\\command",nullptr,quote(source.wstring())+L" /pack \"%1\"");
 fs::create_directories(dir);
 ofstream(dir/L"panZip.exe")<<"keep";
 bool conflictKept=false;
 try{sync();}catch(const S&){conflictKept=true;}
 check(conflictKept&&fs::file_size(dir/L"panZip.exe")==4&&!shell::registered(dir)&&!shell::legacy(source).empty(),L"default install rollback");
 fs::remove(dir/L"panZip.exe");
 check(sync()&&shell::registered(dir)&&shell::legacy(source).empty(),L"default menu on first launch and legacy cleanup");
 check(shell::get(shell::verb,L"Icon")== (dir/L"panZip.exe").wstring()+L",0"&&fs::exists(shell::shellLibrary(dir)),L"first launch icon and library");
 check(!sync()&&menu::readOrder()==order&&shell::get(shell::classes+L".zip")==L"Other.Zip",L"repeat preserves menu and associations");
 check(shell::applyMenuChoice(false,dir,source,{})&&!sync()&&!sync(Event::AfterUpdate)&&!fs::exists(dir),L"explicit opt-out persists");
 diagnose(L"用户已关闭");
 check(shell::applyMenuChoice(true,dir,source,dll)&&shell::registered(dir)&&!sync()&&menu::readOrder()==order,L"manual re-enable");
 diagnose(L"手动隐藏");
 check(shell::remove(dir)&&shell::defaultMenuAllowed(),L"internal cleanup is not opt-out");
 cout<<"Default Explorer menu, startup retry, associations, customization and opt-out PASS"<<endl;
 shell::install(old,source,dll);
 flags(false,true,L"待升级");diagnose(L"仍在使用旧版本");
 shell::put(shell::handler,nullptr,L"other.dll");flags(false,true,L"请检查");
 diagnose(L"注册冲突");
 check(!sync()&&shell::get(shell::handler)==L"other.dll",L"foreign menu");
 cout<<"Menu diagnostics: policy, files, COM, visibility, paths, compatibility commands and repair PASS"<<endl;
 shell::put(shell::handler,nullptr,shell::shellLibrary(old).wstring());
 shell::drop(shell::verb);
 check(!sync()&&!fs::exists(dir),L"missing menu verb");
 shell::put(shell::verb,L"ExplorerCommandHandler",shell::guid);
 fs::create_directories(dir);
 P conflict=dir/L"panZip.exe";ofstream(conflict)<<"keep";
 bool failed=false;
 try{sync();}catch(const S&){failed=true;}
 check(failed&&fs::file_size(conflict)==4&&shell::registered(old)&&fs::exists(old/L"panZip.exe"),L"sync rollback");
 fs::remove(conflict);
 check(sync(Event::AfterUpdate)&&!fs::exists(old)&&shell::registered(dir),L"retry menu sync");
 check(!sync()&&fs::file_size(conflict)==fs::file_size(source),L"idempotent");
 check(shell::applyMenuChoice(false,dir,source,{})&&!sync()&&!fs::exists(dir),L"stay disabled");
 // 模拟 Explorer 跨版本持有旧菜单，覆盖上次升级已删掉 EXE 的情况。
 shell::install(old,source,dll);
 check(!sync(),L"opt-out also blocks upgrade");shell::put(menu::settings,shell::menuPreference,L"1");
 shell::switchSingle(old,true);
 auto from=old/L"panZip.exe";
 auto prior=dir.parent_path()/L"2.3.1",linked=dir.parent_path()/L"2.3.0",other=dir.parent_path()/L"2.2.0";
 for(auto& path:{prior,linked,other}){
  fs::create_directory(path);
  fs::copy_file(shell::shellLibrary(old),shell::shellLibrary(path));
 }
 fs::create_hard_link(from,linked/L"panZip.exe");
 ofstream(other/L"panZip.exe")<<"keep";
 auto held=LoadLibraryW(shell::shellLibrary(old).c_str());
 check(held&&sync()&&shell::registered(dir),L"upgrade with loaded DLL");
 flags(true,true,L"兼容");
 check(shell::get(shell::singleKeys[0]+L"\\shell\\01\\command").starts_with(quote(conflict.wstring())),L"upgrade compatibility paths");
 for(auto& path:{old,prior,linked}){
  auto file=path/L"panZip.exe";
  check(fs::equivalent(file,conflict),L"cached command resolves to current EXE");
  HICON icon=nullptr;
  check(ExtractIconExW(file.c_str(),0,nullptr,&icon,1)&&icon,L"cached menu icon");
  DestroyIcon(icon);
 }
 check(fs::file_size(other/L"panZip.exe")==4,L"keep unrelated EXE");
 FreeLibrary(held);
 check(shell::remove(dir)&&shell::removeFiles(old),L"unloaded menu cleanup");
 cout<<"Loaded Explorer DLL, icon, missing EXE, linked upgrade and foreign file PASS"<<endl;
 fs::create_directories(legacy);
 fs::copy_file(source,legacy/L"FengZip.exe");
 ofstream(shell::shellLibrary(legacy),ios::binary).write(dll.data(),dll.size());
 shell::put(shell::verb,L"ExplorerCommandHandler",shell::guid);
 shell::put(shell::handler,nullptr,shell::shellLibrary(legacy).wstring());
 check(sync()&&shell::registered(dir)&&!fs::exists(legacy),L"legacy menu sync");
 check(shell::remove(dir),L"remove synced legacy menu");
 cout<<"Menu sync: disabled, foreign, incomplete, conflict, retry, repeat, removal and legacy PASS"<<endl;
}
void testAssociations(const P& root){
 using namespace associations;
 P app=root/L"中文 & spaces/panZip.exe",moved=root/L"new location/便携.exe";
 auto message=report(app,[&](S ext){return ext==L".zip"?app.native():ext==L".7z"?moved.native():S{};});
 check(message==L"用这份 panZip 打开  ZIP    其他程序或版本  7Z    未查到默认程序  RAR",L"association result by path");
 watch();check(!returned(WA_ACTIVE)&&!returned(WA_INACTIVE)&&returned(WA_ACTIVE)&&!returned(WA_ACTIVE),L"refresh on return once");
 {
  TestRegistry firstLaunch;
  check(!takeOffer(app,false)&&!takeOffer(integration::folder()/L"panZip.exe",true),
        L"archive launch and shell copy skip the prompt");
  check(takeOffer(app,true)&&!takeOffer(app,true)&&!takeOffer(moved,true),
        L"offer once per user across launches and copies");
  check(get(registeredApps,L"panZip").empty()&&get(capabilities,L"Executable").empty(),
        L"first launch without consent does not register panZip");
 }
 TestRegistry registry;
 S choice=L"Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\FileExts\\.zip\\UserChoice";
 put(choice,L"ProgId",L"Other.App");put(classes+L".zip",nullptr,L"Other.Zip");
 registerApp(app);registerApp(app);registerApp(moved);
 check(!takeOffer(moved,true)&&!takeOffer(app,true),L"skip existing registration");
 cout<<"First launch: no file or shell prompt, once per user, no unsolicited registration PASS"<<endl;
 check(get(registeredApps,L"panZip")==capabilities,L"registered application");
 for(auto ext:extensions){
  S id=get(capabilities+L"\\FileAssociations",ext);
  check(id==S(L"panZip.Archive")+ext,L"capability");
  DWORD type=0,size=0;
  check(!RegGetValueW(HKEY_CURRENT_USER,(classes+ext+L"\\OpenWithProgids").c_str(),id.c_str(),RRF_RT_ANY,&type,nullptr,&size)
        &&type==REG_NONE&&size==0,L"OpenWithProgids");
  S cmd=get(classes+id+L"\\shell\\open\\command"),path=(root/L"测试 A & B").wstring()+ext;
  cmd.replace(cmd.find(L"%1"),2,path);
  int n=0;auto args=CommandLineToArgvW(cmd.c_str(),&n);
  check(args&&n==3&&args[0]==moved&&menu::parse(args[1])==menu::Open&&args[2]==path,L"double click command");LocalFree(args);
 }
 check(get(choice,L"ProgId")==L"Other.App"&&get(classes+L".zip")==L"Other.Zip"&&get(classes+L".rar").empty(),L"defaults unchanged");
 // 只在安装路径和卸载命令都匹配时同步版本。另一份程序保留自己的打开方式。
 check(!installedAt(app)&&!pointsElsewhere(app),L"no installation");
 fs::create_directories(app.parent_path());
 wchar_t self[32768];GetModuleFileNameW(nullptr,self,32768);
 fs::copy_file(self,app);
 put(uninstallKey,L"InstallLocation",app.parent_path().native());
 put(uninstallKey,L"DisplayName",L"panZip");
 put(uninstallKey,L"UninstallString",L"other.exe");
 put(uninstallKey,L"DisplayVersion",L"old");
 associations::updated(app);
 check(!installedAt(app)&&get(uninstallKey,L"DisplayVersion")==L"old",L"foreign uninstall command");
 put(uninstallKey,L"UninstallString",quote((app.parent_path()/L"Uninstall.exe").native()));
 check(installedAt(app)&&pointsElsewhere(app)&&!installedAt(moved),L"installed app detects portable association");
 auto previous=status;
 updates::rememberInstall(app);
 showStartupNotice(app,menu::Root,true,true);
 check(status==updateSuccess()&&pointsElsewhere(app),L"association hid the update notice");
 showStartupNotice(app,menu::Root,true,true);
 check(status.find(L"文件关联")!=S::npos,L"association hint on next launch");
 updates::rememberInstall(app);
 showStartupNotice(app,menu::Root,true,false);
 check(status.find(L"已成功更新到")!=S::npos&&status.find(L"菜单未同步")!=S::npos,L"update and menu warning");
 setStatus(previous);
 cout<<"Startup: update success first, deferred association hint and menu failure PASS"<<endl;
 associations::updated(moved);
 check(get(uninstallKey,L"DisplayVersion")==L"old",L"portable upgrade leaves installed record");
 associations::updated(app);
 check(get(uninstallKey,L"DisplayVersion")==decode(updates::version)&&get(capabilities,L"Executable")==moved.wstring()
       &&get(choice,L"ProgId")==L"Other.App",L"installed version only");
 auto other=classes+L"panZip.Archive.7z\\shell\\open\\command";
 put(other,nullptr,L"other.exe");
 bool rejected=false;try{registerApp(app);}catch(const S&){rejected=true;}
 check(rejected&&get(other)==L"other.exe"&&get(capabilities,L"Executable")==moved.wstring(),L"foreign command");
 cout<<"File associations: ZIP RAR 7Z, quoted paths, repeat, move, defaults and conflict PASS"<<endl;
}
vector<P> shellDropPaths(dragOut::Items& items){
 IDataObject* object=nullptr;
 check(SUCCEEDED(items.dataObject(&object))&&object,L"drag data object");
 FORMATETC format{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
 STGMEDIUM medium{};
 auto hr=object->GetData(&format,&medium);object->Release();
 check(SUCCEEDED(hr),L"get shell drop files");
 struct Release{STGMEDIUM& value;~Release(){ReleaseStgMedium(&value);}} release{medium};
 auto files=reinterpret_cast<HDROP>(medium.hGlobal);
 vector<P> result;
 for(UINT i=0,n=DragQueryFileW(files,UINT_MAX,nullptr,0);i<n;++i){
  UINT length=DragQueryFileW(files,i,nullptr,0);
  S name(length+1,L'\0');
  check(length&&DragQueryFileW(files,i,name.data(),length+1)==length,L"drop path");
  name.resize(length);result.emplace_back(name);
 }
 return result;
}
void testNestedDrag(const P& root){
 auto saved=current;
 Stage stage(root);
 auto dir=stage.path/L"docs",peer=stage.path/L"peer.txt";
 fs::create_directories(dir/L"docs");fs::create_directories(dir/L"other");
 ofstream(dir/L"outside.txt")<<"outside";ofstream(dir/L"docs/inside.txt")<<"inside";
 ofstream(dir/L"other/extra.txt")<<"extra";ofstream(peer)<<"peer";
 const string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
 auto read=[](const P& file){
  ifstream stream(file,ios::binary);
  return string(istreambuf_iterator<char>(stream),{});
 };
 for(auto ext:{L".zip",L".7z"}){
  auto arc=pack({dir,peer},stage.path/(S(L"docs")+ext));
  ofstream(P(arc.native()+L":Zone.Identifier"),ios::binary)<<mark;
  current=make_shared<Archive>(inspect(arc));
  auto drag=[&](vector<S> names,auto verify){
   vector<int> selected;
   for(auto& name:names){
    auto& entries=current->files;
    auto pos=find_if(entries.begin(),entries.end(),[&](auto& e){return e.name==name;});
    check(pos!=entries.end(),L"drag entry absent");selected.push_back(int(pos-entries.begin()));
   }
   vector<P> result;
   bool copied=dragOut::prepare(*current,selected,expanded(selected),[&](auto& items){
    result=shellDropPaths(items);return verify(result);
   });
   check(copied&&!result.empty()&&none_of(result.begin(),result.end(),[](auto& p){return fs::exists(p);}),
         L"nested drag contents or cleanup");
  };
  auto complete=[&](const P& p){
   return p.filename()==L"docs"&&read(p/L"outside.txt")=="outside"&&read(p/L"docs/inside.txt")=="inside"&&
          read(p/L"other/extra.txt")=="extra"&&read(p/L"outside.txt:Zone.Identifier")==mark&&
          read(p/L"docs/inside.txt:Zone.Identifier")==mark&&!fs::exists(p/L"inside.txt");
  };
  drag({L"docs"},[&](auto& paths){return paths.size()==1&&complete(paths[0]);});
  drag({L"docs\\docs"},[&](auto& paths){
   return paths.size()==1&&read(paths[0]/L"inside.txt")=="inside"&&!fs::exists(paths[0]/L"outside.txt");
  });
  drag({L"docs\\docs",L"docs\\outside.txt"},[&](auto& paths){
   return paths.size()==2&&read(paths[0]/L"inside.txt")=="inside"&&read(paths[1])=="outside";
  });
  drag({L"docs\\docs\\inside.txt",L"docs\\other\\extra.txt"},[&](auto& paths){
   return paths.size()==1&&read(paths[0]/L"docs/inside.txt")=="inside"&&
          read(paths[0]/L"other/extra.txt")=="extra"&&!fs::exists(paths[0]/L"outside.txt");
  });
  drag({L"docs",L"docs\\docs"},[&](auto& paths){return paths.size()==1&&complete(paths[0]);});
  drag({L"docs",L"peer.txt"},[&](auto& paths){
   return paths.size()==2&&complete(paths[0])&&read(paths[1])=="peer";
  });
 }
 current=saved;
 cout<<"Shell drag ZIP and 7Z: docs/docs, siblings, overlapping selection, marks and cleanup PASS"<<endl;
}
void testDragOut(HWND w,const P& root){
 auto file=root/L"拖出 test.txt",zip=root/L"拖出测试.zip";
 ofstream(file)<<"test";
 const string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
 pack({file},zip);
 ofstream(root/L"拖出测试.zip:Zone.Identifier",ios::binary)<<mark;
 auto a=inspect(zip);
 cancelTask=false;
 P copy;
 bool valid=dragOut::prepare(a,{0},{0},[&](dragOut::Items& items){
  if(!items.parent||items.owned.size()!=1||items.children.size()!=1)return false;
  auto files=shellDropPaths(items);
  if(files.size()!=1)return false;
  copy=files.front();
  ifstream data(copy,ios::binary),zone(P(copy.native()+L":Zone.Identifier"),ios::binary);
  return copy.filename()==file.filename()&&string(istreambuf_iterator<char>(data),{})=="test"&&
         string(istreambuf_iterator<char>(zone),{})==mark;
 });
 check(valid&&copy!=file&&!fs::exists(copy)&&fs::exists(file),L"drag data, origin and temporary cleanup");
 displayArchive(make_shared<Archive>(std::move(a)));
 ListView_SetItemState(listBox,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
 auto waitFinish=[&]{
  U end=GetTickCount64()+10000;
  while(busy){
   MSG msg;
   if(PeekMessageW(&msg,w,FINISHED,FINISHED,PM_REMOVE))DispatchMessageW(&msg);
   else Sleep(1);
   check(GetTickCount64()<end,L"drag cleanup timeout");
  }
  check(!task.joinable()&&dragOut::state==dragOut::State::Idle,L"drag cleanup to idle");
 };
 FORMATETC format{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
 {
  auto clip=new clipFiles::Clipboard(current,{0},{0});
  STGMEDIUM medium{};
  auto preferred=format;preferred.cfFormat=clipFiles::effect();
  check(clip->QueryGetData(&format)==S_OK&&clip->GetData(&preferred,&medium)==S_OK&&!clip->cache&&!busy,L"copy does not decompress");
  ReleaseStgMedium(&medium);
  for(int pass=0;pass<2;++pass){
   check(clip->GetData(&format,&medium)==S_OK,L"deferred clipboard extraction");
   auto files=dropIn::paths((HDROP)medium.hGlobal);ReleaseStgMedium(&medium);
   check(files.size()==1&&fs::exists(files[0])&&(!pass||files[0]==copy),L"repeated paste");
   copy=files[0];waitFinish();
  }
  clip->Release();check(!fs::exists(copy),L"clipboard stage cleanup");
  clip=new clipFiles::Clipboard(current,{0},{0});
  pausedTask=true;PostMessageW(w,WM_COMMAND,CANCELJOB,0);
  auto rc=clip->GetData(&format,&medium);pausedTask=false;
  check(rc==E_ABORT&&!medium.hGlobal&&!clip->cache,L"cancel paste without publishing");
  waitFinish();clip->Release();
 }
 // 通过真实 Shell 文件夹的 IDropTarget 验证松手交付，不移动系统鼠标。
 auto dest=root/L"drag target";fs::create_directory(dest);
 auto dropMode=GetWindowLongW(w,GWL_EXSTYLE)&WS_EX_ACCEPTFILES;
 for(int i=0;i<5;i++){
  dragOut::start(current,{0},{0},[&](IDataObject* data,IDropSource* source,DWORD allowed,DWORD* effect)->HRESULT{
   check(allowed==DROPEFFECT_COPY&&busy&&task.joinable(),L"copy only");
   auto& job=*static_cast<dragOut::Source*>(data)->job;
   check(source->QueryContinueDrag(FALSE,MK_LBUTTON)==S_OK&&data->QueryGetData(&format)==S_OK,L"drag enter");
   STGMEDIUM value{};
   check(data->GetData(&format,&value)==E_PENDING&&WaitForSingleObject(job.request,0)==WAIT_TIMEOUT,L"hover cannot extract");
   if(i==0)return source->QueryContinueDrag(TRUE,0);
   if(i==1){
    command(CANCELJOB);
    check(source->QueryContinueDrag(FALSE,0)==DRAGDROP_S_CANCEL,L"explicit cancel");
    return DRAGDROP_S_CANCEL;
   }
   if(i==2){
    check(source->QueryContinueDrag(FALSE,0)==DRAGDROP_S_DROP,L"drop before cancel");
    // 停在解压检查点，确保取消消息在 GetData 的等待期内处理。
    pausedTask=true;
    PostMessageW(w,WM_COMMAND,CANCELJOB,0);
    auto rc=data->GetData(&format,&value);
    pausedTask=false;
    check(rc==E_ABORT&&cancelTask&&!value.hGlobal,L"cancel extraction after release");
    return DRAGDROP_S_CANCEL;
   }
   if(i==3){
    check(source->QueryContinueDrag(FALSE,0)==DRAGDROP_S_DROP,L"release should drop");
    SendMessageW(w,WM_LBUTTONUP,0,0);
    check(!cancelTask,L"release must not cancel");
    for(int call=0;call<2;call++){
     check(SUCCEEDED(data->GetData(&format,&value)),L"render files after release");
     wchar_t path[1024]{};
     auto files=reinterpret_cast<HDROP>(value.hGlobal);
     auto count=DragQueryFileW(files,UINT_MAX,nullptr,0);
     auto length=DragQueryFileW(files,0,path,1024);
     ReleaseStgMedium(&value);
     check(count==1&&length&&fs::exists(path)&&(!call||copy==P(path)),L"stable file during drop");
     copy=path;
    }
    *effect=DROPEFFECT_COPY;return DRAGDROP_S_DROP;
   }
   IShellItem* item=nullptr;IDropTarget* target=nullptr;
   check(SUCCEEDED(SHCreateItemFromParsingName(dest.c_str(),nullptr,IID_PPV_ARGS(&item))),L"get folder item");
   auto hr=item->BindToHandler(nullptr,BHID_SFUIObject,IID_PPV_ARGS(&target));item->Release();
   check(SUCCEEDED(hr)&&target,L"get folder drop target");
   *effect=allowed;
   hr=target->DragEnter(data,MK_LBUTTON,{},effect);
   check(SUCCEEDED(hr)&&(*effect&DROPEFFECT_COPY)&&WaitForSingleObject(job.request,0)==WAIT_TIMEOUT,L"Shell folder accepts lazy drop");
   check(source->QueryContinueDrag(FALSE,0)==DRAGDROP_S_DROP,L"release to Shell");
   *effect=allowed;hr=target->Drop(data,0,{},effect);target->Release();
   check(SUCCEEDED(hr)&&(*effect&DROPEFFECT_COPY),L"Shell copy failed");
   return DRAGDROP_S_DROP;
  });
  waitFinish();
  check((GetWindowLongW(w,GWL_EXSTYLE)&WS_EX_ACCEPTFILES)==dropMode,L"restore original drop mode");
  check(status.find(i<3?L"已取消拖出":L"拖出完成")!=S::npos&&!fs::exists(copy),L"drag delivery and cleanup");
 }
 ifstream output(dest/file.filename(),ios::binary);
 check(string(istreambuf_iterator<char>(output),{})=="test",L"Shell target file");
 // 已列出文件后源包被截断，拒绝返回临时路径，保留解压错误。
 ofstream(zip,ios::binary|ios::trunc)<<"bad";
 cout<<"Delayed copy, repeated paste and paste cancellation PASS"<<endl;
 auto stale=new clipFiles::Clipboard(current,{0},{0});STGMEDIUM staleData{};
 check(stale->GetData(&format,&staleData)==E_ABORT&&!staleData.hGlobal&&!stale->cache,L"changed source refuses paste");
 stale->Release();cancelTask=true;waitFinish();
 cout<<"Changed input refused before handing off clipboard paths PASS"<<endl;
 dragOut::Transfer broken;
 Result result;S reason;
 jthread worker([&]{try{broken.run(*current,{0},{0},result);}catch(...){reason=failure();}});
 bool delivered=broken.wait();
 SetEvent(broken.finished);worker.join();
 check(!delivered&&!reason.empty()&&result.msg==L"拖出失败",L"broken source must not publish");
 cancelTask=false;command(CLEAR);
 cout<<"Drag out: lazy Shell folder copy, hover, mouse release, repeated reads, escape and cleanup PASS"<<endl;
}
void testFirstPage(HWND w,const vector<P>& files){
 auto root=files.front().parent_path();
 auto zip=root/L"目录分块.zip",bad=root/L"末尾损坏.zip",rar=root/L"多项.rar";
 for(auto& path:{zip,bad}){
  // 目录跨过首次读取的 64 KiB 边界，最后一条路径可能在首屏展示后才被拒绝。
  ofstream out(path,ios::binary);zipWriter::Records writer{out};
  vector<zipWriter::File> items(1400);U pos=0;
  for(size_t i=0;i<items.size();++i){
   auto& f=items[i];f.name="item"+to_string(i)+".txt";f.offset=pos;
   if(path==bad&&i+1==items.size())f.name="../bad.txt";
   pos+=writer.header(f,false);
  }
  writer.finish(items,pos);
 }
 {
  ofstream out(rar,ios::binary);out.write("RE~^\x07\0\0",7);
  for(int i=0;i<300;++i){
   auto name=to_string(i)+".txt";string h(21,0);h[10]=char(h.size()+name.size());h[19]=char(name.size());
   out<<h<<name;
  }
 }
 bool rejected=false,sent=false;
 BrowsePage page{[&](auto prefix){sent=prefix->files.size()==BrowsePage::rows;}};
 try{inspect(bad,0,{},&page);}catch(const S& e){rejected=e.find(L"不安全")!=S::npos;}
 check(sent&&rejected,L"unsafe tail refused after first page");
 auto pump=[&](bool first=false){
  U end=GetTickCount64()+10000;
  while(busy&&(!first||!browsing())){
   MSG msg;
   if(PeekMessageW(&msg,w,FINISHED,FirstPage,PM_REMOVE))DispatchMessageW(&msg);
   else Sleep(1);
   check(GetTickCount64()<end,L"first page timeout");
  }
  if(first)check(busy&&browsing()&&IsWindowEnabled(listBox)&&IsWindowEnabled(query)&&
                 current->files.size()==BrowsePage::rows&&!IsWindowEnabled(GetDlgItem(w,EXTRACT)),L"read-only first page");
 };
 for(auto& file:{zip,files.at(1),rar}){
  load(file);pump(true);
  auto first=current;
  SetWindowTextW(query,first->files[0].name.c_str());
  ListView_SetItemState(listBox,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
  command(TEST);command(VIEW);dragSelection();
  check(browsing()&&action==L"读取目录",L"no actions during directory scan");
  pump();
  check(!reading&&current!=first&&current->files.size()>BrowsePage::rows&&
        field(query)==first->files[0].name&&selection()==vector<int>{0},L"filter and selection after full directory");
  command(CLEAR);
 }
 load(rar);pump();auto old=current;
 navigation::remember(L"item");
 SetWindowTextW(query,L"absent");
 load(zip);pump(true);auto priorId=reading->id;
 command(CANCELJOB);pump();
 check(!cancelTask&&current==old&&field(query)==L"absent"&&visible.empty(),L"restore on cancellation");
 command(navigation::Back);check(field(query)==L"item",L"navigation restored on cancellation");
 load(zip);SendMessageW(w,FirstPage,priorId,0);check(!browsing(),L"stale first page ignored");
 pump(true);dropped({files.back()});pump();
 check(!reading&&current&&current->file==files.back(),L"switch while loading");
 load(zip);pump(true);command(CLEAR);pump();
 check(!current&&!busy&&!reading,L"close archive while loading");
 load(zip);pump(true);SendMessageW(w,WM_CLOSE,0,0);pump();
 MSG close{};
 check(PeekMessageW(&close,w,WM_CLOSE,WM_CLOSE,PM_REMOVE)&&!task.joinable(),L"join before window closes");
 DispatchMessageW(&close);
 check(!IsWindow(w),L"window closed after scan cancellation");
 cout<<"ZIP, 7Z and RAR first page, filter, safety, cancellation, switch and close PASS"<<endl;
}
void testArchiveList(){
 auto a=make_shared<Archive>();
 auto add=[&](S name,U size,bool dir=false){
  Entry e;e.name=std::move(name);e.size=size;e.dir=dir;a->files.push_back(std::move(e));
 };
 add(L"docs",0,true);add(L"docs\\B.TXT",3);add(L"old_docs\\b.txt",1);
 add(L"docs\\A.txt",1);add(L"docs\\empty",0,true);add(L"中文\\B.TXT",2);
 ArchiveList view;
 auto expect=[&](S text,vector<int> expected,int column=1,bool asc=true,bool folder=false){
  view.update(a,text,folder,column,asc);
  check(view.rows==expected,L"list mismatch: "+text);
 };
 expect(L"",{4,2,3,5,1,0});
 check(!view.tried,L"opening should not build a search cache");
 expect(L".t",{2,3,5,1});
 expect(L".TxT",{2,3,5,1});
 expect(L".txt1",{});
 expect(L".txt",{2,3,5,1});
 expect(L"b.",{2,5,1});
 expect(L"b.",{1,5,2},1,false);
 expect(L"中文",{5});
 expect(L"docs\\",{4,2,3,1});
 expect(L"docs\\",{4,3,1},1,true,true);
 expect(L"docs\\",{4,2,3,1});
 expect(L"",{0,1,2,3,4,5},-1);
 auto other=make_shared<Archive>();other->files.push_back(a->files[3]);
 view.update(other,L"txt",false,-1,true);
 check(view.rows==vector<int>{0},L"replace archive");
 other->files.push_back(a->files[5]);
 view.update(other,L"txt",false,-1,true);
 check(view.rows==vector<int>({0,1}),L"same archive with appended rows");
 for(auto text:{L"B.",L"中文",L"b.txt",L"中文\\b",L"TXT"}){
  view.update(other,text,false,-1,true);
  vector<int> expected;
  for(size_t i=0;i<other->files.size();++i)if(containsNoCase(other->files[i].name,text))expected.push_back(int(i));
  check(view.rows==expected,L"cached and ordinal searches must agree");
 }
 view.update({},L"",false,-1,true);
 check(!view.rows.capacity()&&!view.offsets.capacity()&&!view.ordered.capacity(),L"release list cache");
 cout<<"List: incremental filter, sort, backspace, folder boundaries and cache reset PASS"<<endl;
}
void testListActions(HWND window,const P& parentDir){
 Stage fixture(parentDir);auto root=fixture.path;
 auto dir=root/L"docs",other=root/L"old_docs";
 fs::create_directories(dir);fs::create_directories(other);
 ofstream(dir/L"a.txt")<<"preview";ofstream(dir/L"b.txt")<<"file two";ofstream(other/L"a.txt")<<"other";
 ofstream(dir/L"docs")<<"child with same name";
 auto a=make_shared<Archive>(inspect(pack({dir,other},root/L"list-actions.zip")));
 auto index=[&](S name){
  auto it=find_if(a->files.begin(),a->files.end(),[&](auto& e){return e.name==name;});
  check(it!=a->files.end(),L"missing entry "+name);
  return int(it-a->files.begin());
 };
 int id=index(L"docs\\a.txt");
 displayArchive(a,0,L".TXT");
 check(field(query)==L".TXT"&&visible.size()==3,L"initial filter");
 int row=int(find(visible.begin(),visible.end(),id)-visible.begin());
 check(row<int(visible.size()),L"preview entry");
 ListView_SetItemState(listBox,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
 // 只关闭本测试打开的预览窗口，验证实际的读取和显示流程。
 static bool previewed;previewed=false;
 auto timer=SetTimer(nullptr,0,40,[](HWND,UINT,UINT_PTR,DWORD){
  EnumThreadWindows(GetCurrentThreadId(),[](HWND dialog,LPARAM)->BOOL{
   if(GetWindow(dialog,GW_OWNER)==win&&GetDlgItem(dialog,1001)){
    previewed=field(GetDlgItem(dialog,1001))==L"preview";
    PostMessageW(dialog,WM_CLOSE,0,0);
   }
   return TRUE;
  },0);
 });
 check(timer!=0,L"preview timer");
 command(VIEW);
 auto waitForJob=[&]{
  auto end=GetTickCount64()+10000;
  while(busy){
   MSG msg;
   if(PeekMessageW(&msg,window,0,0,PM_REMOVE))DispatchMessageW(&msg);
   else Sleep(1);
   check(GetTickCount64()<end,L"list job timeout");
  }
 };
 waitForJob();
 check(previewed&&field(query)==L".TXT"&&sortKey==0&&selection()==vector<int>{id}&&
       ListView_GetNextItem(listBox,-1,LVNI_FOCUSED)==row,L"preview keeps filter, sort, selection and focus");
 for(bool closeWindow:{false,true}){
  previewed=false;command(VIEW);
  // 等结果入队后再取消，确保覆盖工作线程已完成、界面尚未显示预览的时机。
  MSG msg{};auto end=GetTickCount64()+10000;
  while(!PeekMessageW(&msg,window,FINISHED,FINISHED,PM_NOREMOVE)){
   check(GetTickCount64()<end,L"queued preview timeout");Sleep(1);
  }
  if(closeWindow)SendMessageW(window,WM_CLOSE,0,0);
  else command(CANCELJOB);
  waitForJob();
  check(!previewed&&!cancelTask&&!task.joinable()&&selection()==vector<int>{id},L"cancel queued preview");
  // 留下测试窗口继续验证目录操作。首屏测试另行派发关闭消息并检查窗口已销毁。
  check(bool(PeekMessageW(&msg,window,WM_CLOSE,WM_CLOSE,PM_REMOVE))==closeWindow,L"close after preview cancellation");
 }
 KillTimer(nullptr,timer);
 ListView_SetItemState(listBox,-1,LVIS_SELECTED,LVIS_SELECTED);
 check(selection()==visible&&selection().size()==3,L"select all search results");
 // 两个同名文件分别位于两棵子树。撤销时只移除本次解压的文件和已经清空的目录。
 for(bool addUserFile:{false,true}){
  Stage temp(root);
  P saved;
  {
   undo::Session session(L"list-actions.zip");
   saved=unpack(*a,temp.path,false,{id,index(L"old_docs\\a.txt")},false,false,{},menu::Folder);
  }
  auto keep=saved/L"docs/keep.txt";
  if(addUserFile)ofstream(keep)<<"keep";
  auto undone=undo::apply(localData::load(undo::journal()));
  check(undone.removed==2&&!fs::exists(saved/L"old_docs")&&!fs::exists(saved/L"docs/a.txt"),
        L"undo selected files in separate folders");
  if(addUserFile)check(fs::file_size(keep)==4,L"undo must preserve new user files");
  else check(!fs::exists(saved)&&!undone.kept,L"undo must remove all empty parent folders");
 }
 command(CLEAR);
 cout<<"List: preview, late cancel, close, select all and undo PASS"<<endl;
}
void testFolderView(HWND w){
 auto sample=make_shared<Archive>();
 auto add=[&](S name,bool folder=false){
  auto& e=sample->files.emplace_back();e.name=std::move(name);e.dir=folder;
 };
 add(L"Docs",true);add(L"Docs\\z.txt");add(L"docs\\extra.txt");add(L"Other\\Docs\\side.txt");
 add(L"MyDocs\\other.txt");add(L"Docs\\a.txt");add(L"Docs\\目录\\图.png");
 S deep;
 for(int i=0;i<6;i++)deep+=S(180,L'深')+L"\\";
 add(deep+L"甲",true);add(deep+L"甲\\1.txt");add(deep+L"乙\\2.txt");
 displayArchive(sample);controls();
 auto selectRow=[](int row){ListView_SetItemState(listBox,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);};
 auto sortByName=[&]{
  NMLISTVIEW click{};click.hdr.hwndFrom=listBox;click.hdr.code=LVN_COLUMNCLICK;click.iSubItem=0;
  SendMessageW(w,WM_NOTIFY,0,LPARAM(&click));
 };
 selectRow(0);command(VIEW);
 check(visible==vector<int>({1,5,6})&&selection().empty(),L"exact folder prefix");
 selectRow(1);sortByName();check(selection()==vector<int>{5},L"single selection after sort");
 ListView_SetItemState(listBox,-1,0,LVIS_SELECTED|LVIS_FOCUSED);
 selectRow(0);selectRow(2);ListView_SetSelectionMark(listBox,0);
 auto anchor=visible.front(),focus=visible.back();
 for(int i=0;i<2;++i){
  sortByName();auto chosen=selection();sort(chosen.begin(),chosen.end());
  check(chosen==vector<int>({anchor,focus})&&visible.at(ListView_GetSelectionMark(listBox))==anchor&&
        visible.at(ListView_GetNextItem(listBox,-1,LVNI_FOCUSED))==focus,L"selection, anchor and focus follow entries");
 }
 ListView_SetItemState(listBox,-1,LVIS_SELECTED,LVIS_SELECTED);sortByName();
 check(selection().size()==3,L"select all after sort");
 SetWindowTextW(query,L"oThEr");check(visible.size()==2&&selection().empty(),L"manual substring filter");
 SetWindowTextW(query,L"目录\\图");check(visible==vector<int>{6},L"Chinese file search");
 SetWindowTextW(query,(deep+L"乙").c_str());check(visible==vector<int>{9},L"filter longer than 1023");
 displayArchive(sample);selectRow(7);command(VIEW);
 check(visible==vector<int>{8}&&field(query)==deep+L"甲\\",L"long folder view");
 auto initial=dpi;
 for(int level:{96,120,144,192}){
  RECT narrow{0,0,MulDiv(520,level,96),MulDiv(320,level,96)};
  SendMessageW(w,WM_DPICHANGED,MAKELONG(level,level),(LPARAM)&narrow);
  RECT prev{},next{};
  for(auto id:{int(navigation::Back),int(navigation::Forward),int(navigation::Up),int(navigation::First),navigation::First+1,navigation::First+2,59}){
   auto button=GetDlgItem(w,id);
   check((GetWindowLongW(button,GWL_STYLE)&WS_VISIBLE)&&GetWindowRect(button,&next)&&next.right>next.left&&
         next.left>=prev.right,L"compact navigation bounds");
   prev=next;
  }
  check(navigation::crumbs[1].end==S::npos&&field(navigation::crumbs[2].button)==L"甲",L"deep path overflow");
  auto levels=navigation::hiddenLevels();
  check(levels.size()==6&&levels.front()==181&&levels.back()==deep.size(),L"all hidden parents in order");
 }
 RECT normal{0,0,MulDiv(900,initial,96),MulDiv(600,initial,96)};
 SendMessageW(w,WM_DPICHANGED,MAKELONG(initial,initial),(LPARAM)&normal);
 SendMessageW(navigation::up,BM_CLICK,0,0);
 check(folderPrefix==deep&&selection()==vector<int>{7},L"implicit parent and child selection");
 command(navigation::Back);check(folderPrefix==deep+L"甲\\",L"back after up");
 command(navigation::shortcut({listBox,WM_SYSKEYDOWN,VK_RIGHT,1L<<29}));
 check(folderPrefix==deep&&selection()==vector<int>{7},L"forward restores parent");
 command(navigation::Back);command(navigation::shortcut({listBox,WM_XBUTTONUP,MAKEWPARAM(0,XBUTTON2)}));
 check(folderPrefix==deep,L"mouse forward");
 command(navigation::Back);SetWindowTextW(query,L"new");check(navigation::future.empty(),L"new search clears forward");
 add(L"same.txt");add(L"same.txt");
 sample->files[10].nameClash=sample->files[11].nameClash=true;
 displayArchive(sample);SetWindowTextW(query,L"same.txt");selectRow(1);sortByName();
 check(selection()==vector<int>{11},L"duplicate selection retained");
 wchar_t name[64]{};NMLVDISPINFOW info{};info.hdr.hwndFrom=listBox;info.hdr.code=LVN_GETDISPINFOW;
 info.item.mask=LVIF_TEXT;info.item.iItem=1;info.item.pszText=name;info.item.cchTextMax=64;
 SendMessageW(w,WM_NOTIFY,0,LPARAM(&info));
 check(S(name)==L"[#12] same.txt",L"duplicate original ordinal after sorting");
 add(L"Docs\\目录",true);add(L"Docs\\目录\\A&B",true);add(L"Docs\\目录\\A&B\\test.txt");
 displayArchive(sample);
 check(!IsWindowEnabled(navigation::back)&&!IsWindowEnabled(navigation::up),L"root controls");
 auto enterRow=[&](int index){
  auto row=find(visible.begin(),visible.end(),index);
  check(row!=visible.end(),L"directory visible");
  ListView_SetItemState(listBox,-1,0,LVIS_SELECTED|LVIS_FOCUSED);
  selectRow(int(row-visible.begin()));
  NMHDR click{};click.hwndFrom=listBox;click.code=NM_DBLCLK;
  SendMessageW(w,WM_NOTIFY,0,LPARAM(&click));
 };
 SetWindowTextW(query,L"dOcS");auto matches=visible;
 enterRow(12);enterRow(13);
 check(folderPrefix==L"Docs\\目录\\A&B\\"&&visible==vector<int>{14}&&
       field(navigation::crumbs[3].button)==L"A&B",L"nested archive breadcrumb");
 check(!navigation::shortcut({query,WM_KEYDOWN,VK_BACK})&&
       !navigation::shortcut({listBox,WM_XBUTTONUP,MAKEWPARAM(0,XBUTTON2)}),L"edit and forward button unaffected");
 command(navigation::shortcut({listBox,WM_KEYDOWN,VK_BACK}));
 check(folderPrefix==L"Docs\\目录\\"&&selection()==vector<int>{13},L"backspace returns to selected directory");
 command(navigation::shortcut({listBox,WM_XBUTTONUP,MAKEWPARAM(0,XBUTTON1)}));
 check(folderPrefix.empty()&&field(query)==L"dOcS"&&visible==matches&&selection()==vector<int>{12}&&
       visible.at(ListView_GetSelectionMark(listBox))==12,L"mouse back restores search and selection");
 enterRow(13);sortByName();
 SendMessageW(navigation::crumbs[1].button,BM_CLICK,0,0);
 check(folderPrefix==L"Docs\\"&&selection()==vector<int>{12},L"jump to ancestor");
 SendMessageW(w,WM_APPCOMMAND,WPARAM(listBox),MAKELPARAM(0,APPCOMMAND_BROWSER_BACKWARD));
 check(folderPrefix==L"Docs\\目录\\A&B\\",L"browser back restores nested path");
 command(navigation::shortcut({listBox,WM_SYSKEYDOWN,VK_UP,1L<<29}));
 check(folderPrefix==L"Docs\\目录\\",L"Alt+Up uses parent not search");
 busy=true;controls();command(navigation::Back);
 check(folderPrefix==L"Docs\\目录\\"&&!IsWindowEnabled(navigation::back)&&!IsWindowEnabled(navigation::up),L"busy navigation disabled");
 busy=false;controls();
 SendMessageW(navigation::crumbs[0].button,BM_CLICK,0,0);
 check(folderPrefix.empty()&&field(query).empty()&&selection()==vector<int>{0},L"root breadcrumb");
 command(navigation::shortcut({listBox,WM_SYSKEYDOWN,VK_LEFT,1L<<29}));
 check(folderPrefix==L"Docs\\目录\\",L"Alt+Left restores folder");
 for(int i=0;i<120;++i)add(L"item"+to_wstring(i));
 add(L"item000",true);add(L"item000\\child.txt");
 displayArchive(sample);SetWindowTextW(query,L"item");
 ListView_EnsureVisible(listBox,120,FALSE);
 int top=ListView_GetTopIndex(listBox);
 enterRow(135);SendMessageW(navigation::back,BM_CLICK,0,0);
 check(top>0&&ListView_GetTopIndex(listBox)==top&&selection()==vector<int>{135},L"restore scrolled search");
 enterRow(135);sortByName();command(navigation::Back);
 // 文件名排序会把子目录里的 child.txt 也排到前面，按原始条目验证焦点。
 int focused=ListView_GetNextItem(listBox,-1,LVNI_FOCUSED);
 check(focused>=0&&focused!=120&&visible.at(focused)==135&&selection()==vector<int>{135},L"back follows entry after sort");
 enterRow(135);selectRow(0);SetWindowTextW(query,L"new search");command(navigation::Back);
 check(folderPrefix==L"item000\\"&&selection()==vector<int>{136},L"back from manual search");
 displayArchive(make_shared<Archive>());command(navigation::Back);
 check(navigation::history.empty()&&field(query).empty()&&!IsWindowEnabled(navigation::back),L"history isolated by archive");
 command(CLEAR);check(folderPrefix.empty()&&!(GetWindowLongW(navigation::up,GWL_STYLE)&WS_VISIBLE),L"folder reset");
 cout<<"Back, parent, breadcrumbs, deep paths, search history and navigation shortcuts PASS"<<endl;
 cout<<"Exact folder view, long filters, full selection, sort focus and anchor PASS"<<endl;
}
void testHelpBook(){
 auto initial=appearance::dark;
 for(bool dark:{false,true}){
  appearance::dark=dark;
  helpBook::Dialog d;
  auto w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(113),nullptr,helpBook::proc,LPARAM(&d));
  check(w&&!IsWindowVisible(w)&&d.article&&d.rich,L"hidden help window");
  check(d.pages.size()>=20&&d.pages.front().title==L"常用操作"&&d.pages.front().headings.size()>=4&&
        d.pages.back().title==L"GNU GPL v3"&&d.pages.back().text.find(L"END OF TERMS AND CONDITIONS")!=S::npos,L"full help and license");
  auto style=GetWindowLongW(d.article,GWL_STYLE);
  check((style&ES_READONLY)&&!(style&(WS_HSCROLL|ES_AUTOHSCROLL)),L"read-only help with word wrap");
  SetWindowTextW(d.search,L"自动更新");
  check(field(d.article).starts_with(L"自动更新"),L"topic match before body match");
  auto wide=SendMessageW(d.article,EM_GETLINECOUNT,0,0);
  SetWindowPos(w,nullptr,0,0,d.px(510),d.px(350),SWP_NOZORDER);
  check(SendMessageW(d.article,EM_GETLINECOUNT,0,0)>wide,L"narrow help reflow");
  SetWindowTextW(d.search,L"defender");
  check(field(d.article).find(L"Defender")!=S::npos,L"case-insensitive help search");
  SetWindowTextW(d.search,L"no-such-topic-909090");
  check(field(d.article).starts_with(L"没找到")&&!SendMessageW(d.list,LB_GETCOUNT,0,0),L"empty help result");
  SendMessageW(w,WM_COMMAND,IDCANCEL,0);
  check(field(d.search).empty()&&field(d.article).starts_with(L"常用操作"),L"clear help search");
  SendMessageW(d.list,LB_SETCURSEL,d.pages.size()-1,0);
  SendMessageW(w,WM_COMMAND,MAKEWPARAM(helpBook::Topics,LBN_SELCHANGE),LPARAM(d.list));
  check(field(d.article).find(L"END OF TERMS AND CONDITIONS")!=S::npos,L"license visible in full");
  DestroyWindow(w);
 }
 appearance::dark=initial;
 cout<<"Help topics, search, license, narrow reflow and both themes PASS"<<endl;
}
#include "test_thumbnails.hpp"
#include "test_browse.hpp"
#include "test_workflow.hpp"
#include "test_languages.hpp"
void testLazyList(const vector<P>& files){
 testHelpBook();
 WNDCLASSW wc{};wc.hInstance=appInst;wc.lpfnWndProc=proc;wc.lpszClassName=L"panZipTest";
 check(RegisterClassW(&wc),L"window class");
 auto w=CreateWindowW(wc.lpszClassName,L"panZip",WS_OVERLAPPEDWINDOW,0,0,900,600,nullptr,nullptr,appInst,nullptr);
 check(w&&!IsWindowVisible(w)&&!listBox&&!query&&statusLine&&!progress,L"lazy home");
 auto scale=[&](int value){
  RECT r{0,0,MulDiv(900,value,96),MulDiv(600,value,96)};
  SendMessageW(w,WM_DPICHANGED,MAKELONG(value,value),(LPARAM)&r);
  LOGFONTW lf{};
  check(GetObjectW(body,sizeof(lf),&lf)&&lf.lfHeight==-MulDiv(14,value,96),L"font scaling");
  RECT first{},last{};GetWindowRect(welcomeOpen,&first);GetWindowRect(welcomeTasks,&last);
  check(first.right-first.left==px(160)-px(12)&&first.right<last.left&&first.bottom<last.top&&last.right<=r.right,L"button scaling");
  if(listBox){
   int x=0,y=0;
   check(ImageList_GetIconSize(ListView_GetImageList(listBox,LVSIL_SMALL),&x,&y)&&x==px(26)&&y==px(30),L"row scaling");
  }
 };
 auto initial=dpi;
 check(field(GetDlgItem(w,TEST))==L"检查完整性"&&field(GetDlgItem(w,SCAN))==L"病毒扫描",L"toolbar labels");
 // 用按钮实际字体量字宽，同时覆盖任务进行时最右侧的取消按钮。
 for(int level:{96,120,144,192}){
  RECT narrow{0,0,MulDiv(520,level,96),MulDiv(320,level,96)};
  SendMessageW(w,WM_DPICHANGED,MAKELONG(level,level),(LPARAM)&narrow);
  RECT area{};GetClientRect(w,&area);
  auto style=[](HWND b){return (GetWindowLongW(b,GWL_STYLE)&WS_VISIBLE)!=0;};
  check(!style(GetDlgItem(w,OPEN))&&!style(GetDlgItem(w,EXTRACT))&&style(GetDlgItem(w,MORE)),L"home only shows relevant tools");
  for(auto c:{welcomeOpen,welcomeNew,welcomeSearch,welcomeTasks}){
   RECT r{};GetWindowRect(c,&r);MapWindowPoints(nullptr,w,(POINT*)&r,2);
   check(style(c)&&r.left>0&&r.right<area.right&&r.top>px(40)&&r.bottom<=area.bottom-px(32),L"home actions fit above status line");
  }
  // 在有归档时测完整工具栏，保持首页不创建列表的原有约束。
  current=make_shared<Archive>();
  for(bool active:{false,true}){
   busy=active;layout();
   RECT client{};GetClientRect(w,&client);
   auto dc=GetDC(w);auto old=SelectObject(dc,body);
   LONG edge=0;
   for(auto button:buttons){
    if(!active&&GetDlgCtrlID(button)==CANCELJOB)continue;
    RECT box{};GetWindowRect(button,&box);MapWindowPoints(nullptr,w,(POINT*)&box,2);
    auto text=field(button);SIZE extent{};
    check(GetTextExtentPoint32W(dc,text.c_str(),int(text.size()),&extent)&&extent.cx<=box.right-box.left,
          L"toolbar caption clipped: "+text);
    check(edge<=box.left&&box.right<=client.right,L"toolbar overlap: "+text);
    edge=box.right;
   }
   SelectObject(dc,old);ReleaseDC(w,dc);
  }
  current.reset();busy=false;layout();
 }
 cout<<"Compact toolbar captions and cancel at 100/125/150/200% PASS"<<endl;
 for(int level:{96,120,144,192,initial})scale(level);
 RECT compact{0,0,1040,640};
 SendMessageW(w,WM_DPICHANGED,MAKELONG(192,192),(LPARAM)&compact);
 RECT left{},right{},statusArea{},lastTool{};
 GetWindowRect(welcomeOpen,&left);GetWindowRect(welcomeTasks,&right);
 GetWindowRect(statusLine,&statusArea);GetWindowRect(buttons[7],&lastTool);
 check(left.left>=0&&left.bottom<right.top&&right.bottom<statusArea.top&&lastTool.right<=compact.right,L"compact two-row layout");
 scale(initial);
 const auto& notes=currentNotes();
 check(!notes.empty()&&updateSuccess().find(notes.front())!=S::npos&&aboutText().find(updates::bulletList(notes))!=S::npos,
       L"offline release notes");
 cout<<"Local release summary after update and full offline notes in About PASS"<<endl;
 auto& update=updates::checker;
 update.offer.size=4000;update.approved=true;update.progress.reset(GetTickCount64());
 update.progress.received=2000;update.worker=jthread([]{});
 layout();SendMessageW(w,WM_TIMER,updates::progressTimer,0);
 check(status.find(L"50%")!=S::npos&&SendMessageW(progress,PBM_GETPOS,0,0)==50,L"download UI");
 busy=true;setStatus(L"解压中");showUpdateProgress();check(status==L"解压中",L"download took task status");
 busy=false;update.worker.join();update.approved=false;layout();
 busy=true;started=GetTickCount64();auto original=started;
 transferSpeed={started,0};workers=1;totalBytes=4000;doneBytes=2000;
 diskTasks::waiting=true;SendMessageW(w,WM_TIMER,1,0);
 check(status==diskTasks::message&&!transferSpeed.since&&started==original,L"queue excludes wait but keeps elapsed time");
 diskTasks::waiting=false;resumable=true;savedProgress.reusedBytes=1500;
 SendMessageW(w,WM_TIMER,1,0);
 check(status.find(L"/s")==S::npos&&transferSpeed.baseline==500&&started==original,L"resume excludes reused bytes");
 check(transferSpeed.sample(transferSpeed.since+1000,1700,false)==1200,L"speed after queue");
 doneBytes=3999;
 for(auto stage:{L"正在写入 Windows 来源标记…",L"正在保存解压结果…",L"正在扫描解压文件…"}){
  outputFiles::PhaseGuard guard;outputFiles::phase=stage;
  SendMessageW(w,WM_TIMER,1,0);
  check(status.starts_with(stage)&&status.find(L"99%")==S::npos,L"completion phase replaces percentage");
 }
 check(!outputFiles::phase,L"restore completion phase");
 busy=false;resumable=false;savedProgress.reusedBytes=0;workers=0;totalBytes=doneBytes=0;
 for(auto& file:files){
  load(file);
  U end=GetTickCount64()+10000;
  while(busy){
   MSG msg;
   if(PeekMessageW(&msg,w,FINISHED,FirstPage,PM_REMOVE))DispatchMessageW(&msg);
   else Sleep(1);
   check(GetTickCount64()<end,L"archive load timeout");
  }
  check(current&&current->file==file&&!current->files.empty(),L"open selected archive");
  if(file==files.front()){
   testLanguages(w);
   auto images=ListView_GetImageList(listBox,LVSIL_SMALL);
   int start=ImageList_GetImageCount(images);
   for(auto ext:{L".pdf",L".txt",L".csv",L".docx",L".png"}){
    check(archiveIcon(images,ext,false)==start++,L"document icon index");
   }
   resetIcons();
   auto mark=[](int col){
    HDITEMW item{};item.mask=HDI_FORMAT;
    check(Header_GetItem(ListView_GetHeader(listBox),col,&item),L"header sort state");
    return item.fmt&(HDF_SORTUP|HDF_SORTDOWN);
   };
   check(!mark(0),L"unsorted on open");
   sortColumn(0);check(mark(0)==HDF_SORTUP,L"sort ascending");
   sortColumn(0);check(mark(0)==HDF_SORTDOWN,L"sort descending");
   sortColumn(1);check(!mark(0)&&mark(1)==HDF_SORTUP,L"one sort indicator");
  }
  check(listBox&&ListView_GetItemCount(listBox)==int(current->files.size())&&Header_GetItemCount(ListView_GetHeader(listBox))==6,L"archive list");
  for(bool dark:{true,false}){
   appearance::dark=dark;appearance::apply(w);
   check(ListView_GetBkColor(listBox)==(dark?appearance::canvas:GetSysColor(COLOR_WINDOW)),L"list theme");
   auto dc=GetDC(w);
   SendMessageW(w,WM_CTLCOLOREDIT,(WPARAM)dc,(LPARAM)query);
   check(GetBkColor(dc)==appearance::color(RGB(255,255,255),appearance::canvas)&&GetTextColor(dc)!=GetBkColor(dc),L"edit theme");
   ReleaseDC(w,dc);
  }
  for(int level:{144,192,96,initial})scale(level);
  SetWindowTextW(query,L"no-such-file");check(!ListView_GetItemCount(listBox),L"filter");
  command(CLEAR);check(!current&&visible.empty()&&visible.capacity()==0&&iconCache.empty()&&GetWindowTextLengthW(query)==0,L"home again");
 }
 testDropIn(w,files.front().parent_path());
 testThumbnails(w,files.front().parent_path());
 testFolderView(w);
 testListActions(w,files.front().parent_path());
 testBrowse(w,files.front().parent_path());
 testDragOut(w,files.front().parent_path());
 testFirstPage(w,files);
 cout<<"DPI 100/125/150/200, dark/light, hidden home, ZIP/7Z/RAR lazy file list, filter, close and reopen PASS"<<endl;
}
void testEngineCleanup(const P& root){
 auto saved=engineDir;
 P folder;jthread release;
 {
  Stage stage(root);stage.containsEngine=true;folder=stage.path;engineDir=folder;
  auto file=folder/L"component";ofstream(file)<<"test";
  HANDLE h=CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
  check(h!=INVALID_HANDLE_VALUE,L"lock component");
  release=jthread([h]{Sleep(45);CloseHandle(h);});
 }
 release.join();engineDir=saved;
 check(!fs::exists(folder),L"temporary component cleanup");
 cout<<"Temporary engine lock cleanup PASS"<<endl;
}
void testExplorerJobs(const P& root){
 TestRegistry registry;
 P dir=root/L"右键任务";fs::create_directory(dir);
 auto src=dir/L"月报.csv";ofstream(src)<<"abc";
 auto run=[&](S arg,P file){
  check(runApp(appInst,SW_HIDE,{arg,file.wstring()})==0,L"shell task");
  check(shellTask&&!busy&&!task.joinable()&&!IsWindow(win)&&!current&&!listBox&&buttons.empty(),L"shell task must exit without browser");
 };
 for(auto [arg,ext]:vector<pair<S,S>>{{L"/zip",L".zip"},{L"/7z",L".7z"},{L"/targz",L".tar.gz"}}){
  run(arg,src);
  unpack(inspect(dir/(L"月报"+ext)),{},true);
 }
 {
  menu::Presets saved;saved.count=2;
  auto backup=dir/L"归档";fs::create_directory(backup);
  auto& save=saved.data[0];wcscpy(save.title,L"备份报表");
  save.location=menu::Chosen;save.position=0;save.verify=1;
  check(backup.native().size()<size(save.folder),L"preset target length");
  wcscpy(save.folder,backup.c_str());
  auto& expand=saved.data[1];wcscpy(expand.title,L"解压到同名目录");
  expand.action=menu::Folder;expand.position=1;
  check(menu::writePresets(saved),L"save shell shortcuts");
  run(menu::argument(saved.revision,0),src);
  run(menu::argument(saved.revision,1),backup/L"月报.zip");
  check(fs::file_size(backup/L"月报/月报.csv")==3,L"shell shortcuts open no main window");
 }
 for(S arg:{L"/here",L"/folder",L"/unpack"}){
  auto out=dir/arg.substr(1);fs::create_directory(out);
  fs::copy_file(dir/L"月报.zip",out/L"数据.zip");
  const string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
  ofstream(out/L"数据.zip:Zone.Identifier",ios::binary)<<mark;
  run(arg,out/L"数据.zip");
  auto result=(arg==L"/folder"?out/L"数据":out)/L"月报.csv";
  auto marked=[&]{
   ifstream in(P(result.native()+L":Zone.Identifier"),ios::binary);
   return string(istreambuf_iterator<char>(in),{})==mark;
  };
  check(fs::file_size(result)==3&&marked()&&!resumable,L"shell output and Windows zone");
  // 先在重名对话框取消，模拟同目录内已有进度，再通过真实右键参数继续。
  auto archive=inspect(out/L"数据.zip");
  auto mode=menu::parse(arg);
  resumeZip::Progress progress;
  try{resumeZip::run(archive,out,progress,mode,[](auto&){return outputFiles::Cancel;});}
  catch(const S&){if(!cancelTask)throw;}
  check(cancelTask&&fs::exists(resumeZip::workspace(archive.file,out)),L"persistent shell job");
  cancelTask=false;
  fs::rename(mode==menu::Folder?result.parent_path():result,out/L"first");
  run(arg,archive.file);
  check(resumable&&savedProgress.reused==1&&fs::file_size(result)==3&&marked()&&
        !fs::exists(resumeZip::workspace(archive.file,out)),L"automatic shell resume");
 }
 win=CreateDialogW(appInst,MAKEINTRESOURCEW(110),nullptr,shellTaskProc);
 check(win&&!IsWindowVisible(win)&&statusLine&&progress,L"hidden progress");
 begin(L"压缩",[](Result&){while(!cancelTask)Sleep(1);checkpoint();});
 SendMessageW(win,WM_COMMAND,IDCANCEL,0);
 check(cancelTask&&!IsWindowEnabled(GetDlgItem(win,IDCANCEL)),L"shell cancel");
 MSG msg;
 while(GetMessageW(&msg,nullptr,0,0)>0)DispatchMessageW(&msg);
 check(!busy&&!task.joinable()&&!IsWindow(win),L"cancel exits");
 cancelTask=shellTask=false;win=statusLine=progress=nullptr;
 cout<<"Explorer quick pack, extract, cancel and automatic exit PASS"<<endl;
}
#include "test_pack_options.hpp"
#include "test_encoding_preview.hpp"
#include "test_presets.hpp"
void testPacking(const P& root){
 namespace p=packing;
 TestRegistry registry;
 P dir=root/L"报表";fs::create_directory(dir);
 vector<P> files={dir/L"一月.csv",dir/L"二月.csv"};
 ofstream(files[0])<<"abc";ofstream(files[1])<<"defg";
 p::Dialog d{files};
 HWND w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(107),nullptr,p::dialogProc,(LPARAM)&d);
 check(w&&!IsWindowVisible(w)&&d.suffix()==L".zip"&&d.level()==3,L"pack dialog");
 auto set=[&](int id,const wchar_t* value){SetDlgItemTextW(w,id,value);};
 auto click=[&](int id){SendDlgItemMessageW(w,id,BM_CLICK,0,0);};
 auto rejected=[&]{try{d.accept();}catch(const S&){return true;}return false;};
 d.select(p::Format,4);d.command(p::Format,CBN_SELCHANGE);
 check(field(d.control(p::Name))==L"报表.tar.gz",L"format");
 set(p::Name,L"春季.zip");d.command(p::Name,EN_KILLFOCUS);
 check(d.suffix()==L".zip",L"typed suffix");
 click(p::Recommend);
 check(d.level()==5&&field(d.control(p::Name))==L"春季.7z",L"recommend");
 check(p::suggest({L"test.jpg"},false).choice.level==0&&p::suggest({L"a.sh"},false).choice.suffix==L".tar.gz",L"file types");
 click(p::More);click(p::Encrypt);
 set(1101,L"dummy");set(1103,L"different");check(rejected(),L"password mismatch");
 d.chooseFormat({L".tar.gz",3});
 check(!IsWindowEnabled(d.control(IDOK))&&rejected(),L"no silent downgrade");
 click(p::Encrypt);click(p::Recommend);set(p::Volume,L"0");check(rejected(),L"zero volume");
 set(p::Volume,L"");click(p::Separate);
 check(field(d.control(p::Preview)).find(L"一月.7z")!=S::npos,L"preview");
 d.accept();DestroyWindow(w);
 check(d.plan.separate&&!d.plan.key&&p::preference().suffix==L".7z"&&p::preference().level==5,L"remember");
 p::remember({},false);check(p::preference().suffix==L".zip",L"forget");
 Result result;
 packing::Plan single{dir/L"单包.zip"};
 packPlan(files,single,result,false);
 check(!result.opened&&inspect(result.path).bytes==7,L"Explorer skips browsing");
 packPlan(files,single,result);
 check(result.opened&&result.opened->bytes==7,L"desktop still browses");
 packPlan(files,d.plan,result);packPlan(files,d.plan,result);
 check(result.error.empty()&&inspect(dir/L"一月.7z").bytes==3&&inspect(dir/L"二月 (2).7z").bytes==4,L"separate");
 check(quickPack(files,false,true)==dir/L"报表.tar.gz",L"quick tar.gz");
 P data=root/L"large.bin";ofstream(data,ios::binary)<<string(2200000,'v');
 for(S ext:{L".zip",L".7z"}){
  auto create=[&]{return pack({data},root/(L"part"+ext),false,{},PackOptions{0,1});};
  auto first=create(),again=create();
  check(first.parent_path()!=again.parent_path()&&first.filename()==L"part"+ext+L".001"&&
        fs::file_size(first)==1048576&&fs::exists(first.parent_path()/(L"part"+ext+L".003")),L"volume group");
  success(engine({L"t",L"--",first.wstring()}));
  auto second=first.parent_path()/(L"part"+ext+L".002"),third=first.parent_path()/(L"part"+ext+L".003");
  auto parts=volumes::group({third,first,second,again});
  check(parts==vector<P>{first,again}&&menu::archive(second),L"group split parts");
  auto archive=inspect(third);
  check(archive.file==first&&volumes::stem(archive)==L"part",L"find first part");
  unpack(archive,root,true);unpack(inspect(again),root,true);
  auto last=again.parent_path()/(L"part"+ext+L".003");
  fs::remove(last);bool tail=false;
  try{inspect(again);}catch(const S& e){tail=e.find(L"末卷")!=S::npos;}
  check(tail,L"incomplete last volume");
  fs::remove(second);bool gap=false;
  try{inspect(first);}catch(const S& e){gap=e.find(L".002")!=S::npos;}
  check(gap,L"missing middle volume");
  fs::remove(first);bool missing=false;
  try{inspect(third);}catch(const S& e){missing=e.find(L".001")!=S::npos;}
  check(missing,L"missing first volume");
 }
 vector<pair<int,S>> tools={{CLEAR,L"close"},{CPAUTO,L"encoding"},{CUSTOM_MENU,L"customize"}};
 auto menuHandle=buildMenu(tools);
 check(GetMenuItemCount(menuHandle)==1&&GetMenuItemID(menuHandle,0)==CUSTOM_MENU,L"home menu");
 DestroyMenu(menuHandle);
 current=make_shared<Archive>();current->cp=65001;
 menuHandle=buildMenu(tools);auto codes=GetSubMenu(menuHandle,1);
 auto utf=GetMenuState(codes,CPUTF,MF_BYCOMMAND);
 check(GetMenuItemCount(codes)==7&&utf!=UINT(-1)&&(utf&MF_CHECKED),L"encoding menu");
 DestroyMenu(menuHandle);current.reset();
 menuEditor::Dialog editor;
 w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(108),nullptr,menuEditor::dialogProc,(LPARAM)&editor);
 check(w&&editor.list&&!IsWindowVisible(w),L"menu editor");
 ListView_SetCheckState(editor.list,0,FALSE);editor.command(menuEditor::Down);
 check(editor.order[1]==(menu::Open|menu::hidden)&&editor.selected()==1,L"move hidden");
 editor.command(menuEditor::Up);editor.command(menuEditor::Reset);editor.read();
 check(editor.order==menu::defaults(),L"reset order");
 testPresets(editor,files,root);
 DestroyWindow(w);
 cout<<"Compression dialog, preferences, separate archives, ZIP/7Z volumes and menu editor PASS"<<endl;
}
void writeTestEntries(const P& path,const vector<pair<string,string>>& entries);
void testIndexDialog(const P& root){
 namespace s=archiveSearch;
 auto source=root/L"index-gui",name=root/L"demo.txt";fs::create_directory(source);ofstream(name)<<"text";
 pack({name},source/L"demo.zip");
 s::Dialog d;
 HWND w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(105),nullptr,s::dialogProc,(LPARAM)&d);
 check(w&&d.list&&!IsWindowVisible(w)&&!IsDlgButtonChecked(w,s::Cache),L"index UI opt-in");
 SetDlgItemTextW(w,s::Folder,source.c_str());SetDlgItemTextW(w,s::Term,L"demo.txt");
 CheckDlgButton(w,s::Cache,BST_CHECKED);
 auto run=[&](int count=1){
  d.start(IDOK);U end=GetTickCount64()+15000;
  while(d.operation){
   MSG msg;
   if(PeekMessageW(&msg,w,0,0,PM_REMOVE))DispatchMessageW(&msg);else Sleep(1);
   if(GetTickCount64()>end){cancelTask=true;throw S(L"index timeout");}
  }
  check(d.rows.size()==size_t(count)&&ListView_GetItemCount(d.list)==count,L"search dialog count");
 };
 run();check(d.stats.indexed==1&&!d.stats.reused&&s::hasIndex(),L"index build");
 run();check(d.stats.reused==1,L"index reuse");
 writeTestEntries(source/L"two.zip",{{"same.txt","old"},{"same.txt","new"}});
 SetDlgItemTextW(w,s::Term,L"same.txt");
 for(int round=0;round<2;++round){
  run(2);check(d.stats.reused==unsigned(round+1),L"reuse duplicate names");
  for(int i=0;i<2;++i){
   wchar_t label[64]{};LVITEMW item{};item.iItem=i;item.mask=LVIF_TEXT;item.pszText=label;item.cchTextMax=64;
   d.display(item);
   check(label==L"[#"+to_wstring(i+1)+L"] same.txt",L"indexed duplicate label");
   auto hit=d.rows.at(i);auto a=s::reopen(hit);s::uniqueEntry(a,hit);
   Preview p;preview(a,a.files.at(hit.index),p);
   check(p.text==(i?L"new":L"old"),L"indexed duplicate preview");
  }
 }
 SendDlgItemMessageW(w,s::NameLabel,CB_SETCURSEL,1,0);d.hint();
 check(!IsWindowEnabled(GetDlgItem(w,s::Cache)),L"no content cache");
 d.command(s::ClearIndex);check(!s::hasIndex()&&!IsDlgButtonChecked(w,s::Cache),L"clear search cache");
 DestroyWindow(w);cout<<"Search dialog, opt-in, refresh, cached duplicate labels, content mode and clear PASS"<<endl;
}
void testComparison(const P& root){
 namespace d=archiveDiff;
 auto source=root/L"compare-src";fs::create_directories(source);
 auto f=source/L"changed.txt",g=source/L"same.txt";
 ofstream(f)<<"old";ofstream(g)<<"same";
 auto one=pack({f,g},root/L"compare-v1.zip");
 ofstream(f)<<"new";
 auto two=pack({f,g},root/L"compare-v2.zip");
 d::Dialog dialog;
 HWND w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(112),nullptr,d::dialogProc,(LPARAM)&dialog);
 check(w&&dialog.list&&!IsWindowVisible(w),L"compare dialog");
 auto wait=[&]{
  U end=GetTickCount64()+15000;
  while(dialog.operation){
   MSG msg;
   if(PeekMessageW(&msg,w,0,0,PM_REMOVE))DispatchMessageW(&msg);else Sleep(1);
   if(GetTickCount64()>end){cancelTask=true;throw S(L"compare timeout");}
  }
 };
 SetDlgItemTextW(w,d::Old,one.c_str());SetDlgItemTextW(w,d::Newer,two.c_str());
 dialog.start(IDOK);wait();
 check(dialog.result&&dialog.result->counts[d::Modified]==1&&dialog.result->counts[d::Same]==1&&ListView_GetItemCount(dialog.list)==1,L"compare changes");
 CheckDlgButton(w,d::Changes,BST_UNCHECKED);dialog.command(d::Changes);
 check(ListView_GetItemCount(dialog.list)==2,L"show identical");
 dialog.start(d::Extract,root/L"diff-out");wait();
 check(fs::exists(dialog.saved/f.filename())&&!fs::exists(dialog.saved/g.filename()),L"compare export");
 check(undo::apply(localData::load(undo::journal())).removed==1&&!fs::exists(dialog.saved),L"undo compare export");
 Entry a,b;a.size=b.size=9;
 check(d::classify(a,b)==d::Uncertain,L"unknown CRC");
 auto original=fs::last_write_time(one);
 fs::rename(one,root/L"previous.zip");fs::copy_file(root/L"previous.zip",one);fs::last_write_time(one,original);
 bool rejected=false;
 try{dialog.result->extract(root/L"diff-replaced");}catch(const S&){rejected=true;}
 check(rejected&&!fs::exists(root/L"diff-replaced"),L"compare changed source");
 dialog.command(d::Swap);
 check(!dialog.result&&field(GetDlgItem(w,d::Old))==two.native()&&!IsWindowEnabled(GetDlgItem(w,d::Extract)),L"comparison invalidate");
 dialog.start(IDOK);dialog.command(d::Stop);wait();
 check(!dialog.result&&!cancelTask,L"cancel comparison");
 DestroyWindow(w);
 cout<<"Compare dialog, delta extraction, changed source, unknown CRC and cancel PASS"<<endl;
}
void testUndo(const P& root){
 using namespace undo;
 IsolatedUndoHistory isolated(root);
 {
  // 跨过一个整批，验证目录顺序、逐文件身份以及未提交时回滚。
  auto folder=root/L"many",target=root/L"saved";
  fs::create_directories(folder/L"nested");
  for(int i=0;i<2050;++i)ofstream(folder/L"nested"/to_wstring(i))<<i;
  Session session(L"many.zip");
  {
   Pending pending(folder,target);
   const auto& entries=session.record.items;
   check(!session.disabled&&entries.size()==2052&&entries[0].dest==target&&
         entries[1].dest==target/L"nested",L"large undo order");
   for(size_t i=2;i<entries.size();++i){
    const auto& item=entries[i];
    auto file=folder/item.dest.lexically_relative(target);
    check(!item.stamp.directory()&&item.stamp.same(snapshot(file)),L"undo identity after batching");
   }
  }
  check(session.record.items.empty(),L"uncommitted undo batch rollback");
  vector<Capture> batch;
  for(size_t i=0;i<300;++i)batch.push_back({i,folder/L"nested"/to_wstring(i)});
  vector<Item> stamps(batch.size());
  captureFiles(stamps,batch,4);
  for(auto& file:batch)check(stamps[file.index].stamp.same(snapshot(file.path)),L"parallel undo identity");
  fs::create_hard_link(folder/L"nested"/L"9",root/L"extra-link");
  bool rejectedBatch=false;
  try{captureFiles(stamps,batch,4);}catch(const S&){rejectedBatch=true;}
  check(rejectedBatch,L"parallel undo rejects hard links");
  Pending unsafe(folder,target);
  check(session.disabled&&session.record.items.empty(),L"reject unsafe undo batch");
 }

 auto src=root/L"undo-src",dst=root/L"undo-output";
 fs::create_directories(src/L"子目录");fs::create_directory(dst);
 for(auto file:{L"unchanged",L"edited",L"linked",L"swapped",L"子目录/keep"})ofstream(src/file)<<"original";
 auto packed=pack({src},root/L"undo.zip");
 ofstream(root/L"undo.zip:Zone.Identifier",ios::binary)<<"[ZoneTransfer]\r\nZoneId=3\r\n";
 auto tree=inspect(packed);
 auto recent=[](){return localData::load(journal());};
 auto run=[&](){Session log(tree.file.filename().native());return unpack(tree,dst);};
 auto fresh=run();auto first=recent();
 check(!first.empty()&&Record::decode(first).items.size()==7,L"undo inventory");
 check(apply(first).removed==5&&!fs::exists(fresh)&&recent().empty(),L"undo directory");
 auto a=run();first=recent();
 auto previous=fs::last_write_time(a/L"edited");
 Sleep(5);ofstream(a/L"edited")<<"modified";fs::last_write_time(a/L"edited",previous);
 fs::create_hard_link(a/L"linked",dst/L"link");
 fs::rename(a/L"swapped",dst/L"prior");ofstream(a/L"swapped")<<"original";
 ofstream(a/L"用户文件")<<"keep";
 auto result=apply(first);
 check(result.removed==2&&result.kept==4&&fs::exists(a/L"用户文件")&&fs::exists(a/L"edited")&&fs::exists(a/L"linked")&&
       fs::exists(a/L"swapped")&&!fs::exists(a/L"unchanged")&&!fs::exists(a/L"子目录"),L"undo skips changed files");
 auto b=run();first=recent();auto c=run();auto second=recent();
 bool rejected=false;
 try{apply(first);}catch(const S&){rejected=true;}
 check(rejected&&recent()==second&&fs::exists(b)&&fs::exists(c),L"journal replaced before confirmation");
 undo::apply(second,true);check(Record::decode(recent()).items.front().dest==b&&fs::exists(c),L"forget newest only");undo::apply(recent(),true);
 auto replace=pack({src/L"edited"},root/L"replace.zip");
 ofstream(root/L"replace.zip:Zone.Identifier",ios::binary)<<"[ZoneTransfer]\r\nZoneId=3\r\n";
 auto one=inspect(replace);
 auto path=dst/L"edited",backup=dst/L"edited.panZip.bak";
 ofstream(path)<<"before";
 auto overwrite=[&](){
  Session log(L"replace.zip");
  return unpack(one,dst,false,{},false,false,{},menu::Smart,[](auto&){return outputFiles::Replace;});
 };
 check(overwrite()==path&&fs::file_size(path)==8&&fs::file_size(backup)==6,L"backup on replace");
 check(ifstream(dst/L"edited:Zone.Identifier").good()&&!ifstream(dst/L"edited.panZip.bak:Zone.Identifier").good(),L"mark only replacement");
 auto restored=apply(recent());
 check(restored.restored==1&&fs::file_size(path)==6&&!fs::exists(backup)&&!fs::exists(dst/L".panZip-undo.tmp"),L"restore original");
 check(!ifstream(dst/L"edited:Zone.Identifier").good(),L"restore unmarked original");
 {
  Stage workspace(root,320);
  auto folder=recordPath(workspace.path);
  auto longFile=folder/(S(243,L'w')+L"\U0001F331123456.txt");
  auto oldFile=folder/(S(243,L'w')+L".panZip.bak");
  auto input=workspace.path/L"incoming";
  ofstream(ioPath(longFile))<<"original";
  for(bool extended:{false,true}){
   if(extended)ofstream(ioPath(oldFile))<<"older";
   auto expectedBackup=extended?folder/(S(240,L'w')+L" (2).panZip.bak"):oldFile;
   ofstream(input)<<"new";
   ofstream(P(motw::streamPath(input)),ios::binary)<<"[ZoneTransfer]\r\nZoneId=3\r\n";
   auto dest=extended?ioPath(longFile):longFile;
   {
    Session log(L"long.zip");
    auto saved=outputFiles::save(one,input,dest,[&](const auto& conflict){
     check(conflict.canReplace&&conflict.path==dest,L"long replacement prompt");
     return outputFiles::Replace;
    });
    check(saved==dest&&!log.disabled,L"long replacement record");
   }
   auto journalData=recent();auto record=Record::decode(journalData);
   check(record.items.size()==1&&record.items[0].dest==longFile&&record.items[0].backup==expectedBackup&&
         fs::file_size(ioPath(expectedBackup))==8&&fs::file_size(ioPath(longFile))==3&&
         ifstream(P(motw::streamPath(longFile))).good(),L"long backup, shortened name and mark");
   auto outcome=apply(journalData);
   check(outcome.restored==1&&!outcome.kept&&fs::file_size(ioPath(longFile))==8&&
         !fs::exists(ioPath(expectedBackup))&&!ifstream(P(motw::streamPath(longFile))).good(),L"long undo restores unmarked original");
   if(extended)check(fs::file_size(ioPath(oldFile))==5,L"preserve older backup");
  }
  fs::create_directory(input);
  auto branch=S(194,L'x');
  fs::create_directory(input/branch);ofstream(input/branch/L"deep.txt")<<"data";
  auto dest=folder/L"long-tree";
  {Session log(L"tree.zip");outputFiles::save(one,input,dest,{});}
  auto outcome=apply(recent());
  check(outcome.removed==1&&!outcome.kept&&!fs::exists(dest),L"undo deep descendants");
  cout<<"Long replacement, backup, restore, nested undo and origin PASS"<<endl;
 }
 for(int attempt=0;attempt<64;attempt++){
  bool swapped=false;
  auto sum=[&](){Handle h(fileIdentity::open(path));return fileIdentity::checksum(h,6);};
  auto oldSum=sum();
  Session log(L"replace.zip");
  try{unpack(one,dst,false,{},false,false,{},menu::Smart,[&](auto&){
   auto previous=fs::last_write_time(path);
   ofstream(path)<<(attempt%2?"before":"newnew");fs::last_write_time(path,previous);
   return outputFiles::Replace;
  });}catch(const S&){swapped=true;}
  check(swapped&&!fs::exists(backup)&&fs::file_size(path)==6&&sum()!=oldSum,L"reject concurrent change on replace");
 }
 cout<<"64 same-size concurrent edits with original time restored PASS"<<endl;
 overwrite();ofstream(backup)<<"changed";
 check(apply(recent()).kept==1&&fs::file_size(path)==8&&fs::file_size(backup)==7,L"preserve modified backup");
 ofstream(backup)<<"third";
 overwrite();
 check(fs::file_size(backup)==5&&apply(recent()).restored==1&&fs::file_size(backup)==5,L"do not replace existing backup");
 overwrite();ofstream(journal())<<"corrupt";
 rejected=false;try{recent();}catch(const S&){rejected=true;}
 check(rejected&&fs::file_size(path)==8,L"reject corrupt journal");
 fs::remove(journal());
 cout<<"Undo, changed files, hardlinks, restore, stale and corrupt records PASS"<<endl;
}
void testSelectedDirectories(){
 auto saved=current;
 current=make_shared<Archive>();
 for(const auto* name:{L"dir\\a",L"dir2\\a",L"dir",L"dir\\b",L"dir\\b\\c",L"dir\\b-1",L"other",L"目录",L"目录\\图",L"DIR\\d"}){
  Entry e;e.name=name;e.dir=e.name==L"dir"||e.name==L"dir\\b"||e.name==L"目录";current->files.push_back(std::move(e));
 }
 check(expanded({7,3,6,2,7})==vector<int>({0,2,3,4,5,6,7,8}),L"selected roots, nested, prefix and order");
 check(expanded({3})==vector<int>({3,4})&&expanded({1,0,0})==vector<int>({0,1})&&expanded({}).empty(),L"selected single and files");
 current=saved;
 cout<<"Selected directory expansion PASS"<<endl;
}
// 在磁盘上无法同时创建这些同名条目，直接写 ZIP 目录构造测试样本。
void writeTestEntries(const P& path,const vector<pair<string,string>>& entries){
 ofstream out(path,ios::binary);zipWriter::Records writer{out};
 vector<zipWriter::File> items;U pos=0;
 for(auto& [name,data]:entries){
  auto& f=items.emplace_back();f.name=name;f.offset=pos;
  if(name.ends_with('/'))f.attr=FILE_ATTRIBUTE_DIRECTORY;
  else{
   f.data=data;f.packed=f.size=data.size();
   f.crc=libdeflate_crc32(0,data.data(),data.size());
  }
  pos+=writer.header(f,false)+f.size;out<<f.data;
 }
 writer.finish(items,pos);
}
void testDuplicateEntries(const P& root){
 auto saved=current;
 const string zone="[ZoneTransfer]\r\nZoneId=3\r\n";
 auto read=[](const P& path){
  ifstream in(path,ios::binary);check(bool(in),L"missing duplicate output");
  return string(istreambuf_iterator<char>(in),{});
 };
 for(S ext:{L".zip",L".zipx"}){
  Stage stage(root);auto file=stage.path/(L"clashes"+ext);
  writeTestEntries(file,{{"note.txt","old"},{"note.txt","new"},{"note (2).txt","reserved"},
    {"NOTE.TXT","case"},{"Docs/",""},{"docs/item.txt","two"},{"docs/",""},{"Docs/item.txt","one"}});
  ofstream(P(file.native()+L":Zone.Identifier"),ios::binary)<<zone;
  current=make_shared<Archive>(inspect(file));const auto& a=*current;
  check(a.nameClashes&&a.files.size()==8&&!resumeZip::supported(a),L"ambiguous resume");
  Preview p;preview(a,a.files[1],p);check(p.text==L"new",L"duplicate preview by index");
  archiveSearch::Stats stats;vector<archiveSearch::Hit> hits;
  archiveSearch::scan(stage.path,L"NEW",false,stats,[&](auto h){hits.push_back(h);},true);
  check(hits.size()==1&&hits.front().index==1&&!stats.skipped,L"duplicate content search");
  auto opened=archiveSearch::reopen(hits.front());archiveSearch::uniqueEntry(opened,hits.front());
  auto extracted=unpack(opened,stage.path/L"one",false,{1},false,false);
  check(extracted.filename()==L"note.txt"&&read(extracted)=="new",L"duplicate single output");
  auto drag=[&](vector<int> chosen,const map<S,string>& expected){
   vector<P> paths;
   bool sent=dragOut::prepare(a,chosen,expanded(chosen),[&](auto& items){
    paths=shellDropPaths(items);map<S,string> actual;
    for(auto& path:paths){
     auto item=fs::is_directory(path)?path/L"item.txt":path;
     check(read(P(item.native()+L":Zone.Identifier"))==zone,L"duplicate drag origin");
     check(actual.emplace(path.filename().native(),read(item)).second,L"duplicate shell path");
    }
    return actual==expected;
   });
   check(sent&&!paths.empty()&&!fs::exists(paths.front()),L"ambiguous drag contents or cleanup");
  };
  drag({1},{{L"note.txt","new"}});
  drag({1,3},{{L"note.txt","new"},{L"NOTE (2).TXT","case"}});
  drag({3,1,2,0},{{L"note.txt","old"},{L"note (2).txt","reserved"},{L"note (3).txt","new"},{L"NOTE (4).TXT","case"}});
  drag({4,6},{{L"Docs","one"},{L"docs (2)","two"}});
  bool limited=false;
  try{unpack(a,stage.path/L"ambiguous",false,{1},true,false);}catch(const S& err){limited=err.find(L"同名")!=S::npos;}
  check(limited&&fs::is_empty(stage.path/L"ambiguous"),L"compatibility selection leaked another entry");
  auto both=unpack(a,stage.path/L"compat",false,{0,1},true,false);
  check(read(both/L"note.txt")=="old"&&read(both/L"note_1.txt")=="new",L"compatibility duplicates");
  bool rejected=false;
  try{modify(a,Edit::Delete,{L"note.txt"});}catch(const S&){rejected=true;}
  check(rejected&&!fs::exists(file.native()+L".bak"),L"ambiguous edit");
 }
 current=saved;
 cout<<"Duplicate ZIP and ZIPX selection, preview, search, drag, numbered names and origin PASS"<<endl;
}
void testImplicitFolders(const P& root){
 auto saved=current;
 const string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
 auto read=[](const P& path){
  ifstream src(path,ios::binary);check(bool(src),L"implicit folder file missing");
  return string(istreambuf_iterator<char>(src),{});
 };
 for(S ext:{L".zip",L".zipx",L".jar",L".7z",L".tar"}){
  Stage stage(root);auto file=stage.path/(L"parents"+ext);
  vector<pair<string,string>> sample={{"root/",""},{"root/Docs/x/one.txt","1"},{"root/docs/y/two.txt","2"},
                                      {"root/docs (2)/keep.txt","keep"},{"root/demo","file"},{"root/demo/leaf.txt","leaf"}};
  if(ext==L".7z"||ext==L".tar"){
   vector<P> sources{stage.path/L"root"};fs::create_directory(sources.front());
   vector<S> rename={L"rn",L"-ssc",L"--",file.native()};
   for(size_t i=1;i<sample.size();++i){
    auto name=to_wstring(i);
    sources.push_back(stage.path/name);ofstream(sources.back(),ios::binary)<<sample[i].second;
    rename.push_back(name);rename.push_back(decode(sample[i].first));
   }
   if(ext==L".tar"){
    vector<tarStream::File> files;
    check(zipWriter::collect(sources,files)&&files.size()==sample.size(),L"test TAR sources");
    for(size_t i=0;i<files.size();++i)files[i].name=sample[i].first;
    ofstream out(file,ios::binary);
    tarStream::writeTar(files,[&](auto data,DWORD n){out.write(reinterpret_cast<const char*>(data),n);});
   }else{
    success(engine({L"a",L"-ms=on",L"--",file.native(),L"root",L"1",L"2",L"3",L"4",L"5"},false,stage.path));
    success(engine(std::move(rename),false,stage.path));
   }
  }else writeTestEntries(file,sample);
  ofstream(P(file.native()+L":Zone.Identifier"),ios::binary)<<mark;
  current=make_shared<Archive>(inspect(file));const auto& a=*current;
  if(ext==L".tar")check(a.tar,L"expected native TAR");
  else if(ext==L".7z")check(bool(a.seven),L"expected native 7Z");
  else check(a.zipComment.has_value(),L"expected direct ZIP directory");
  check(a.folderClashes&&!a.nameClashes&&!resumeZip::supported(a),L"implicit directory conflict");
  auto verify=[&](const P& folder){
   return read(folder/L"Docs/x/one.txt")=="1"&&read(folder/L"docs (3)/y/two.txt")=="2"&&
          read(folder/L"docs (2)/keep.txt")=="keep"&&read(folder/L"demo")=="file"&&
          read(folder/L"demo (2)/leaf.txt")=="leaf"&&read(folder/L"demo (2)/leaf.txt:Zone.Identifier")==mark;
  };
  check(verify(unpack(a,stage.path/L"all",false,{},false,false)),L"implicit directories extracted");
  bool copied=dragOut::prepare(a,{0},expanded({0}),[&](auto& items){
   auto paths=shellDropPaths(items);
   return paths.size()==1&&paths[0].filename()==L"root"&&verify(paths[0]);
  });
  check(copied,L"implicit directory drag");
  copied=dragOut::prepare(a,{2},{2},[&](auto& items){
   auto paths=shellDropPaths(items);
   return paths.size()==1&&paths[0].filename()==L"two.txt"&&read(paths[0])=="2";
  });
  check(copied,L"single item from case-only implicit folder");
  check(read(unpack(a,stage.path/L"only",false,{4},false,false)/L"demo")=="file",L"implicit parent selected as a file");
  if(a.tar)continue;
  auto compat=unpack(a,stage.path/L"compat",false,{4},true,false);
  check(read(compat/L"demo")=="file"&&distance(fs::directory_iterator(compat),fs::directory_iterator{})==1,
        L"compat selected an extra subtree");
  bool stopped=false;
  try{unpack(a,stage.path/L"conflict",false,{4,5},true,false);}catch(const S&){stopped=true;}
  check(stopped&&fs::is_empty(stage.path/L"conflict"),L"compat omitted a selected subtree");
 }
 current=saved;
 Archive mixed;
 for(auto name:{L"docs",L"DOCS",L"docs\\a",L"docs\\b",L"elsewhere"}){
  mixed.files.emplace_back().name=name;
 }
 archiveNames::inspect(mixed,true);
 check(mixed.nameClashes&&mixed.folderClashes&&mixed.files[0].alsoParent&&mixed.files[1].alsoParent&&
       !mixed.files[2].alsoParent&&!mixed.files[4].alsoParent,L"mixed explicit and implicit parents");
 cout<<"Implicit ZIP, ZIPX, JAR, 7Z and TAR directories, full extraction, drag, selection and origin PASS"<<endl;
}
void testExactArchiveNames(const P& root){
 {
  Stage dir(root,340);
  auto file=undo::recordPath(dir.path)/(S(251,L'w')+L".zip");
  S entry=S(230,L'f')+L".txt";
  writeTestEntries(ioPath(file),{{"old.txt","original"},{utf8(entry),"hi"}});
  auto backup=modify(inspect(file),Edit::Rename,{L"old.txt",L"new.txt"});
  auto contains=[](const Archive& a,const S& name,U size){
   return any_of(a.files.begin(),a.files.end(),[&](const Entry& e){return e.name==name&&e.size==size;});
  };
  check(backup.filename().native().size()<=255&&backup.extension()==L".bak"&&
        contains(inspect(backup),L"old.txt",8)&&contains(inspect(file),L"new.txt",8),L"long archive rename and backup");
  auto second=replaceText(inspect(file),entry,"after");
  check(second!=backup&&contains(inspect(second),entry,2)&&contains(inspect(file),entry,5)&&
        contains(inspect(backup),L"old.txt",8),L"long archive writeback and numbered backup");
  cout<<"Long archive rename, text writeback and both backups PASS"<<endl;
 }
 Stage tmp(root);
 auto file=tmp.path/L"case.zipx";
 writeTestEntries(file,{{"Docs/",""},{"Docs/normal.txt","2"},{"docs/left.txt","3"},
                        {"Docs/docs/in.txt","4"},{"docs/down.txt","5"},{"Docs2/out.txt","6"}});
 auto saved=current;
 current=make_shared<Archive>(inspect(file));
 check(!current->fast&&current->files.size()==6&&current->files[0].dir,L"case archive");
 auto chosen=expanded({0});check(chosen==vector<int>({0,1,3}),L"case-sensitive selection");
 bool copied=dragOut::prepare(*current,{0},chosen,[](auto& items){
  auto paths=shellDropPaths(items);
  if(paths.size()!=1)return false;
  const auto& dir=paths.front();
  return fs::exists(dir/L"normal.txt")&&fs::exists(dir/L"docs/in.txt")&&
         !fs::exists(dir/L"left.txt")&&!fs::exists(dir/L"down.txt");
 });
 check(copied,L"dragged other directory");
 bool merged=false;
 try{modify(*current,Edit::Rename,{L"Docs",L"docs"});merged=true;}catch(const S&){}
 check(!merged&&!fs::exists(tmp.path/L"case.zipx.bak"),L"implicit directory collision");
 auto backup=modify(*current,Edit::Rename,{L"Docs",L"Moved"});
 auto renamed=inspect(file);
 auto names=[](const Archive& a){set<S> n;for(auto& e:a.files)n.insert(e.name);return n;};
 check(names(renamed)==set<S>{L"Moved",L"Moved\\normal.txt",L"Moved\\docs\\in.txt",L"docs\\left.txt",
                               L"docs\\down.txt",L"Docs2\\out.txt"},L"rename only exact folder");
 auto copy=tmp.path/L"delete.zipx";fs::copy_file(backup,copy);
 auto source=inspect(copy);
 check(names(source)==names(*current),L"original names backed up");
 modify(source,Edit::Delete,{L"Docs"});
 auto after=inspect(copy);
 check(names(after)==set<S>{L"docs\\left.txt",L"docs\\down.txt",L"Docs2\\out.txt"},L"delete only exact folder");
 modify(after,Edit::Rename,{L"Docs2\\out.txt",L"Docs2\\OUT.TXT"});
 check(names(inspect(copy))==set<S>{L"docs\\left.txt",L"docs\\down.txt",L"Docs2\\OUT.TXT"},L"case-only file rename");
 for(bool missing:{false,true}){
  auto changed=after;
  if(missing)changed.files.pop_back();else changed.files.front().crc^=1;
  bool rejected=false;
  try{verifyEdit(source,changed,Edit::Delete,{L"Docs"});}catch(const S&){rejected=true;}
  check(rejected,L"unexpected edit must not be committed");
 }
 current=saved;
 cout<<"Case-sensitive ZIPX drag, rename, delete, backup and unrelated entries PASS"<<endl;
}
void testArchiveRevision(const P& root){
 Stage tmp(root);
 auto write=[](const P& path,string contents){writeTestEntries(path,{{"a.txt",contents},{"b.txt","keep"}});};
 auto mustStop=[](auto action){
  bool rejected=false;
  try{action();}catch(const S&){rejected=true;}
  check(rejected,L"stale source accepted");
 };
 for(S ext:{L".zip",L".zipx"})for(bool swap:{true,false}){
  auto file=tmp.path/(S(swap?L"swapped":L"edited")+ext),replacement=tmp.path/L"new.zip";
  write(file,"old");auto a=inspect(file);
  if(swap){
   write(replacement,"new");
   check(MoveFileExW(replacement.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING),L"swap archive after opening");
  }else{
   Sleep(20);write(file,"new");
  }
  fs::last_write_time(file,a.modified);
  check(fs::file_size(file)==a.diskSize&&fs::last_write_time(file)==a.modified,L"equal size and time");
  auto before=fileIdentity::snapshot(file);
  mustStop([&]{Preview p;preview(a,a.files[0],p);});
  mustStop([&]{unpack(a,tmp.path/L"out",false,{0},false,false);});
  if(a.fast)mustStop([&]{resumeZip::Progress p;resumeZip::run(a,tmp.path/L"resume",p);});
  mustStop([&]{modify(a,Edit::Delete,{L"a.txt"});});
  a.sourceStamp.reset(); // 模拟只能取得大小和时间的文件系统
  mustStop([&]{modify(a,Edit::Delete,{L"a.txt"});});
  check(before.same(fileIdentity::snapshot(file))&&!fs::exists(file.native()+L".bak")&&
        !fs::exists(tmp.path/L"out")&&!fs::exists(tmp.path/L"resume"),L"stale action changed files");
  auto fresh=inspect(file);Preview p;preview(fresh,fresh.files[0],p);
  check(p.text==L"new",L"freshly opened content");
 }
 cout<<"Same-size archive edits and replacements with original time, preview, extract, resume and delete PASS"<<endl;
}
void testDocumentRevision(const P& root){
 Stage tmp(root);
 DocumentEdit doc;doc.name=L"报告.docx";doc.stage=make_shared<Stage>(tmp.path,0,true);
 doc.path=doc.stage->path/doc.name;ofstream(doc.path)<<"old";
 auto path=pack({doc.path},tmp.path/L"report.zip");
 const string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
 ofstream(tmp.path/L"report.zip:Zone.Identifier",ios::binary)<<mark;
 auto a=inspect(path);
 auto time=fs::last_write_time(doc.path);doc.initial=fileIdentity::snapshot(doc.path);
 auto save=[&](){Handle read(fileIdentity::open(doc.path));return doc.save(a,read);};
 check(save().empty()&&!fs::exists(tmp.path/L"report.zip.bak"),L"unchanged document");
 ofstream(doc.path)<<"new";fs::last_write_time(doc.path,time);
 auto backup=save();
 check(fs::exists(backup),L"changed document backup");
 auto read=[&](const P& path){auto fresh=inspect(path);ZipReader reader(path);return reader.value(fresh.files.at(0));};
 check(read(a.file)=="new"&&read(backup)=="old",L"equal-size document writeback");
 check(motw::source(inspect(a.file))==mark&&motw::source(inspect(backup))==mark,L"edited archive and backup origin");
 cout<<"Temporary document with original size and time, writeback and backup PASS"<<endl;
}
void testTextRetry(const P& root){
 Stage tmp(root);auto file=tmp.path/L"text.zip";
 const string bom="\xef\xbb\xbf";
 writeTestEntries(file,{{"a.txt",bom+"old\ntext"}});
 auto a=inspect(file);
 auto p=make_shared<Preview>();p->editing=true;preview(a,a.files.at(0),*p);
 const S value=L"修改\r\n新内容";
 p->edited(value);
 auto bytes=bom+utf8(L"修改\n新内容");
 check(p->unsaved&&p->text==value&&p->data==bytes,L"text for retry");
 for(bool cancel:{true,false}){
  // 保存被取消，或者压缩包能读但不能替换时，都要保留编辑框原文。
  Handle lock(cancel?nullptr:fileIdentity::open(file));
  check(lock.h!=INVALID_HANDLE_VALUE,L"test archive lock");
  Result failure;bool stopped=false;cancelTask=cancel;
  try{saveText(a,p,failure);}catch(const S&){stopped=true;}
  cancelTask=false;
  check(stopped&&failure.view==p&&p->unsaved&&p->text==value&&!fs::exists(file.native()+L".bak"),L"lost unsaved text");
 }
 Result done;saveText(a,p,done);
 check(!done.view&&done.opened&&fs::exists(done.path)&&ZipReader(file).value(done.opened->files.at(0))==bytes&&
       ZipReader(done.path).value(a.files[0])==bom+"old\ntext",L"retry text and backup");
 p->edited(L"");check(p->unsaved&&p->text.empty()&&p->data==bom,L"empty edit retry");
 p->edited(L"a\rb\r\nc");check(p->data==bom+"a\rb\nc",L"preserve standalone CR");
 cout<<"Text save cancellation, locked archive, retry, BOM, line endings and backup PASS"<<endl;
}
void testLongArchiveSelection(const P& root){
 // 深层检出时样本路径可能跨过 MAX_PATH。创建和清理用扩展路径，压缩入口仍接收普通路径。
 Stage tmp(extendedPath(root));
 auto dir=root/tmp.path.filename()/L"files";fs::create_directory(ioPath(dir));
 vector<P> src;vector<S> remove;
 auto add=[&](const S& name,const string& data){
  src.push_back(dir/name);
  ofstream out(ioPath(src.back()));out<<data;out.close();
  check(out.good(),L"long selection fixture write");
 };
 for(unsigned i=0;i<480;++i){
  S name=(i%2?L"-":L" @")+to_wstring(i)+L" 资料 "+S(65,L'x')+L".txt";
  add(name,to_string(i));remove.push_back(name);
 }
 add(L"keep.txt","keep");
 auto path=pack(src,dir.parent_path()/L"many.zipx",false,{},PackOptions{1,0});
 auto a=inspect(path);
 check(a.files.size()==src.size(),L"large compatibility pack");
 auto backup=modify(a,Edit::Delete,remove);
 auto after=inspect(path);
 check(after.files.size()==1&&after.files[0].name==L"keep.txt"&&after.files[0].size==4&&
       fs::is_regular_file(backup),L"large delete changed unselected item");
 cout<<"Long compatibility packing and selective deletion PASS"<<endl;
}
void testManyOrigins(const P& root){
 auto group=root/L"many",out=root/L"many-out";
 fs::create_directories(group);fs::create_directories(out);
 for(int i=0;i<2320;++i)ofstream(group/to_wstring(i))<<i;
 auto zip=pack({group},root/L"many.zip");
 const string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
 ofstream(root/L"many.zip:Zone.Identifier",ios::binary)<<mark;
 auto a=inspect(zip);
 auto before=requestedThreads;requestedThreads=4;
 auto path=unpack(a,out,false,{},false,false,[&](P stage){
  ofstream(stage/L"many/10:Zone.Identifier",ios::binary)<<string(128,'X');
  check(SetFileAttributesW((stage/L"many/40").c_str(),FILE_ATTRIBUTE_READONLY),L"set batch readonly");
 });
 check(!outputFiles::phase.load(),L"clear completed phase");
 check((GetFileAttributesW((path/L"40").c_str())&FILE_ATTRIBUTE_READONLY)!=0,L"preserve batch readonly");
 check(SetFileAttributesW((path/L"40").c_str(),FILE_ATTRIBUTE_NORMAL),L"reset batch readonly");
 for(int i=0;i<2320;++i){
  ifstream stream(path/(to_wstring(i)+L":Zone.Identifier"),ios::binary);
  check(string(istreambuf_iterator<char>(stream),{})==mark,L"exact mark in every batch");
 }
 Handle blocked;bool failed=false;
 try{unpack(a,out,false,{},false,false,[&](P stage){
  blocked.h=CreateFileW((stage/L"many/99:Zone.Identifier").c_str(),GENERIC_WRITE,FILE_SHARE_DELETE,
                        nullptr,CREATE_NEW,0,nullptr);
  check(blocked.h!=INVALID_HANDLE_VALUE,L"lock batch mark");
 });}catch(const S& msg){failed=msg.find(L"来源标记")!=S::npos;}
 blocked.close();
 check(failed&&!fs::exists(out/L"many (2)")&&!outputFiles::phase.load(),L"no output on worker failure, clear failed phase");
 requestedThreads=before;
 cout<<"Multiple batches: exact marks, read-only, truncation and blocked stream PASS"<<endl;
}
void testOrigin(const P& root){
 auto dir=root/L"来源标记",out=dir/L"out";
 fs::create_directory(dir);
 auto src=dir/L"report.txt";ofstream(src)<<"data";
 auto zip=pack({src},dir/L"download.zip");
 const string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
 ofstream(dir/L"download.zip:Zone.Identifier",ios::binary)<<mark;
 auto a=inspect(zip);
 auto path=unpack(a,out,false,{},true,false,[&](P stage){
  check(SetFileAttributesW((stage/src.filename()).c_str(),FILE_ATTRIBUTE_READONLY),L"set readonly");
 });
 check((GetFileAttributesW(path.c_str())&FILE_ATTRIBUTE_READONLY)&&
       fs::file_size(out/L"report.txt:Zone.Identifier")==mark.size(),L"readonly output and zone");
 check(SetFileAttributesW(path.c_str(),FILE_ATTRIBUTE_NORMAL),L"reset readonly");
 // 来源流被占用时，同名已存在的文件必须保持不变。
 Handle blocked;bool stopped=false;
 try{unpack(a,out,false,{},false,false,[&](P stage){
  blocked.h=CreateFileW((stage/L"report.txt:Zone.Identifier").c_str(),GENERIC_WRITE,FILE_SHARE_DELETE,
                        nullptr,CREATE_NEW,0,nullptr);
  check(blocked.h!=INVALID_HANDLE_VALUE,L"lock zone stream");
 });}catch(const S& msg){stopped=msg.find(L"来源标记")!=S::npos;}
 blocked.close();
 check(stopped&&!fs::exists(out/L"report (2).txt"),L"no unmarked output on stream failure");
 // 模拟检查期间出现硬链接。不能写入外部链接，也不能把未标记的文件放入输出目录。
 bool rejected=false;
 auto linked=dir/L"linked";
 try{unpack(a,out,false,{},false,false,[&](P stage){fs::create_hard_link(stage/src.filename(),linked);});}
 catch(const S&){rejected=true;}
 check(rejected&&fs::exists(linked)&&!fs::exists(dir/L"linked:Zone.Identifier")&&
       !fs::exists(out/L"report (2).txt"),L"refuse linked zone target");
 cout<<"Mark of the Web: compatibility engine, read-only output and links PASS"<<endl;
}
void testExtraction(const P& root){
 using namespace outputFiles;
 P source=root/L"source",out=root/L"target";
 fs::create_directories(source/L"资料/资料/资料");fs::create_directory(out);
 auto file=source/L"资料/资料/资料/清单.txt";
 ofstream(file)<<"list";
 auto a=inspect(pack({source/L"资料"},root/L"项目.zip"));
 check(extractionUI::summary(a,{}).find(L"资料\\")!=S::npos,L"output summary");
 {
  using namespace extractionUI;
  check(!separateDisk(1,2,1)&&!separateDisk(1,2,2)&&separateDisk(1,2,0),L"exclude system and source disks, not just letters");
  check(!separateDisk(MAXDWORD,2,0)&&!separateDisk(0,2,MAXDWORD),L"unknown disk does not qualify");
  P suggested=root;
  summary(a,{},&suggested);check(suggested.empty(),L"small extraction has no disk hint");
  Archive sample;sample.file=a.file;sample.files.resize(2);
  sample.files[0].size=bulkZipBytes;sample.files[1].size=1;
  suggested=root;summary(sample,{1},&suggested);check(suggested.empty(),L"only selected bytes count");
  sample.locked=true;suggested=root;summary(sample,{},&suggested);check(suggested.empty(),L"unknown output size");
 }
 check(extraction::runningPercent(0,0)==0&&extraction::runningPercent(50,100)==50&&
       extraction::runningPercent(100,100)==99&&extraction::runningPercent(500,100)==99,L"progress cannot complete during work");
 auto simple=unpack(a,out);
 check(fs::exists(simple/L"清单.txt")&&!fs::exists(simple/L"资料"),L"collapse");
 {
  vector<int> selection;
  extractionUI::Plan plan;
  extractionUI::summary(a,selection,nullptr,&plan);
  check(plan.top==L"资料"&&plan.folder&&!plan.wrapped,L"preview smart root");
  extractionUI::Review view{a,selection,plan,simple,true};
  HWND dialog=CreateDialogParamW(appInst,MAKEINTRESOURCEW(160),nullptr,extractionUI::reviewProc,(LPARAM)&view);
  check(dialog&&!IsWindowVisible(dialog)&&field(GetDlgItem(dialog,IDOK))==L"保留两份"&&
        !(GetWindowLongW(GetDlgItem(dialog,IDNO),GWL_STYLE)&WS_VISIBLE)&&TreeView_GetCount(GetDlgItem(dialog,2111))==2,
        L"preview before extraction: collapse repeated directories and never merge existing ones");
  DestroyWindow(dialog);
  Archive many;many.file=root/L"多项.zip";
  for(int i=0;i<1600;i++)many.files.emplace_back().name=to_wstring(i)+L".txt";
  extractionUI::summary(many,selection,nullptr,&plan);
  check(plan.top==L"多项"&&plan.wrapped&&plan.folder,L"multiple top items");
  extractionUI::Review largeView{many,selection,plan,out/plan.top,false};
  dialog=CreateDialogParamW(appInst,MAKEINTRESOURCEW(160),nullptr,extractionUI::reviewProc,(LPARAM)&largeView);
  check(dialog&&TreeView_GetCount(GetDlgItem(dialog,2111))==int(extractionUI::Review::maxNodes)&&
        !field(GetDlgItem(dialog,2113)).empty(),L"bounded destination tree");
  DestroyWindow(dialog);
  selection={42};
  extractionUI::summary(many,selection,nullptr,&plan);
  check(plan.top==L"42.txt"&&!plan.folder&&!plan.wrapped&&extractionUI::review(nullptr,many,selection,out,plan,false)==IDOK,
        L"selected file only, no redundant prompt");
  check(!extractionUI::writeDenied(out)&&!extractionUI::writeDenied(LR"(\\server\share)"),L"local permission check skips network drives");
  many.files[0].name=many.files[1].name=L"copy.txt";
  extractionUI::summary(many,{0,1},nullptr,&plan);
  check(plan.folder&&plan.wrapped&&plan.top==L"多项",L"two numbered files need a wrapper");
  many.files[0].name=L"..\\outside.txt";
  extractionUI::summary(many,{0},nullptr,&plan);
  check(plan.top.empty(),L"never probe unsafe names");
  cout<<"Destination preview, conflicts, bounded tree and progress PASS"<<endl;
 }
 auto folder=unpack(a,out,false,{},false,false,{},menu::Folder);
 check(fs::exists(folder/L"资料/资料/资料/清单.txt"),L"preserve explicit folder");
 resumeZip::Progress progress;
 auto resumed=resumeZip::run(a,out,progress);
 check(fs::exists(resumed/L"清单.txt")&&!fs::exists(resumeZip::workspace(a.file,out)),L"resume cleanup");
 ofstream(source/L"资料/说明.txt")<<"keep";
 auto branches=unpack(inspect(pack({source/L"资料"},root/L"分支.zip")),out);
 check(fs::exists(branches/L"说明.txt")&&fs::exists(branches/L"资料/资料/清单.txt"),L"sibling preserved");
 auto zip=inspect(pack({file},root/L"冲突.zip"));
 auto dest=out/file.filename();ofstream(dest)<<"original";
 check(!resumeZip::automatic(zip,out),L"small ZIP uses normal extraction");
 auto large=zip;large.bytes=bulkZipBytes;
 check(resumeZip::automatic(large,out),L"automatic large ZIP");
 auto partial=resumeZip::workspace(zip.file,out);
 bool stopped=false;
 try{extractWhole(large,out,menu::Here,[](auto&){return Cancel;});}
 catch(const S&){stopped=cancelTask;}
 cancelTask=false;
 check(stopped&&fs::exists(partial/L"data"/file.filename())&&resumeZip::automatic(zip,out),L"resume after cancel");
 check(extractWhole(zip,out,menu::Here,[](auto&){return Skip;}).empty()&&savedProgress.reused==1&&
       !fs::exists(partial)&&fs::file_size(dest)==8,L"resume keeps conflict and cleans skipped files");
 auto explicitFolder=extractWhole(large,out,menu::Folder,{});
 check(explicitFolder==out/L"冲突"&&fs::file_size(explicitFolder/file.filename())==4&&!fs::exists(partial),L"resume same-name folder");
 auto smart=extractWhole(large,out,menu::Smart,[](auto&){return Keep;});
 check(fs::file_size(smart)==4&&smart!=dest&&!fs::exists(partial),L"resume smart keep both");
 auto run=[&](Ask ask){return unpack(zip,out,false,{},false,false,{},menu::Smart,ask);};
 check(run([](auto&){return Skip;}).empty()&&fs::file_size(dest)==8,L"skip");
 auto kept=run([](auto&){return Keep;});
 check(fs::file_size(kept)==4&&fs::file_size(dest)==8,L"keep");
 bool changed=false;
 try{run([&](auto&){ofstream(dest)<<"newer";return Replace;});}catch(const S&){changed=true;}
 check(changed&&fs::file_size(dest)==5,L"changed destination");
 check(run([&](auto& c){
  check(c.canReplace&&bytes(c.existing)==5&&bytes(c.incoming)==4,L"comparison");
  auto w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(109),nullptr,extractionUI::conflictProc,(LPARAM)&c);
  check(w&&field(GetDlgItem(w,extractionUI::Name))==dest.wstring()&&!IsWindowVisible(w),L"conflict UI");
  DestroyWindow(w);return Replace;
 })==dest&&fs::file_size(dest)==4,L"replace");
 bool cancelled=false;
 try{run([](auto&){return Cancel;});}catch(const S&){cancelled=cancelTask;}
 cancelTask=false;check(cancelled&&fs::file_size(dest)==4,L"cancel");
 bool blocked=false;
 try{save(zip,kept,zip.file,[](auto&){return Replace;});}catch(const S&){blocked=true;}
 check(blocked&&fs::exists(kept)&&inspect(zip.file).bytes==4,L"protect source");
 bool insufficient=false;
 try{outputFiles::space(2048,1024);}catch(const S& e){insufficient=e.find(L"可用")!=S::npos;}
 check(insufficient,L"space");
 check(volumes::first(L"sample.part03.rar")==L"sample.part01.rar"&&!menu::archive(L"report.202"),L"RAR part");
 ofstream(source/L"sample.part01.rar")<<"test";
 check(volumes::first(source/L"sample.part10.rar")==source/L"sample.part01.rar",L"padded RAR");
 auto text=source/L"正文";fs::create_directory(text);
 for(int i=0;i<4;i++)ofstream(text/(to_wstring(i)+L".txt"),ios::binary)<<string(32000,'x')<<utf8(L"中文搜索");
 ofstream(text/L"big.log",ios::binary)<<string((2u<<20)+1,'x')<<utf8(L"中文搜索");
 for(S ext:{L".zip",L".7z",L".tar",L".tar.gz",L".tar.xz"}){
  auto archive=inspect(pack({text},root/(L"正文"+ext)));
  archiveSearch::Stats stats;
  auto hits=archiveSearch::matching(archive,L"中文搜索",stats);
  check(count(hits.begin(),hits.end(),true)==4&&stats.skipped==1,L"content search");
  if(archive.tar){
   auto i=find(hits.begin(),hits.end(),true)-hits.begin();
   Preview previewed;preview(archive,archive.files[i],previewed);
   check(previewed.text.find(L"中文搜索")!=S::npos,L"tar preview");
   auto saved=unpack(archive,root/(L"single"+ext),false,{int(i)});
   check(fs::exists(saved/P(archive.files[i].name).filename())&&distance(fs::directory_iterator(saved),fs::directory_iterator{})==1,L"tar selected path");
   bool cancelled=false;
   try{tarStream::extract(archive,{&archive.files[i]},{},true,nullptr,[&](size_t,const unsigned char*,size_t){cancelTask=true;checkpoint();});}
   catch(const S&){cancelled=cancelTask;}cancelTask=false;
   check(cancelled,L"cancel TAR reading");
  }
 }
 cout<<"Smart extraction, resume cleanup, name conflicts, space and text search PASS"<<endl;
}
// 在单独的非交互桌面打开真实的 Win32 弹出菜单，不触碰用户的资源管理器。
int popupChild(bool match){
 HWND owner=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,20,20,nullptr,nullptr,GetModuleHandleW(nullptr),nullptr);
 auto menu=CreatePopupMenu();
 if(!owner||!menu||!AppendMenuW(menu,MF_STRING,1,match?L"pan&Zip":L"panZip-other"))return 2;
 if(!SetTimer(owner,1,1000,[](HWND,UINT,UINT_PTR,DWORD){EndMenu();}))return 3;
 TrackPopupMenu(menu,TPM_NONOTIFY|TPM_RETURNCMD,50,50,0,owner,nullptr);
 KillTimer(owner,1);DestroyMenu(menu);DestroyWindow(owner);
 return 0;
}
void testPopup(){
 S name=L"panZip-test-"+to_wstring(GetCurrentProcessId());
 auto desk=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
 check(desk!=nullptr,L"isolated desktop");
 bool ok=false;
 thread worker([&]{
  if(!SetThreadDesktop(desk))return;
  for(bool positive:{false,true}){
   wchar_t exe[32768]{};GetModuleFileNameW(nullptr,exe,32768);
   S line=quote(exe)+(positive?L" --popup-yes":L" --popup-no");
   STARTUPINFOW si{sizeof(si)};si.lpDesktop=name.data();PROCESS_INFORMATION pi{};
   if(!CreateProcessW(exe,line.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi))return;
   Handle process(pi.hProcess),child(pi.hThread);
   menuCheck::Observer observer;
   auto& channel=observer.hosts[pi.dwProcessId];
   if(!channel.start(pi.dwProcessId))return;
   for(int i=0;i<80&&WaitForSingleObject(process,50)==WAIT_TIMEOUT;++i)observer.sample();
   auto p=observer.result.popup;
   cout<<"Popup matched="<<positive<<" seen="<<p.seen<<" readable="<<p.readable<<" found="<<p.found<<" visible="<<p.visible<<endl;
   if(WaitForSingleObject(process,1000)!=WAIT_OBJECT_0||!p.readable||p.found!=positive||p.visible!=positive)return;
  }
  ok=true;
 });
 worker.join();CloseDesktop(desk);
 check(ok,L"cross-process popup observation");
 menuCheck::Observation o;o.standard=o.connected=true;
 check(o.text().find(L"未捕获本版")!=S::npos,L"no calls");
 o.calls.flags=menuTrace::Enabled;
 check(!o.popup.visible&&o.summary().find(L"尚未确认显示")!=S::npos,L"enabled is not visible");
 o.calls={menuTrace::Invoked|menuTrace::Failed,E_ACCESSDENIED};
 check(o.text().find(L"0x80070005")!=S::npos,L"invocation HRESULT");
}
int wmain(int argc,wchar_t** argv){
 if(argc==4&&S(argv[1])==L"--decode-worker")return wWinMain(GetModuleHandleW(nullptr),nullptr,nullptr,SW_HIDE);
 if(argc>1&&S(argv[1])==L"--sandbox-probe")return sandboxTest::probe(argc,argv);
 if(argc==2&&S(argv[1]).starts_with(L"--popup-"))return popupChild(S(argv[1])==L"--popup-yes");
 namespace t=extraction;
 try{
  appInst=GetModuleHandleW(nullptr);
  OleInitialize(nullptr);
  INITCOMMONCONTROLSEX classes{sizeof(classes),ICC_LISTVIEW_CLASSES|ICC_TREEVIEW_CLASSES|ICC_PROGRESS_CLASS};
  InitCommonControlsEx(&classes);
  dpi=screenDpi();home=fs::current_path();engineDir=home/L"7zip-26.06-norar";
  Stage stage(home);localData::storage()=stage.path/L"state";
  check(leafLess(L"目录\\a.txt",L"b.txt")&&!leafLess(L"目录\\A.txt",L"a.txt")&&
        !leafLess(L"z.txt",L"子目录\\c.txt"),L"file leaf sort");
  testArchiveList();testSelectedDirectories();
  if(argc==2&&S(argv[1])==L"--list-only"){
   WNDCLASSW wc{};wc.hInstance=appInst;wc.lpfnWndProc=proc;wc.lpszClassName=L"panZipListTest";
   check(RegisterClassW(&wc),L"list window class");
   auto w=CreateWindowW(wc.lpszClassName,L"panZip",WS_OVERLAPPEDWINDOW,0,0,900,600,nullptr,nullptr,appInst,nullptr);
   check(w&&!IsWindowVisible(w),L"hidden list");
   testThumbnails(w,stage.path);
   testFolderView(w);
   testListActions(w,stage.path);
   auto dir=stage.path/L"entries";fs::create_directory(dir);
   for(size_t i=0;i<=BrowsePage::rows;++i)ofstream(dir/(to_wstring(i)+L".txt"))<<"text";
   auto seven=pack({dir},stage.path/L"many.7z");
   auto one=pack({dir/L"0.txt"},stage.path/L"one.zip");
   testFirstPage(w,{one,seven,one});
   return 0;
  }
  sandboxTest::run(stage.path);sandboxTest::content(stage.path);
  testPreview312(stage.path);testPasswordMatch();testPasswordTools(stage.path);testNestedExtract(stage.path);
  testNames(stage.path);testConflict312(stage.path);testSpaceGuard();testNetworkPaths();
  check(decodeJob::budget(512ull<<20)==(512ull<<20)&&decodeJob::budget(48ull<<30)==(4ull<<30),L"job memory bounds");
  static_assert(LIBDEFLATE_VERSION_MAJOR==1&&LIBDEFLATE_VERSION_MINOR==27);
  check(libdeflate_crc32(0,"123456789",9)==0xcbf43926u,L"libdeflate CRC32");
  cout<<"libdeflate "<<LIBDEFLATE_VERSION_STRING<<" header and CRC32 PASS"<<endl;
  check(yyjson_version()==0x000D00&&LZ4_versionNumber()==11200,L"unexpected linked decoder");
  cout<<"Linked yyjson 0.13.0 and LZ4 1.12.0 PASS"<<endl;
  testLogo();
  testAssociations(stage.path);
  testChecksums(stage.path);testCompletion(stage.path);testEncryptedConflicts(stage.path);
  testPopup();
  testUpdateDownload();testEvidence();
  testShellSync(stage.path);
  testEngineCleanup(stage.path);
  {
   auto initial=engineDir;
   EngineFiles files;files.prepare(201);files.prepare(201);
   check(fs::exists(engineDir/L"7z.exe")&&fs::exists(engineDir/L"7z.dll")&&
         !fs::exists(engineDir/L"7zG.exe")&&!fs::exists(engineDir/L"7z.sfx"),L"lazy components");
   files.prepare(203);files.prepare(204);
   for(auto name:{L"7z.dll",L"7z.exe",L"7zG.exe",L"7z.sfx",L"Lang/zh-cn.txt",L"Lang/zh-tw.txt",L"License.txt"}){
    ifstream a(initial/name,ios::binary),b(engineDir/name,ios::binary);
    check(a&&b&&equal(istreambuf_iterator<char>(a),istreambuf_iterator<char>(),istreambuf_iterator<char>(b),istreambuf_iterator<char>()),L"embedded component mismatch");
   }
   engineDir=initial;
   cout<<"Lazy CLI, GUI, SFX and component roundtrip PASS"<<endl;
  }
  testExplorerJobs(stage.path);
  testPacking(stage.path);
  testPackOptions(stage.path);
  testEncodingPreview(stage.path);
  testDragTarget(stage.path);
  testNestedDrag(stage.path);
  testExactArchiveNames(stage.path);
  testImplicitFolders(stage.path);
  testDuplicateEntries(stage.path);
  testArchiveRevision(stage.path);
  testDocumentRevision(stage.path);
  testTextRetry(stage.path);
  testLongArchiveSelection(stage.path);
  check(BrotliDecoderVersion()==0x01002001u,L"unexpected linked Brotli decoder");
  cout<<"Linked Brotli decoder 1.2.1 PASS"<<endl;
  testOrigin(stage.path);
  {Stage independent(stage.path);testManyOrigins(independent.path);}
  testExtraction(stage.path);
  testUndo(stage.path);testUndoHistory(stage.path);
  testComparison(stage.path);
  testIndexDialog(stage.path);
  P src=stage.path/L"资料",out=stage.path/L"输出",missing=stage.path/L"缺失.zip";
  fs::create_directory(src);
  for(int i=0;i<400;++i)ofstream(src/to_wstring(i))<<string(16384,'a');
  auto zip=pack({src},stage.path/L"任务.zip");
  auto seven=pack({src},stage.path/L"文档.7z");
  testArchiveLimits(seven);
  requestedThreads=1;
  t::Dialog d;
  struct StopOnError{~StopOnError(){if(uncaught_exceptions()){cancelTask=true;pausedTask=false;}}} guard;
  HWND w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(106),nullptr,t::dialogProc,(LPARAM)&d);
  check(w&&d.list&&!IsWindowVisible(w),L"dialog");
  for(int id=t::Add;id<=t::Retry;++id)check(GetDlgItem(w,id),L"control");
  auto command=[&](int id){SendMessageW(w,WM_COMMAND,id,0);};
  auto wait=[&](auto condition){
   U end=GetTickCount64()+30000;
   while(!condition()){
    MSG msg;
    if(PeekMessageW(&msg,w,0,0,PM_REMOVE))DispatchMessageW(&msg);
    else Sleep(1);
    if(GetTickCount64()>end){cancelTask=true;pausedTask=false;throw S(L"timeout");}
   }
  };
  auto idle=[&]{return d.active<0;};
  d.add({zip,missing,seven,zip});
  check(d.jobs.size()==3&&ListView_GetItemCount(d.list)==3,L"duplicate");
  SetDlgItemTextW(w,t::Folder,out.c_str());command(IDOK);
  wait([&]{return d.mode==t::Dialog::Durable&&doneBytes>0;});
  command(t::Pause);Sleep(80);U bytes=doneBytes;Sleep(90);
  check(pausedTask&&bytes==doneBytes,L"pause");
  command(t::Pause);wait([&]{return doneBytes>bytes;});
  command(t::Pause);command(t::Stop);wait(idle);
  check(!pausedTask&&!cancelTask&&d.jobs[0].state==t::Stopped&&d.jobs[1].state==t::Waiting,L"stop");
  command(IDOK);
  wait([&]{return d.active==2&&d.mode==t::Dialog::Direct;});
  command(t::Pause);check(pausedTask,L"7Z pause");command(t::Pause);wait(idle);
  check(d.jobs[0].state==t::Complete&&d.jobs[0].detail.starts_with(L"复用")&&
        d.jobs[1].state==t::Failed&&d.jobs[2].state==t::Complete,L"continue");
  check(d.undoSaved&&undo::Record::decode(localData::load(undo::journal())).items.size()>=800,L"two completed archives in one undo record");
  check(IsWindowEnabled(GetDlgItem(w,t::Retry))&&!IsWindowEnabled(GetDlgItem(w,IDOK)),L"retry button");
  fs::copy_file(zip,missing);
  command(t::Retry);wait(idle);
  check(d.jobs[1].state==t::Complete&&!fs::exists(out/L"资料 (4)")&&fs::exists(out/L"资料 (3)/399"),L"retry");
  check(d.undoSaved&&undo::Record::decode(localData::load(undo::journal())).archive==missing.filename().native(),L"retry uses separate history entry");
  DestroyWindow(w);
  P rar=stage.path/L"资料 & 样本.rar";
  fs::copy_file(home/L"v11/test_read_format_rar5_stored.rar",rar);
  testLazyList({zip,seven,rar});
  cout<<"Task dialog: duplicate, pause, continue, stop, resume, 7Z, failure, retry only PASS"<<endl;
 }catch(...){cerr<<utf8(failure())<<endl;return 2;}
 return 0;
}
