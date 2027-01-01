#include "core.hpp"
#include <iostream>
S failure(){return L"test error";}
#include "update.hpp"
#include "test_registry.hpp"
using namespace updates;
string loadFile(const P& path){
 ifstream f(path,ios::binary);check(f.good(),L"fixture missing");
 return string(istreambuf_iterator<char>(f),{});
}
template<class F>void reject(F fn){
 try{fn();}catch(const S&){return;}
 throw S(L"unexpected acceptance");
}
string releasePage(const string& tag){
 return R"({"release":{"release":{"is_prerelease":false,"path":"https://example.invalid/"},"tag":{"name":"v)"+tag+R"("}}})";
}
void testSourceRace(Version installed,const Release& rel,const string& text,const string& app){
 const auto json=releasePage(rel.tag);
 // 模拟同步 WinHTTP 调用仍堵在网络里。先放行 Gitee，直到拿到结果才让 GitHub 返回。
 for(bool current:{false,true}){
  Handle entered(CreateEventW(nullptr,TRUE,FALSE,nullptr)),release(CreateEventW(nullptr,TRUE,FALSE,nullptr));
  atomic_bool stopped=false;
  Checker c;
  c.get=[&](DownloadSession&,S url,size_t,stop_token stop,atomic<unsigned>* bytes)->string{
   check(!bytes,L"no EXE before consent");
   if(url==localizedUrl||url.ends_with(L"/panZip.v3.update"))throw MissingManifest{};
   if(url==manifestUrl){
    SetEvent(entered);WaitForSingleObject(release,4000);stopped=stop.stop_requested();
    return text;
   }
   check(WaitForSingleObject(entered,2000)==WAIT_OBJECT_0,L"primary not started");
   return url==giteeLatest?json:text;
  };
  auto start=GetTickCount64();
  c.start(nullptr,true,current?parse(rel.tag):installed);
  c.finish(nullptr,[](HWND,const Release&){return IDCANCEL;});
  auto elapsed=GetTickCount64()-start;
  SetEvent(release);c.close();
  check(elapsed<2000&&stopped&&c.channel==rel.tag&&(current?c.offer.tag.empty():c.offer.gitee),
        L"unresponsive GitHub must not delay a signed answer");
  cout<<"Blocked GitHub, signed Gitee "<<(current?"current":"upgrade")<<" in "<<elapsed<<" ms PASS"<<endl;
 }
 SlowTransfer speed{0};
 check(!speed.sample(2000,1024,rel.size)&&!speed.sample(4000,600000,rel.size)&&
       !speed.sample(6000,601024,rel.size)&&speed.sample(8000,602048,rel.size),L"two consecutive slow windows");
 SlowTransfer end{0};
 check(!end.sample(2000,rel.size-50,rel.size)&&!end.sample(4000,rel.size-20,rel.size),L"near completion");
 SlowTransfer halfway{0};
 check(!halfway.sample(2000,rel.size/2,rel.size)&&!halfway.sample(4000,rel.size/2,rel.size)&&
       halfway.sample(6000,rel.size/2,rel.size),L"stalled after half the package");
 for(bool corrupt:{false,true}){
  Handle started(CreateEventW(nullptr,TRUE,FALSE,nullptr));
  atomic<int> calls=0;
  Checker c;
  c.offer=rel;c.offer.gitee=true;c.approved=c.manual=true;
  c.get=[&](DownloadSession&,S url,size_t cap,stop_token stop,atomic<unsigned>* bytes)->string{
   ++calls;
   S suffix=L"v"+decode(rel.tag)+L"/panZip.exe";
   check(bytes&&cap==app.size(),L"pin size");
   if(url==S(giteeReleases)+suffix){
    bytes->store(4096);
    check(WaitForSingleObject(started,8000)==WAIT_OBJECT_0,L"slow download not detected");
    if(corrupt){Sleep(200);return app;}
    for(int i=0;i<200&&!stop.stop_requested();i++)Sleep(10);
    throw S(L"slow connection");
   }
   check(url==S(releases)+suffix,L"pin alternate URL");
   SetEvent(started);
   return corrupt?string(cap,'x'):app;
  };
  c.run(nullptr,{});
  c.finish(nullptr);
  check(c.ready&&c.pkg.data==app&&calls==2&&c.progress.received==rel.size,L"only a complete verified copy wins");
  c.cancel();c.close();
 }
 atomic_bool claimed=true;
 atomic<unsigned> received=0;
 int attempts=0;
 reject([&]{requestWithRetry(S(releases)+L"v"+decode(rel.tag)+L"/panZip.exe",{},[&](bool)->string{
  ++attempts;throw RequestFailure{ERROR_WINHTTP_TIMEOUT,L"接收数据"};
 },rel.size,&received,&claimed);});
 check(attempts==1,L"no third transfer after slow-source fallback");
 cout<<"Slow transfer, verified alternative, corrupt alternative, original recovery and retry budget PASS"<<endl;
}
void testMirrors(Version installed,const Release& rel,const string& text,const string& app){
 S path=S(giteeReleases)+L"v"+decode(rel.tag)+L"/";
 auto json=string(R"({"prerelease":false,"tag_name":"v)")+rel.tag+R"(","url":"https://example.invalid/"})";
 auto page=releasePage(rel.tag);
 auto mirror=[&](const S& url,size_t cap)->string{
  if(url==giteeLatest&&cap==metadataLimit)return page;
  if(url==path+L"panZip.v3.update"&&cap==localizedLimit)throw MissingManifest{};
  if(url==path+L"panZip.v2.update"&&cap==manifestLimit)return text;
  throw S(L"offline");
 };
 for(bool unavailable:{false,true}){
  vector<S> urls;
  auto result=giteeRelease([&](S url,size_t cap)->string{
   urls.push_back(url);
   if(url==giteeLatest&&unavailable)throw S(L"page offline");
   if(url==giteeApi&&cap==metadataLimit)return json;
   return mirror(url,cap);
  });
  vector<S> expected{giteeLatest};
  if(unavailable)expected.push_back(giteeApi);
  expected.push_back(path+L"panZip.v3.update");
  expected.push_back(path+L"panZip.v2.update");
  check(urls==expected&&result.gitee&&result.tag==rel.tag,L"public release before API");
 }
 for(string invalid:{"<html>", "{}", R"({"release":{"release":{"is_prerelease":true},"tag":{"name":"v1.2.3"}}})",
                     R"({"release":{"tag":{"name":"v1.2.3"}}})",R"({"release":{"release":{"is_prerelease":false},"tag":{"name":"v1.2.3/url"}}})"})
  reject([&]{giteeTag(invalid,true);});
 stop_source cancelled;
 int calls=0;
 reject([&]{giteeRelease([&](S,size_t)->string{++calls;cancelled.request_stop();throw S(L"cancelled");},cancelled.get_token());});
 check(calls==1,L"cancelled page does not start an API request");
 for(bool corrupt:{false,true}){
  calls=0;
  reject([&]{giteeRelease([&](S url,size_t){
   ++calls;
   if(url==giteeLatest)return corrupt?page:releasePage("0.0.1");
   return corrupt?text+"x":text;
  });});
  check(calls==2,L"no metadata fallback after bad signature or mismatched version");
 }
 cout<<"Gitee public release, fallback, cancellation and signed manifest binding PASS"<<endl;
 string channel;
 Checker mirrors;
 mirrors.get=[&](DownloadSession&,S url,size_t cap,stop_token,atomic<unsigned>*){return mirror(url,cap);};
 auto offer=mirrors.checkSources(installed,{},channel);
 mirrors.stopRequests();
 check(offer.gitee&&channel==rel.tag&&offer.notes==rel.notes,L"Gitee only and verified notes");
 check(mirrors.checkSources(parse(rel.tag),{},channel).tag.empty(),L"no download on same mirror version");
 mirrors.close();
 auto copy=fetch(offer,[&](S url,size_t cap){
  check(url==path+L"panZip.exe"&&cap==rel.size&&alternate(url)==S(releases)+L"v"+decode(rel.tag)+L"/panZip.exe"&&
        alternate(alternate(url))==url,L"switch source with pinned version");
  return app;
 });
 check(copy.data==app,L"mirror package");
 reject([&]{fetch(offer,[&](S,size_t){return string(app.size(),'x');});});
 reject([]{split(L"https://gitee.com.invalid/x",true);});
 reject([]{split(L"https://foruda.gitee.com/x");});
 reject([]{split(L"https://github.com/x",true);});
 check(split(L"https://foruda.gitee.com/x",true).path==L"/x",L"Gitee delivery host");
 for(string bad:{"{}", "null","<html>",R"({"prerelease":false,"tag_name":"v1.2.3/other"})",
                 R"({"prerelease":true,"tag_name":"v1.2.3"})",R"({"prerelease":false,"tag_name":"v0.0.1"})"})
  reject([&]{giteeRelease([&](S url,size_t){return url==giteeApi?bad:text;});});
 reject([&]{giteeRelease([&](S url,size_t){return url==giteeApi?json:text+"x";});});
 Probe a{rel,{},12},b{offer,{},8};
 check(chooseSource(a,b).gitee,L"faster Gitee");
 a.finished=5;check(!chooseSource(a,b).gitee,L"faster GitHub");
 b.release.sha.back()^=1;reject([&]{chooseSource(a,b);});
 b.release=offer;b.release.tag="0.0.1";b.finished=1;
 check(!chooseSource(a,b).gitee,L"stale mirror ignored");
 b.release=offer;a.release.tag="0.0.1";a.finished=0;
 check(chooseSource(a,b).gitee,L"stale primary ignored");
 Checker dual;
 atomic<int> downloads=0;
 dual.get=[&](DownloadSession&,S url,size_t cap,stop_token,atomic<unsigned>* received){
  if(received){++downloads;check(url==path+L"panZip.exe",L"confirmed mirror only");return app;}
  return mirror(url,cap);
 };
 dual.start(nullptr,true,installed);
 dual.finish(nullptr,[](HWND,const Release&){return IDCANCEL;});
 check(!downloads&&!dual.ready,L"mirror requires consent");
 dual.start(nullptr,true,installed);
 dual.finish(nullptr,[](HWND,const Release&){return IDYES;});dual.finish(nullptr);
 check(downloads==1&&dual.ready&&dual.pkg.data==app,L"one approved mirror download");
 dual.cancel();dual.close();
 cout<<"Gitee, offline primary, pinned switch, signed metadata, conflicts, consent and single download PASS"<<endl;
}
void testReplacement(const P& app,const Release& rel){
 auto target=home/L"被占用的旧版.exe",source=pending(home,rel.sha);
 fs::copy_file(executable,target);fs::copy_file(app,source);
 auto before=hex(digest(loadFile(target)));
 P updated;
 Handle lock(CreateFileW(target.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr));
 check(lock.h!=INVALID_HANDLE_VALUE,L"cannot lock old version");
 int prompts=0;
 auto blocked=[&](const P& file,DWORD error){
  check(file==target&&(error==ERROR_ACCESS_DENIED||error==ERROR_SHARING_VIOLATION),L"missing locked path or error");
  ++prompts;return false;
 };
 check(replaceUpdate(source,target,before,updated,blocked)==9&&prompts==1,L"cancel locked replacement");
 check(fs::exists(source)&&hex(digest(loadFile(target)))==before,L"cancel changed target");
 auto retry=[&](const P& file,DWORD error){
  blocked(file,error);check(prompts==2,L"retry loop");lock.close();return true;
 };
 check(replaceUpdate(source,target,L"wrong",updated,blocked)==8&&fs::exists(source),L"changed target");
 check(!replaceUpdate(source,target,before,updated,retry)&&prompts==2&&!fs::exists(source)
       &&digest(loadFile(target))==rel.sha,L"retry after release");
 cout<<"Locked update: report error, cancel, reject changed target, release and retry PASS"<<endl;
}
int wmain(int argc,wchar_t** argv){
 try{
  if(argc!=4&&argc!=5&&!(argc==3&&S(argv[1])==L"--check-asset"))return 2;
  const string expected=argc==5?utf8(argv[4]):version;
  executable=fs::absolute(argv[0]);home=executable.parent_path();
  auto installed=fileVersion(executable);
  // 只读网络测试在隔离 HKCU 之前运行，保留系统中实际的用户代理设置。
  if(fs::path(argv[1]).filename()==L"race.update"){
   Checker online;
   auto start=GetTickCount64();
   online.start(nullptr,true,installed);
   auto status=online.finish(nullptr,[](HWND,const Release&){return IDYES;});
   auto checked=GetTickCount64();
   check(online.downloading()&&online.offer.tag==expected&&online.offer.notes==verify(loadFile(argv[3])).notes,status);
   cout<<"Live signed offer via "<<(online.offer.gitee?"Gitee":"GitHub")<<" in "<<checked-start<<" ms"<<endl;
   status=online.finish(nullptr);
   check(online.ready&&online.pkg.data==loadFile(argv[2]),status);
   cout<<"Live confirmed download and verification in "<<GetTickCount64()-checked<<" ms PASS"<<endl;
   online.cancel();online.close();
  }
  if(S(argv[1]).find(L"live.update")!=S::npos){
   DownloadSession online,mirrorSession;
   auto mirror=giteeRelease([&](S url,size_t cap){
    check(url!=giteeApi,L"live public Gitee page unavailable");
    return mirrorSession.download(url,cap,{},nullptr);
   });
   cout<<"Live Gitee public release without API "<<mirror.tag<<" PASS"<<endl;
   check(mirror.tag==expected&&mirror.notes==verify(loadFile(argv[3])).notes,L"live Gitee notes");
   atomic<unsigned> mirrorBytes=0;
   auto fromMirror=fetch(mirror,[&](S url,size_t cap){return mirrorSession.download(url,cap,{},&mirrorBytes);});
   check(!mirrorSession.retried&&fromMirror.data==loadFile(argv[2])&&mirrorBytes==mirror.size,L"live Gitee package");
   cout<<"Gitee signed channel "<<mirror.tag<<" bytes "<<mirrorBytes.load()<<" PASS"<<endl;
   atomic<unsigned> bytesRead=0;
   auto get=[&](S url,size_t cap){return online.download(url,cap,{},url==localizedUrl||url==manifestUrl||url==legacyManifestUrl?nullptr:&bytesRead);};
   auto offer=latest(installed,get);
   check(offer.tag==expected&&!offer.notes.empty()&&offer.notes==verify(loadFile(argv[3])).notes,L"live release notes");
   auto session=online.session.get();
   auto server=online.servers.at(L"github.com").get();
   auto live=fetch(offer,get);
   if(!online.retried)
    check(session&&online.session.get()==session&&server&&online.servers.at(L"github.com").get()==server,L"reuse GitHub connection");
   cout<<"Signed channel "<<offer.tag<<" bytes "<<bytesRead.load()<<"/"<<offer.size<<" retry "<<online.retried<<endl;
   check(get(legacyManifestUrl,512)==loadFile(argv[1]),L"legacy manifest mismatch");
   check(bytesRead==live.data.size()&&live.data==loadFile(argv[2]),L"live download mismatch");cout<<"GitHub update, signed notes and legacy manifest PASS"<<endl;
  }
  TestRegistry isolated;
  check(!takeInstallNotice(executable),L"no notice before replacement");
  rememberInstall(executable);
  check(!takeInstallNotice(home/L"other.exe")&&takeInstallNotice(executable)&&!takeInstallNotice(executable),L"one notice for updated path");
  DownloadProgress meter;int percent=-1;
  meter.reset(100);
  check(meter.describe(4096,5000,percent).find(L"连接")!=S::npos&&percent==0,L"waiting");
  meter.received=1024;
  check(meter.describe(4096,6100,percent).find(L"估算")!=S::npos&&percent==25&&!meter.speed,L"exclude connection delay");
  meter.received=1280;
  check(meter.describe(4096,6350,percent).find(L"约剩")==S::npos,L"wait for sampling interval");
  meter.received=1536;
  auto reading=meter.describe(4096,6600,percent);
  check(meter.speed==1024&&reading.find(sizeText(1024)+L"/s")!=S::npos&&reading.find(L"约剩 3 秒")!=S::npos,L"speed and ETA");
  check(meter.describe(4096,9600,percent).find(L"等待网络")!=S::npos&&!meter.speed,L"stall");
  meter.received=2048;
  check(meter.describe(4096,10600,percent).find(L"估算")!=S::npos&&!meter.speed,L"reset after stall");
  meter.received=3072;
  check(meter.describe(4096,11100,percent).find(L"约剩 1 秒")!=S::npos&&meter.speed==2048,L"resumed transfer rate");
  meter.received=3584;
  check(meter.describe(4096,15100,percent).find(L"估算")!=S::npos&&!meter.speed,L"resume after missed UI ticks");
  meter.received=4096;
  check(meter.describe(4096,15200,percent).find(L"校验")!=S::npos&&percent==100,L"verify before success");
  meter.reset(15300);check(!meter.received&&!meter.speed&&!meter.seen,L"meter reset");
  meter.received=4096;
  check(meter.describe(4096,15301,percent).find(L"校验")!=S::npos&&percent==100&&!meter.speed,L"single chunk");
  cout<<"Update notice, path isolation, progress, ETA and stall PASS"<<endl;
  check(enabled(),L"default disabled");enable(false);check(!enabled(),L"disable");enable(true);
  check(parse("1.10.0")>parse("1.9.9"),L"version order");
  for(auto tag:{"1.6","v1.6.0","1.6.0-rc","1.6.00","1.6.0.1"})reject([&]{parse(tag);});
  reject([]{split(L"http://github.com/x");});
  reject([]{split(L"https://github.com.invalid/x");});
  reject([]{split(L"https://github.com:8443/x");});
  {
   int count=0;
   auto retry=[&](bool again)->string{
    ++count;if(!again)throw RequestFailure{ERROR_WINHTTP_TIMEOUT,L"接收响应"};
    return "ok";
   };
   check(requestWithRetry(manifestUrl,{},retry)=="ok"&&count==2,L"manifest retry");
   auto denied=[&](S url,DWORD code,int expected){
    count=0;
    try{requestWithRetry(url,{},[&](bool)->string{++count;throw RequestFailure{code,L"发送请求"};});}
    catch(const S& msg){check(count==expected&&msg.find(to_wstring(code))!=S::npos,L"bounded retry and error code");return;}
    throw S(L"failure not reported");
   };
   denied(legacyManifestUrl,ERROR_WINHTTP_CONNECTION_ERROR,2);
   denied(manifestUrl,ERROR_WINHTTP_SECURE_FAILURE,1);
   denied(S(releases)+L"v3.3.0/panZip.exe",ERROR_WINHTTP_TIMEOUT,1);
   stop_source cancel;count=0;
   reject([&]{requestWithRetry(manifestUrl,cancel.get_token(),[&](bool)->string{
    ++count;cancel.request_stop();throw RequestFailure{ERROR_WINHTTP_CANNOT_CONNECT,L"连接服务器"};
   });});
   check(count==1,L"no retry on cancel");
   cout<<"Manifest retry, limit, diagnostic code, TLS failure, unapproved EXE exclusion and cancel PASS"<<endl;
  }
  DownloadSession offline;stop_source stopped;stopped.request_stop();
  reject([&]{offline.download(manifestUrl,manifestLimit,stopped.get_token(),nullptr);});
  check(!offline.session&&offline.servers.empty(),L"cancel before opening WinHTTP");
  Checker closed;closed.network=make_unique<DownloadSession>();closed.close();check(!closed.network,L"close clears session");
  if(S(argv[1])==L"--check-asset"){
   auto rel=verify(loadFile(argv[2]));
   Package sample{rel,download(S(releases)+L"v"+decode(rel.tag)+L"/panZip.exe",rel.size,{})};
   sample.validate();cout<<"GitHub asset PASS"<<endl;return 0;
  }
  auto legacy=loadFile(argv[1]),text=loadFile(argv[3]),app=loadFile(argv[2]);
  auto plain=verify(legacy),rel=verify(text);
  auto v3=P(argv[3]);v3.replace_extension();v3.replace_extension("v3.update");
  if(fs::exists(v3)){
   auto data=loadFile(v3);
   auto full=latest(installed,[&](S url,size_t cap){
    check(url==localizedUrl&&cap==localizedLimit,L"localized route");return data;
   });
   auto mirror=giteeRelease([&](S url,size_t cap){
    if(url==giteeLatest)return releasePage(rel.tag);
    check(url==S(giteeReleases)+L"v"+decode(rel.tag)+L"/panZip.v3.update"&&cap==localizedLimit,L"mirror v3 route");
    return data;
   });
   check(full.tag==rel.tag&&full.sha==rel.sha&&full.size==rel.size&&full.notes==rel.notes&&
         full.translations.size()==9&&full.translations==mirror.translations,L"localized metadata");
   for(DWORD id=1;id<=10;++id){
    i18n::active=i18n::Language(id);
    auto& lines=id==1?rel.notes:full.translations[id-2];
    check(lines.size()==rel.notes.size()&&updateDetails(full).ends_with(bulletList(lines,true)),L"language changed during check");
   }
   i18n::active=i18n::Language::Simplified;
   data[data.rfind('|')-1]^=1;
   int reads=0;
   reject([&]{latest(installed,[&](S,size_t){++reads;return data;});});
   check(reads==1,L"no downgrade after translated notes were changed");
   cout<<"Both sources, ten signed languages, language switch and tampering PASS"<<endl;
  }
  reject([&]{verify(text,true);});
  reject([]{readNotes(string(129,'a'),true);});
  testMirrors(installed,rel,text,app);
  testSourceRace(installed,rel,text,app);
  check(plain.notes.empty()&&!rel.notes.empty()&&plain.tag==rel.tag&&plain.size==rel.size&&plain.sha==rel.sha,
        L"both manifests must describe the same executable");
  check(rel.tag==expected&&fileVersion(argv[2])==parse(expected)&&parse(expected)>installed&&
        updateDetails(rel).find(sizeText(rel.size))!=S::npos,L"target version and size");
  for(auto& note:rel.notes)check(updateDetails(rel).find(note)!=S::npos,L"missing note");
  check(updateDetails(plain).find(L"•")==S::npos,L"empty legacy summary");
  auto notesAt=text.rfind('|',text.rfind('|')-1)+1;
  auto changed=text.substr(0,notesAt)+"altered"+text.substr(text.rfind('|'));
  reject([&]{verify(changed);});
  reject([&]{verify(text+string(manifestLimit,' '));});
  reject([&]{verify(legacy+"|added");});
  for(auto bad:{"","\n","a\n\nb","a\nb\nc\nd","a|b","\xc3\x28","\rline","a\tb"," \nline","a\xe2\x80\xae" "b"})reject([&]{readNotes(bad);});
  reject([&]{readNotes(string("a\0b",3));});
  reject([&]{readNotes(string(37,'a'));});
  check(readNotes(string(36,'a')+"\nb\nc").size()==3,L"valid three lines");
  int attempts=0;
  auto absent=[&](S url,size_t cap){
   ++attempts;
   if(url==localizedUrl||url==manifestUrl)throw MissingManifest{};
   check(url==legacyManifestUrl&&cap==512,L"missing attachment route");return legacy;
  };
  check(latest(installed,absent).tag==rel.tag&&attempts==3,L"missing v3 and v2 falls back to signed v1");
  auto corrupt=[&](S url,size_t){++attempts;if(url==localizedUrl)throw MissingManifest{};return url==manifestUrl?changed:legacy;};
  reject([&]{latest(installed,corrupt);});
  check(attempts==5,L"bad signature must not fall back");
  cout<<"Signed change list, malformed notes, compatibility and no downgrade on tampering PASS"<<endl;
  testReplacement(argv[2],rel);
  auto invalid=text;invalid.back()=invalid.back()=='0'?'1':'0';
  reject([&]{verify(invalid);});reject([&]{verify(text+"extra");});
  invalid=text;invalid[invalid.find('|')+1]='9';reject([&]{verify(invalid);});
  int calls=0;
  auto mock=[&](S url,size_t cap){
   if(url==localizedUrl)throw MissingManifest{};
   ++calls;if(url==manifestUrl){check(cap==manifestLimit,L"manifest limit");return text;}
   check(cap==app.size()&&url==S(releases)+L"v"+decode(rel.tag)+L"/panZip.exe",L"download route");return app;
  };
  check(latest(parse(rel.tag),mock).tag.empty()&&latest({99,0,0},mock).tag.empty()&&calls==2,L"downgrade");
  auto pkg=fetch(latest(installed,mock),mock);pkg.validate();
  pkg.data.back()^=1;reject([&]{pkg.validate();});pkg.data.pop_back();reject([&]{pkg.validate();});
  cout<<"version, settings, HTTPS, signature, hash, truncation and no downgrade PASS"<<endl;
  auto transport=[&](DownloadSession&,S url,size_t cap,stop_token,atomic<unsigned>* received){
   if(giteeUrl(url))throw S(L"mirror offline");
   check((url==manifestUrl||url==localizedUrl)==(received==nullptr),L"progress applies to EXE only");
   auto data=mock(url,cap);if(received)received->store(unsigned(data.size()));return data;
  };
  auto yes=[](HWND,const Release&){return IDYES;};
  auto never=[](HWND,const Release&)->int{throw S(L"unexpected prompt");};
  calls=0;
  Checker channel;channel.get=transport;
  channel.start(nullptr,true,parse(rel.tag));
  auto same=channel.finish(nullptr,never);
  check(same.find(L"已安装 "+decode(rel.tag))!=S::npos&&same.find(L"自动更新通道 "+decode(rel.tag))!=S::npos,L"same-channel status");
  channel.start(nullptr,true,{99,0,0});
  auto ahead=channel.finish(nullptr,never);
  check(ahead.find(L"已安装 99.0.0")!=S::npos&&ahead.find(L"自动更新通道 "+decode(rel.tag))!=S::npos,L"ahead of channel");
  channel.start(nullptr,false,{99,0,0});
  check(channel.finish(nullptr,never).empty()&&calls==3&&!channel.ready,L"silent background checks");
  channel.close();calls=0;
  Checker first;first.get=transport;
  first.start(nullptr,false,installed);
  first.finish(nullptr,[](HWND,const Release& offer){
   check(!offer.notes.empty()&&updateDetails(offer).find(offer.notes.front())!=S::npos,L"prompt notes before consent");
   return IDNO;
  });first.close();
  check(calls==1&&skipped(rel.tag)&&!skipped("99.0.1")&&!fs::exists(pending(home,rel.sha)),L"skip without binary");
  // 注入离线传输，检查清单和 EXE 两个线程只在用户同意后交接本轮会话。
  DownloadSession* opened=nullptr;
  checker.get=[&](DownloadSession& session,S url,size_t cap,stop_token token,atomic<unsigned>* received){
   if(giteeUrl(url))throw S(L"mirror offline");
   if(url==localizedUrl||url.ends_with(L"/panZip.v3.update"))throw MissingManifest{};
   if(url==manifestUrl){
    check(!session.retried,L"do not carry sessions across checks");
    session.retried=true;opened=&session;
   }else check(session.retried&&opened==&session,L"same session after approval");
   return transport(session,url,cap,token,received);
  };
  checker.start(nullptr,false,installed);checker.finish(nullptr,never);
  checker.start(nullptr,true,installed);checker.finish(nullptr,[](HWND,const Release&){return IDCANCEL;});
  check(calls==3&&!checker.ready&&!checker.network,L"skip survives restart, close does not approve");
  check(skip("99.0.1"),L"simulate different skipped version");
  Checker another;another.get=transport;
  another.start(nullptr,false,installed);another.finish(nullptr,[](HWND,const Release&){return IDCANCEL;});
  another.start(nullptr,false,installed);another.finish(nullptr,never);
  check(calls==5&&!another.ready,L"different version prompts, dismiss for session");
  checker.start(nullptr,true,installed);checker.finish(nullptr,yes);checker.cancel();checker.finish(nullptr,never);
  check(!checker.network,L"canceled transfer clears session");
  checker.close();check(!fs::exists(pending(home,rel.sha)),L"cancel approved download");
  enable(false);checker.start(nullptr,false);check(!checker.worker.joinable(),L"auto check off");
  checker.start(nullptr,true,installed);checker.finish(nullptr,yes);checker.finish(nullptr,never);
  check(checker.ready&&!checker.downloading()&&checker.progress.received==app.size()&&checker.pkg.data==app&&calls==9,L"manual approval downloads exact version");
  check(!checker.network,L"download complete clears session");
  cout<<"Skip, restart, manual override, cancel, consent before EXE download PASS"<<endl;
  checker.close();
  cout<<"handoff started"<<endl;
  return 0;
 }catch(const S& e){cerr<<utf8(e)<<" ("<<GetLastError()<<")"<<endl;return 1;}
}
