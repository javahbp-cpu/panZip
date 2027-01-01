#pragma once
// 只对本次测试创建的无关文件、临时注册表项和本机 TCP 监听端口做访问检查。
namespace sandboxTest {
struct Winsock {
 WSADATA data{};
 Winsock(){check(!WSAStartup(MAKEWORD(2,2),&data),L"Winsock init");}
 ~Winsock(){WSACleanup();}
};
struct Socket {
 SOCKET value=socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);
 ~Socket(){if(value!=INVALID_SOCKET)closesocket(value);}
};
inline sockaddr_in loopback(unsigned short port){
 sockaddr_in ip{};ip.sin_family=AF_INET;ip.sin_addr.s_addr=htonl(INADDR_LOOPBACK);ip.sin_port=htons(port);
 return ip;
}
inline int connectLocal(unsigned short port){
 Socket s;
 if(s.value==INVALID_SOCKET)return WSAGetLastError();
 auto ip=loopback(port);
 u_long async=1;
 if(ioctlsocket(s.value,FIONBIO,&async))return -1;
 if(!connect(s.value,reinterpret_cast<sockaddr*>(&ip),sizeof(ip)))return 0;
 int error=WSAGetLastError();
 if(error!=WSAEWOULDBLOCK)return error;
 fd_set ready{},except{};FD_SET(s.value,&ready);FD_SET(s.value,&except);
 timeval wait{3,0};
 if(select(0,nullptr,&ready,&except,&wait)<=0)return -1;
 int size=sizeof(error);
 return getsockopt(s.value,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&size)?-1:error;
}
inline int probe(int argc,wchar_t** argv){
 if(argc!=8)return 2;
 if(panZipLocale::resolve(CP_ACP)!=stoul(argv[6])||panZipLocale::resolve(CP_OEMCP)!=stoul(argv[7]))return 8;
 HANDLE allowed=reinterpret_cast<HANDLE>(uintptr_t(stoull(argv[5])));
 if(!SetEvent(allowed))return 3;
 if(GetEnvironmentVariableW(argv[3],nullptr,0))return 4;
 for(DWORD mode:{DWORD(GENERIC_READ),DWORD(GENERIC_WRITE)}){
  Handle file(CreateFileW(argv[2],mode,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr));
  if(file.h!=INVALID_HANDLE_VALUE||GetLastError()!=ERROR_ACCESS_DENIED)return 5;
 }
 for(REGSAM mode:{KEY_QUERY_VALUE,KEY_SET_VALUE}){
  HKEY key=nullptr;
  auto status=RegOpenKeyExW(HKEY_CURRENT_USER,argv[3],0,mode,&key);
  if(!status)RegCloseKey(key);
  if(status!=ERROR_ACCESS_DENIED&&status!=ERROR_FILE_NOT_FOUND)return 6;
 }
 WSADATA data{};
 int startup=WSAStartup(MAKEWORD(2,2),&data);
 // LPAC 可能在加载 Winsock 提供程序时已被拒绝，连套接字都不能创建。
 if(startup==WSASYSCALLFAILURE||startup==WSAEACCES)return 0;
 if(startup)return startup;
 auto result=connectLocal(static_cast<unsigned short>(stoul(argv[4])));
 WSACleanup();
 if(result==WSAEACCES||result==WSAENETUNREACH||result==WSAEHOSTUNREACH)return 0;
 return result>0?result:7;
}
struct Marker {
 S name;
 HKEY key=nullptr;
 ~Marker(){
  if(key){
   RegCloseKey(key);RegDeleteKeyW(HKEY_CURRENT_USER,name.c_str());
   SetEnvironmentVariableW(name.c_str(),nullptr);
  }
 }
};
inline void run(const P& root){
 using decodeSandbox::classify;
 using decodeSandbox::Host;
 static_assert(classify(6,1,7601,0x60001,7601)==Host::Win7);
 static_assert(classify(6,2,9200,0x60002,9200)==Host::Win8);
 static_assert(classify(6,3,9600,0x60003,9600)==Host::Win8);
 static_assert(classify(6,1,7600,0x60001,7600)==Host::Sandboxed);
 static_assert(classify(6,1,7601,0xa0000,22621)==Host::Sandboxed);
 static_assert(classify(6,1,7601,0x60001,7600)==Host::Sandboxed);
 static_assert(classify(10,0,19045,0xa0000,19045)==Host::Sandboxed);
 static_assert(classify(0,0,0,0,0)==Host::Sandboxed);
 if(decodeSandbox::legacy()){
  check(decoderTitle(L"panZip").find(L"无沙箱保护")!=S::npos,L"legacy notice");
  cout<<"Legacy Windows, LPAC probe skipped"<<endl;
  return;
 }
 check(decoderTitle(L"panZip")==L"panZip",L"unexpected legacy decoder mode");
 auto path=root/L"outside.txt";
 {ofstream out(path);out<<"test";}
 check(fs::file_size(path)==4,L"test file unavailable");
 Winsock network;Socket listener;
 auto ip=loopback(0);int length=sizeof(ip);
 auto addr=reinterpret_cast<sockaddr*>(&ip);
 check(!::bind(listener.value,addr,sizeof(ip))&&!listen(listener.value,2)&&
       !getsockname(listener.value,addr,&length),L"loopback listener");
 auto port=ntohs(ip.sin_port);
 check(connectLocal(port)==0,L"loopback positive control");
 auto client=accept(listener.value,nullptr,nullptr);
 check(client!=INVALID_SOCKET,L"loopback control connection");closesocket(client);
 decodeSandbox::Profile profile;profile.create();
 Marker marker{L"Software\\"+profile.name};
 DWORD created=0;
 check(!RegCreateKeyExW(HKEY_CURRENT_USER,marker.name.c_str(),0,nullptr,REG_OPTION_VOLATILE,
       KEY_QUERY_VALUE|KEY_SET_VALUE,nullptr,&marker.key,&created)&&created==REG_CREATED_NEW_KEY,L"test registry");
 check(SetEnvironmentVariableW(marker.name.c_str(),L"not inherited"),L"test environment");
 SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
 Handle pass(CreateEventW(&sa,TRUE,FALSE,nullptr)),rd,omit;
 check(pass.h&&CreatePipe(&rd.h,&omit.h,&sa,4096)&&SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0),L"test handles");
 wchar_t exe[32768];auto n=GetModuleFileNameW(nullptr,exe,32768);
 check(n&&n<32768,L"test executable");
 S cmd=quote(exe)+L" --sandbox-probe "+quote(path.native())+L" "+quote(marker.name)+L" "+to_wstring(port)+
       L" "+to_wstring(uintptr_t(pass.h))+L" "+to_wstring(GetACP())+L" "+to_wstring(GetOEMCP());
 decodeJob::Group group;group.acquire();
 PROCESS_INFORMATION pi{};
 decodeSandbox::launch(exe,cmd,{},&pass.h,1,pi,profile.sid);
 Handle process(pi.hProcess),thread(pi.hThread);
 // 未列入白名单的可继承写端应只属于父进程。挂起期间关闭它即可验证管道已断开。
 omit.close();DWORD bytes=0;
 bool omitted=!PeekNamedPipe(rd,nullptr,0,nullptr,&bytes,nullptr)&&GetLastError()==ERROR_BROKEN_PIPE;
 group.start(process,thread,&profile);
 DWORD rc=1;
 check(WaitForSingleObject(process,15000)==WAIT_OBJECT_0&&GetExitCodeProcess(process,&rc),L"sandbox timeout");
 check(!rc,L"sandbox probe failed: "+to_wstring(rc));
 check(omitted&&WaitForSingleObject(pass,0)==WAIT_OBJECT_0,L"handle allowlist");
 fd_set readable{};FD_SET(listener.value,&readable);timeval now{};
 check(!select(0,&readable,nullptr,nullptr,&now),L"sandbox reached loopback listener");
 cout<<"LPAC denies unrelated file, registry and network access, filters environment and handles PASS"<<endl;
}
inline void handles(const Archive& archive,const P& root){
 using namespace decodeIO;
 using decodeJob::Mode;
 fs::create_directory(root);
 check(archive.files.size()==2,L"broker fixture");
 vector<const Entry*> list{&archive.files[0]};
 Broker b(archive,root,list,false,nullptr,Mode::Extract);
 auto denied=[&](Op op,DWORD index,DWORD access=0,DWORD options=FILE_ATTRIBUTE_NORMAL){
  try{
   auto result=b.serve(op,index,access,options,GetCurrentProcess());
   Handle close(result.file);
  }catch(const S&){return;}
  throw S(L"unexpected broker grant");
 };
 denied(Op::Input,1);
 denied(Op::Input,0,GENERIC_WRITE);
 denied(Op::Input,0,0,FILE_FLAG_DELETE_ON_CLOSE);
 denied(Op::Output,1,GENERIC_WRITE);
 denied(Op::Output,MAXDWORD,GENERIC_WRITE);
 denied(Op::Output,0,GENERIC_WRITE|WRITE_DAC);
 denied(Op::Output,0,GENERIC_WRITE,FILE_FLAG_BACKUP_SEMANTICS);
 denied(Op::Member,0);denied(Op::List,0);denied(Op::Tar,0);denied(Op::Exit,0);
 denied(static_cast<Op>(MAXDWORD),0);
 Handle in(b.serve(Op::Input,0,0,FILE_ATTRIBUTE_NORMAL,GetCurrentProcess()).file);
 DWORD n=0;char head[2]{};
 check(ReadFile(in,head,2,&n,nullptr)&&n==2&&!memcmp(head,"PK",2),L"broker read");
 check(!WriteFile(in,head,2,&n,nullptr)&&GetLastError()==ERROR_ACCESS_DENIED,L"input was writable");
 Handle out(b.serve(Op::Output,0,GENERIC_WRITE,FILE_ATTRIBUTE_NORMAL,GetCurrentProcess()).file);
 check(WriteFile(out,head,2,&n,nullptr)&&n==2,L"broker selected output");
 out.close();denied(Op::Output,0,GENERIC_WRITE);
 check(!fs::exists(root/archive.files[1].name),L"broker unselected output");
 {
  auto dir=root/L"batch";fs::create_directory(dir);
  Broker writer(archive,dir,list,false,nullptr,Mode::Extract);
  Call call;
  string content=archive.files[0].name==L"readme.txt"?"Short text":"Other";
  auto size=DWORD(content.size());
  auto reject=[&](DWORD first,DWORD count,DWORD bytes){
   try{writer.writeSmall(call,first,count,bytes);}catch(const S&){return;}
   throw S(L"unexpected batch grant");
  };
  reject(0,1,size); // CRC 与父进程目录不一致。
  memcpy(call.rows,content.data(),size);
  reject(0,0,0);reject(1,1,size);reject(0,2,size);reject(MAXDWORD,1,size);
  reject(0,1,size-1);reject(0,1,size+1);reject(0,1,MAXDWORD);reject(0,MAXDWORD,size);
  check(fs::is_empty(dir),L"invalid batch created files");
  writer.writeSmall(call,0,1,size);
  memset(call.rows,0,size);
  writer.verify(list,nullptr);
  ifstream input(dir/archive.files[0].name,ios::binary);
  check(string(istreambuf_iterator<char>(input),{})==content,L"batch snapshot");
  memcpy(call.rows,content.data(),size);
  reject(0,1,size);
  Broker other(archive,dir,list,false,nullptr,Mode::Extract);
  other.writeSmall(call,0,1,size);
  bool failed=false;try{other.verify(list,nullptr);}catch(const S&){failed=true;}
  check(failed,L"batch write error not propagated");
 }
 cout<<"Read-only archive and broker rejection of invalid flags, indices and duplicate writes PASS"<<endl;
}
inline void cleanup(const P& archive){
 decodeSandbox::Profile profile;
 profile.create();
 decodeSandbox::Components files;
 files.prepare(profile.sid,archive,false);
 P temp=files.work->path;
 // 模拟 Windows 在子进程退出后仍短暂持有组件，禁止删除。
 Handle held(CreateFileW((files.bin/L"7z.dll").c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
 check(held.h!=INVALID_HANDLE_VALUE,L"hold temporary decoder");
 jthread release([&]{Sleep(45);held.close();});
 files.work.reset();
 release.join();
 bool clean=!fs::exists(temp);
 if(!clean){error_code ec;fs::remove_all(temp,ec);}
 check(clean,L"temporary decoder not removed after file was released");
 cout<<"Transient decoder file lock and cleanup PASS"<<endl;
}
inline void content(const P& root){
 Stage folder(root);
 auto src=folder.path/L"readme.txt",second=folder.path/L"more.txt";
 {ofstream(src)<<"Short text";ofstream(second)<<"Other";}
 auto saved=executable;
 auto bin=_wgetenv(L"FENGZIP_TEST_BIN");
 executable=fs::absolute(home.parent_path()/(bin?bin:L"panZip.exe"));
 check(fs::is_regular_file(executable),L"sandbox test binary");
 decodeJob::enabled=true;
 for(S ext:{L".zip",L".7z",L".tar.gz",L".tar.xz",L".zipx"}){
  auto file=pack({src,second},folder.path/(L"content"+ext));
  auto a=inspect(file);
  auto entry=find_if(a.files.begin(),a.files.end(),[&](auto& e){return e.name==src.filename().native();});
  check(entry!=a.files.end(),L"content sample name");
  Preview p;preview(a,*entry,p);check(p.text==L"Short text",L"sandboxed preview "+ext);
  archiveSearch::Stats stats;
  auto hits=archiveSearch::matching(a,L"SHORT",stats);
  check(!stats.skipped&&count(hits.begin(),hits.end(),true)==1&&hits.at(entry-a.files.begin()),L"sandboxed content search "+ext);
  if(ext==L".zip"){handles(a,folder.path/L"allowed");cleanup(file);}
 }
 decodeJob::enabled=false;executable=saved;
 cout<<"ZIP, 7Z, TAR.GZ, TAR.XZ and ZIPX preview and content search PASS"<<endl;
}
} // namespace sandboxTest
