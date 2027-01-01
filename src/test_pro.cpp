#include "core.hpp"
#include "archive_search.hpp"
#include "archive_ops.hpp"
#include "extras.hpp"
#include <iostream>
#include <random>
void write(P p,string data){ofstream o(p,ios::binary);o.write(data.data(),data.size());o.close();check(o.good(),L"write");}
string read(P p){ifstream f(p,ios::binary);return {istreambuf_iterator<char>(f),istreambuf_iterator<char>()};}
string_view resource(int){throw S(L"unexpected resource");}
#include "test_shell.hpp"
#include "test_disk_tasks.hpp"
void testEnginePipes(const P& dir){
 Stage stage(dir);auto input=stage.path/L"payload.bin";
 string bytes((1u<<20)+289,'X');bytes.front()='\0';bytes.back()='Z';write(input,bytes);
 auto file=pack({input},stage.path/L"pipe.zip");
 vector<S> args={L"x",L"-so",L"-bse0",L"-bsp0",L"--",file.native()};
 auto capture=[&]{
  auto r=engine(args,false,{},bytes.size());success(r);
  check(r.data==bytes,L"pipe truncated at buffer boundary");
 };
 capture();
 bool limited=false,stopped=false,failed=false;
 try{engine(args,false,{},bytes.size()-1);}catch(const S& err){limited=err.find(L"容量限制")!=S::npos;}
 check(limited,L"missing output limit");
 try{
  engine(args,false,{},0,{},false,[](const unsigned char*,DWORD){cancelTask=true;checkpoint();});
 }catch(const S& err){stopped=err==L"操作已取消";}
 cancelTask=false;check(stopped,L"stream cancellation");
 try{
  engine({L"a",L"-tzip",L"-sipipe.bin",L"--",(stage.path/L"in.zip").native()},false,{},4096,{},false,{},
         [](HANDLE){throw S(L"source unavailable");});
 }catch(const S& err){failed=err==L"source unavailable";}
 check(failed,L"pipe input failure");capture();
 cout<<"Engine output, exact limits, cancellation, source failure and retry PASS"<<endl;
}
void testRarGroups(){
 fengzip::rar::Archive a;
 a.five=true;a.volumes=1;a.total=8u<<20;a.files.resize(5);
 for(auto& f:a.files){f.method=3;f.size=2u<<20;f.dictionary=8u<<20;}
 a.files[1].size=0;
 vector<bool> selected{true,true,false,true,true};
 auto groups=rarWin::groups(a,selected,16ull<<30);
 auto count=min(3u,max(1u,thread::hardware_concurrency()));
 check(groups.size()==(count>1?count:0),L"RAR independent workers");
 if(count>1)for(size_t i=0;i<selected.size();++i){
  unsigned hits=0;
  for(auto& group:groups)hits+=group[i];
  check(hits==unsigned(selected[i]),L"RAR selection partition");
 }
 check(rarWin::groups(a,selected,32u<<20).empty(),L"RAR memory limit");
 auto serial=[&]{return rarWin::groups(a,selected,16ull<<30).empty();};
 auto& f=a.files.back();
 f.solid=true;check(serial(),L"solid RAR");f.solid=false;
 f.crypt.enabled=true;check(serial(),L"encrypted RAR");f.crypt.enabled=false;
 a.volumes=2;check(serial(),L"split RAR");a.volumes=1;
 // 达到 2 GiB 后仍按字典预算判断，不能让整个包大小决定线程数。
 a.total=4ull<<30;
 for(auto& file:a.files)if(file.size)file.size=1ull<<30;
 check(rarWin::groups(a,selected,16ull<<30)==groups,L"large RAR partition");
 check(rarWin::groups(a,selected,32u<<20).empty(),L"large RAR memory cap");
 a.files[0].size=a.files[3].size=a.files[4].size=UINT64_MAX/3;
 a.files[2].size=0;a.total=UINT64_MAX;
 check(rarWin::groups(a,selected,16ull<<30)==groups,L"RAR partition overflow");
 cout<<"RAR independent workers, selection and serial fallbacks PASS"<<endl;
}
void testStreamDisk(const P& dir){
 auto path=dir/L"bulk-stream";fs::create_directories(path);
 constexpr size_t chunk=ZipWritePacer::chunk;
 Archive a;
 auto rar=make_shared<fengzip::rar::Archive>();a.rar=rar;
 string bytes(4*chunk+19,0);
 for(size_t i=0;i<bytes.size();++i)bytes[i]=char(i*17+i/19);
 for(auto n:{0u,17u,4095u,4096u,unsigned(chunk-1),unsigned(chunk),unsigned(chunk+1),unsigned(2*chunk-1),unsigned(2*chunk),unsigned(2*chunk+1),unsigned(bytes.size())}){
  Entry e;e.size=n;e.name=to_wstring(n);a.files.push_back(e);rar->files.emplace_back();
 }
 // 模式 3 覆盖固态盘上的固实 RAR，按文件切块后由同一线程顺序写入。
 for(int mode:{0,1,2,3}){
  StreamDisk disk(path);
  disk.pacer.fast=mode==1||mode==3;
  disk.pacer.serviceRate=200*disk.pacer.MiB;
  if(!mode&&disk.pacer.volume.h){
   disk.pacer.last.QueueDepth=0;
   check(disk.pacer.mergeStreamBlocks(),L"merge on idle spindle");
   disk.pacer.busy=true;check(!disk.pacer.mergeStreamBlocks(),L"no merge on busy spindle");
   disk.pacer.busy=false;disk.pacer.serviceRate=40*disk.pacer.MiB;
   check(!disk.pacer.mergeStreamBlocks(),L"slow spindle keeps short requests");
   disk.pacer.serviceRate=200*disk.pacer.MiB;
  }
  if(mode==2)disk.pacer.volume.close();
  archiveNames::Destinations paths(path,a,{},false);
  StreamOutput sink{a,paths,false,nullptr,&disk};
  doneBytes=0;U total=0;
  sink.open(0);sink.close();
  auto sendFiles=[&](const auto& send){
   for(size_t i=1;i<a.files.size();++i){
    size_t n=size_t(a.files[i].size);total+=n;
    for(size_t pos=0;pos<n;){
     auto take=min<size_t>(n-pos,65537);
     send(i,reinterpret_cast<const unsigned char*>(bytes.data()+pos),take);pos+=take;
    }
   }
  };
  if(mode==1)sendFiles(ref(sink));
  else streamFilePipeline<ZipWritePacer::streamBlock>(sendFiles,ref(sink),true,[&]{disk.queue.checkRun();},
                                  [&](exception_ptr e){disk.queue.fail(e);});
  sink.close();check(doneBytes==total,L"stream progress counted once");
  for(auto& e:a.files){
   auto file=path/e.name;
   check(fs::file_size(file)==e.size&&read(file)==bytes.substr(0,e.size),L"stream exact tail");
   fs::remove(file);
  }
 }
 StreamDisk disk(path);
 auto& model=disk.pacer;
 model.memory(4ull<<30);model.bandwidth=0;
 check(disk.window()==model.memoryCap,L"stream cold start uses free memory");
 model.bandwidth=40*model.MiB;model.resize();
 check(disk.window()==100*model.MiB,L"stream window follows physical bandwidth");
 model.busy=true;
 check(disk.window()==100*model.MiB-U(model.bandwidth*model.readBudget()),L"brief burst reserves one read budget");
 model.slowSeconds=model.period;
 check(disk.window()==75*model.MiB,L"shrink stream window on queue growth and slow reads");
 model.busy=false;model.slowSeconds=0;model.memory(8u<<20);
 check(disk.window()==chunk,L"one block on very low memory");
 bool cancelled=false;
 cancelTask=true;
 try{disk.admit(1);}catch(const S& reason){cancelled=reason==L"操作已取消";}
 cancelTask=false;check(cancelled,L"stream stops before sending another chunk");
 bool stopped=false;
 disk.queue.fail(make_exception_ptr(S(L"first worker failed")));
 try{disk.admit(1);}catch(const S& reason){stopped=reason==L"first worker failed";}
 check(stopped,L"stream carries the original failure to other workers");
 // 写端报错时，解码端即使正处于暂停，也必须收到首个错误。
 ZipWriteQueue shared;
 stopped=false;
 auto poll=[&]{shared.checkRun();};
 try{
  streamFilePipeline<chunk>([&](const auto& send){
   send(1,reinterpret_cast<const unsigned char*>(bytes.data()),chunk);
   auto until=chrono::steady_clock::now()+chrono::seconds(3);
   while(!shared.failed&&chrono::steady_clock::now()<until)this_thread::yield();
   check(shared.failed,L"writer did not signal");poll();
  },[](size_t,const unsigned char*,size_t){pausedTask=true;throw S(L"disk full");},
  true,poll,[&](exception_ptr e){shared.fail(e);});
 }catch(const S& reason){stopped=reason==L"disk full";}
 pausedTask=false;
 check(stopped&&shared.failed,L"paused decoder sees disk failure");
 cout<<"RAR and 7Z shared writer, empty items, boundaries and exact progress PASS"<<endl;
}
void testRarLimits(){
 namespace rr=fengzip::rar;
 // 单条跳回自身的虚拟指令，验证步数耗尽和用户取消都能退出。
 rr::VmCall call;call.program=make_shared<rr::VmProgram>();
 call.program->code={0x40,0x40,0};
 rr::Buffer bytes{65};
 rr::Size budget=32;
 bool stopped=false;
 try{rr::FilterVm().apply(bytes,0,call,{},budget);}
 catch(const rr::Unsupported&){stopped=true;}
 check(stopped&&!budget&&bytes[0]==65,L"RAR VM instruction limit");
 budget=100000;stopped=false;
 try{rr::FilterVm().apply(bytes,0,call,[]{throw S(L"cancel");},budget);}
 catch(const S& s){stopped=s==L"cancel";}
 check(stopped&&budget==100000,L"RAR VM cancellation");
 rr::History history;
 auto& window=history.window;unsigned pages=0;
 window.beforeGrow=[&]{if(++pages>2)throw S(L"memory");};
 history.reset(64ull<<30);
 window.put(0,42);window.put(window.size()-1,99);
 check(pages==2&&window.get(0)==42&&window.get(window.size()-1)==99,L"RAR sparse pages");
 // 在环形字典边界预置历史，解码距离码 71 的最大值，实际只占用首尾两页。
 history.head=2*window.size()-2;
 string original="ABCDE",actual;
 for(size_t i=0;i<original.size();++i)window.put((history.head+i)%window.size(),original[i]);
 rr::Byte widths[306]{};
 widths[262]=1;history.code.main.build(widths,306);
 widths[71]=1;history.code.distance.build(widths,80);
 widths[15]=1;history.code.low.build(widths,16);
 history.code.valid=true;
 rr::Byte packed[]={0x40,0x1f,5,0x3f,0xff,0xff,0xff,0};
 rr::Poll poll;
 size_t pos=0;
 rr::Input input([&](auto p,size_t n){memcpy(p,packed+pos,n);pos+=n;},sizeof(packed),poll);
 rr::Decoder decoder(history,original.size(),[&](auto p,size_t n){actual.append((const char*)p,n);},poll);
 decoder.run(input,false,true,true,0,libdeflate_crc32(0,original.data(),original.size()),{},true,{});
 check(actual==original&&pages==2&&history.recent[0]==(64ull<<30),L"64 GiB RAR dictionary wrap");
 stopped=false;
 try{window.put(1u<<20,0);}catch(const S& s){stopped=s==L"memory";}
 check(stopped&&pages==3,L"RAR low memory stop");
 cout<<"RAR VM limits, cancellation and sparse dictionary PASS"<<endl;
}
void testRarPassword(const P& dir){
 auto base=home/L"build/v11";
 auto key=make_shared<Secret>(),other=make_shared<Secret>();
 // libarchive 公开测试样本使用的两个密码。
 key->value=L"password";other->value=L"password2";
 // 早期样本的公开密码均为 password。验证真实输出及输错后清理。
 for(auto name:{L"early-STOREPWD.RAR",L"early-README_password=password.rar",L"early-readme_154_password.rar",
                L"early-comment_psw.rar",L"early-ESPLIT.R01"}){
  auto file=base/name;
  auto item=inspect(file,0,key);
  check(item.rar&&item.files.at(0).enc,L"legacy RAR encryption");
  auto out=unpack(item,dir/(S(name)+L"-ok"),false,{},false,false);
  if(S(name)==L"early-comment_psw.rar"){
   check(read(out/L"FILE1.TXT")=="file1\r\n"&&read(out/L"FILE2.TXT")=="file2\r\n",L"2.02 payload");
  }else check(fs::file_size(out)==item.files.front().size,L"legacy RAR length");
  bool rejected=false;
  auto bad=dir/(S(name)+L"-bad");
  try{unpack(inspect(file,0,other),bad,false,{},false,false);}catch(...){rejected=true;}
  check(rejected&&fs::is_empty(bad),L"legacy RAR wrong password");
 }
 cout<<"RAR 1.4/1.5/2.02 encrypted files and encrypted split PASS"<<endl;
 for(auto version:{L"4",L"5"}){
  auto path=base/(S(L"test_read_format_rar")+version+L"_encrypted.rar");
  auto mixed=inspect(path);
  check(mixed.rar&&mixed.files.size()==4&&!mixed.files[0].enc&&mixed.files[1].enc,L"mixed encryption");
  unpack(mixed,{},true,{0,2},false,false);
  for(int i:{1,3}){
   auto unlocked=inspect(path,0,i==1?key:other);
   Preview p;preview(unlocked,unlocked.files[i],p);
   check(p.text==L"This is from "+unlocked.files[i].name,L"encrypted preview");
   auto file=unpack(unlocked,dir/L"selected-rar",false,{i},false,false);
   check(read(file)==utf8(p.text),L"encrypted selection");
  }
  auto failed=dir/L"bad-password";
  bool rejected=false;
  try{unpack(inspect(path,0,other),failed,false,{0,1},false,false);}
  catch(...){rejected=true;}
  check(rejected&&fs::is_empty(failed),L"wrong key cleanup");
  for(S suffix:{L"_encrypted_filenames",L"_solid_encrypted",L"_solid_encrypted_filenames"}){
   auto file=base/(S(L"test_read_format_rar")+version+suffix+L".rar");
   auto locked=inspect(file);bool names=suffix.ends_with(L"filenames");
   check(locked.locked==names&&(!names||locked.files.empty()),L"locked directory");
   if(names){
    rejected=false;
    try{inspect(file,0,other);}catch(...){rejected=true;}
    check(rejected,L"wrong directory key");
   }
   int requests=0;
   requestArchiveKey=[&](const P&){++requests;return key;};
   auto out=unpack(locked,dir/(S(version)+suffix));
   requestArchiveKey={};
   check(requests==1,L"prompt only once");
   for(S name:{L"a.txt",L"b.txt",L"c.txt",L"d.txt"})
    check(read(out/name)=="This is from "+utf8(name),L"decrypted file");
   auto open=inspect(file,0,key);
   unpack(open,{},true,{3},false,false);
  }
 }
 for(auto name:{L"rar3-comment-hpsw.rar",L"rar3-comment-psw.rar",L"rar5-hpsw.rar",L"rar5-psw.rar",L"rar5-psw-blake.rar"})
  unpack(inspect(base/name,0,key),{},true,{},false,false);
 // 复用真实 RAR5 文件头和密文，只改变分卷边界，不重新压缩或加密。
 auto original=read(base/L"rar5-psw.rar");
 auto crc=[](const string& bytes){return libdeflate_crc32(0,bytes.data(),bytes.size());};
 auto block=[&](const string& body){
  string text(1,char(body.size()));text+=body;
  auto sum=crc(text);return string(reinterpret_cast<const char*>(&sum),4)+text;
 };
 auto first=dir/L"cipher.part1.rar",last=dir/L"cipher.part2.rar";
 for(int i=0;i<2;++i){
  string part=original.substr(0,8);
  part+=block(i?string("\1\0\3\1",4):string("\1\0\1",3));
  string fields=original.substr(84,89),payload=original.substr(173+32*i,32);
  fields[1]=i?11:19;fields[3]=char(0xa0);
  if(!i){auto sum=crc(payload);memcpy(fields.data()+11,&sum,4);}
  part+=block(fields)+payload+block(string("\5\4",2)+char(!i));
  write(i?last:first,part);
 }
 auto combined=inspect(last,0,key);
 check(combined.rarVolumes.size()==2&&combined.files.size()==1&&combined.files.front().enc,L"split AES header");
 auto decoded=unpack(combined,dir/L"split-aes");
 string expected;
 for(int i=0;i<512;++i)expected+=to_string(i+1000).substr(1)+"\n";
 check(read(decoded)==expected,L"split AES CBC chain");
 write(last,read(last)+"x");
 bool changed=false;
 try{unpack(combined,{},true);}catch(const S&){changed=true;}
 check(changed,L"stale RAR part");
 auto data=inspect(base/L"rar5-psw.rar");
 requestArchiveKey=[](const P&){return Key{};};
 bool cancelled=false;
 try{unpack(data,dir/L"skip-locked");}catch(const S& msg){cancelled=msg==L"操作已取消";}
 requestArchiveKey={};
 check(cancelled&&!fs::exists(dir/L"skip-locked"),L"password cancel");
 auto split=inspect(base/L"rar5-vols.part3.rar");
 check(split.rar&&split.rarVolumes.size()==3&&split.files.size()==2,L"volume directory");
 auto chosen=unpack(split,dir/L"volume-item",false,{1});
 check(fs::file_size(chosen/L"smallfile.txt")==2050&&!fs::exists(chosen/L"bigfile.txt"),L"volume selection");
 cout<<"RAR encrypted names, solid, mixed keys, preview, cancellation, split selection PASS"<<endl;
}
void testSevenLevels(const P& dir){
 auto src=dir/L"levels";fs::create_directories(src);
 string bytes;bytes.reserve(1400000);
 uint32_t value=11;
 for(unsigned i=0;i<1400000;i++){
  value=value*1664525u+1013904223u;
  bytes.push_back(i%75000<26000?char(value>>24):char(i%251));
 }
 write(src/L"levels.bin",bytes);write(src/L"test.txt","hello");
 for(unsigned level:{0u,1u,3u,5u,7u,9u}){
  auto path=pack({src},dir/(to_wstring(level)+L".7z"),false,{},PackOptions{level,0});
  auto a=inspect(path);check(a.seven&&a.bytes==bytes.size()+5,L"7z levels");
  check(a.seven->folders.size()==(level?1:2),L"7z grouped blocks");
  for(auto& item:a.files)if(!item.dir)check(item.sharedPacked==bool(level),L"7z shared sizes");
  success(engine({L"t",L"-bso0",L"--",path.wstring()}));
  auto result=unpack(a,dir/L"levels-out");
  check(read(result/L"levels.bin")==bytes&&read(result/L"test.txt")=="hello",L"7z data");
 }
 cout<<"Native 7z: 0/1/3/5/7/9, substream checksums, shared sizes and external decoding PASS"<<endl;
}
void testSevenGroups(const P& dir){
 namespace sz=fengzip::seven;
 auto source=dir/L"groups";fs::create_directories(source);
 for(int i=0;i<6;i++)write(source/(to_wstring(i)+L".bin"),string(3u<<20,char('a'+i)));
 auto a=inspect(pack({source},dir/L"groups.7z"));
 check(a.seven&&a.seven->folders.size()==3,L"three native 7Z groups");
 auto& archive=*a.seven;
 vector<bool> selected(archive.files.size(),true);
 vector<const sz::Folder*> groups;
 auto plan=[&](U ram){return sevenWin::groupWorkers(archive,selected,groups,ram);};
 check(plan(16ull<<30)==min(3u,max(1u,thread::hardware_concurrency()))&&groups.size()==3,L"7Z concurrency");
 auto large=archive;
 large.total=3ull<<30;
 for(auto& folder:large.folders)folder.raw=1ull<<30;
 check(sevenWin::groupWorkers(large,selected,groups,16ull<<30)==min(3u,max(1u,thread::hardware_concurrency())),
       L"large 7Z keeps independent groups");
 check(plan(16u<<20)==1&&groups.size()==3,L"limited memory, no duplicate groups");
 auto nine=large;
 for(int i=0;i<2;++i)nine.folders.insert(nine.folders.end(),large.folders.begin(),large.folders.end());
 nine.total=9ull<<30;
 for(auto& f:nine.folders)f.codec={sz::Lzma2,{22}};
 check(sevenWin::groupWorkers(nine,selected,groups,16ull<<30)==min(3u,max(1u,thread::hardware_concurrency())),
       L"nine equal groups use at most three dictionaries per round");
 check(sevenWin::groupWorkers(nine,selected,groups,128u<<20,true)==1,L"integrity checks also honor memory budget");
 bool rejected=false;
 selected.pop_back();
 try{plan(1);}catch(const sz::Invalid&){rejected=true;}
 check(rejected,L"short selection");
 selected.assign(a.files.size(),false);
 vector<int> subset;
 for(int i:{0,2}){
  const auto& parts=archive.folders.at(i).parts;
  check(parts.size()==2,L"partial solid group");
  selected.at(parts[1].file)=true;subset.push_back(int(parts[1].file));
  if(!i)check(plan(16ull<<30)==1,L"single selected group");
 }
 plan(16ull<<30);
 check(groups.size()==2,L"skip unselected group");
 auto root=dir/L"group-out";unpack(a,root,false,subset);
 size_t seen=0;
 for(auto& file:fs::recursive_directory_iterator(root))if(file.is_regular_file()){
  ++seen;auto path=file.path();
  check(read(path)==read(source/path.filename()),L"selected 7Z data");
 }
 check(seen==2&&doneBytes==(6u<<20),L"selected 7Z sizes and progress");
 // 未选的同组文件也要做 CRC 校验。任意线程失败都不应留下可见成品。
 auto damaged=make_shared<sz::Archive>(archive);
 auto& sum=damaged->folders[2].parts[0].crc;
 check(sum.has_value(),L"member CRC");*sum^=1;
 auto broken=a;broken.seven=damaged;
 rejected=false;auto bad=dir/L"group-bad";
 try{unpack(broken,bad,false,subset);}catch(const sz::Invalid&){rejected=true;}
 check(rejected&&fs::is_empty(bad),L"unselected member corruption not published");
 cancelTask=true;
 bool stopped=false;
 try{
  ifstream in(a.file,ios::binary);
  archiveNames::Destinations paths(root,a,{},true);
  sevenWin::parallelGroups(a,paths,true,selected,groups,2,in);
 }catch(const S& reason){stopped=reason==L"操作已取消";}
 cancelTask=false;
 check(stopped,L"cancel parallel groups and join");
 cout<<"7Z independent groups, low memory, partial selection, CRC and cancellation PASS"<<endl;
}
void testIndex(const P& dir){
 namespace s=archiveSearch;
 auto root=dir/L"index-data",src=dir/L"index-items";fs::create_directories(root);fs::create_directories(src);
 for(int i=0;i<192;i++)write(src/(L"资料-"+to_wstring(i)+L".txt"),"test");
 auto zip=pack({src},dir/L"seed.zip");
 for(int i=0;i<320;i++)fs::copy_file(zip,root/(to_wstring(i)+L".zip"));
 vector<s::Hit> hits;
 s::IndexSession session;
 auto search=[&](bool use,unsigned expected,unsigned reused,unsigned indexed){
  s::Stats stats;hits.clear();auto start=chrono::steady_clock::now();
  s::scan(root,L"-191.txt",true,stats,[&](s::Hit h){hits.push_back(std::move(h));},false,use,&session);
  double elapsed=chrono::duration<double,milli>(chrono::steady_clock::now()-start).count();
  check(stats.scanned==expected&&hits.size()==expected&&stats.skipped==0&&stats.reused==reused&&stats.indexed==indexed&&
        !stats.indexError&&!stats.limited&&!stats.indexFull,L"index coverage");
  return elapsed;
 };
 s::clearIndex();
 auto median=[](auto run){
  vector<double> values;
  for(int i=0;i<5;i++)values.push_back(run());
  sort(values.begin(),values.end());return values[2];
 };
 auto baseline=median([&]{return search(false,320,0,0);});check(!s::hasIndex(),L"index opt-in");
 auto build=search(true,320,0,320);
 auto path=s::indexFile();auto token=read(path);
 auto time=fs::last_write_time(path);check(s::hasIndex()&&!token.empty(),L"index missing");
 auto cached=median([&]{return search(true,320,320,320);});
 check(fs::last_write_time(path)==time&&read(path)==token,L"identical index should not be rewritten");
 auto stale=hits[0];auto first=stale.source->file;
 check(s::reopen(stale).files.at(stale.index).name==stale.name,L"cached hit");
 fs::rename(first,dir/L"prior.zip");fs::copy_file(zip,first);fs::last_write_time(first,stale.source->modified);
 bool rejected=false;try{s::reopen(stale);}catch(const S&){rejected=true;}check(rejected,L"replaced source even with same time");
 fs::remove(hits[1].source->file);
 fs::copy_file(zip,root/L"新增.zip");
 auto partial=search(true,320,318,320);
 cout<<"Index 320 ZIPs / 61440 names: no index p50 "<<baseline<<" ms, build "<<build<<" ms, cached p50 "<<cached
     <<" ms, 318 reused "<<partial<<" ms, "<<fs::file_size(path)<<" bytes"<<endl;
 auto current=read(path);s::Stats cancelled;
 try{s::scan(root,L"txt",true,cancelled,[](auto){cancelTask=true;},false,true);}catch(const S&){}
 check(cancelTask&&read(path)==current,L"cancelled index changed");cancelTask=false;
 s::Stats limited;s::scan(root,L"txt",true,limited,[](auto){},false,true);
 check(limited.limited&&read(path)==current,L"truncated search replaced complete index");
 write(path,"invalid");search(true,320,0,320);
 fs::remove(first);search(true,319,319,319);
 s::NameIndex loaded;loaded.begin(root,true);
 check(!loaded.entries.contains(first)&&loaded.entries.size()==319,L"deleted file retained");
 s::clearIndex();s::clearIndex();check(!s::hasIndex()&&session.read()->empty()&&!session.content,L"clear index");
 cout<<"Index reuse, add, remove, replace, cancel, limit, corruption and clear PASS"<<endl;
 // 每个包使用不同的文件名。只替换本测试 ZIP 中等长的路径字段，不改变文件内容和 CRC。
 auto distinct=dir/L"distinct-index";fs::create_directory(distinct);
 auto seed=read(zip);
 vector<pair<size_t,size_t>> paths;
 for(int i=0;i<192;++i){
  auto name=utf8(L"资料-"+to_wstring(i)+L".txt");auto at=seed.find(name),second=seed.find(name,at+1);
  check(at!=string::npos&&second!=string::npos,L"zip sample path");
  paths.emplace_back(at,second);
 }
 for(unsigned id=0;id<320;++id){
  auto data=seed;
  for(unsigned i=0;i<paths.size();i++){
   auto [a,b]=paths[i];
   // 可复现的六字符编号，保留 -191.txt 作为查询条件。
   U code=(U(id*192+i)*135971+314159)%2176782336ull;
   for(int k=0;k<6;k++,code/=36)data[a+k]=data[b+k]="0123456789abcdefghijklmnopqrstuvwxyz"[code%36];
  }
  write(distinct/(to_wstring(id)+L".zip"),data);
 }
 root=distinct;
 baseline=median([&]{return search(false,320,0,0);});
 build=search(true,320,0,320);cached=median([&]{return search(true,320,320,320);});
 check(s::reopen(hits.front()).files[hits.front().index].name==hits.front().name,L"distinct index hit");
 unpack(inspect(root/L"222.zip"),{},true);
 cout<<"Index 320 distinct ZIPs: no index p50 "<<baseline<<" ms, build "<<build<<" ms, cached p50 "<<cached
     <<" ms, "<<fs::file_size(path)<<" bytes"<<endl;
 s::clearIndex();
}
void testSearch(const P& dir,const P& source){
 namespace search=archiveSearch;
 auto root=dir/L"搜索 样本",sub=root/L"子目录";
 fs::create_directories(sub);
 auto zip=pack({source},root/L"说明.ZIP");
 pack({source},sub/L"资料.7z");
 fs::copy_file(home/L"build/v11/test_read_format_rar5_stored.rar",root/L"资料.rar");
 write(root/L"broken.zip","broken");
 write(root/L"说明.txt","not an archive");
 auto key=make_shared<Secret>();key->value=L"Fixture-Only";
 pack({source},sub/L"locked.7z",false,key);
 vector<search::Hit> hits;
 auto collect=[&](search::Hit h){hits.push_back(std::move(h));};
 search::Stats shallow;
 search::scan(root,L" 说明.TXT ",false,shallow,collect);
 check(shallow.scanned==3&&shallow.skipped==1&&hits.size()==1&&hits[0].source->file==zip,L"shallow search");
 auto stale=hits.front();
 hits.clear();search::Stats deep;
 search::scan(root,L".TxT",true,deep,collect);
 check(deep.scanned==5&&deep.skipped==1&&deep.locked==1&&hits.size()==3,L"recursive search");
 for(const auto& h:hits){
  auto a=search::reopen(h);search::uniqueEntry(a,h);
  Preview p;preview(a,a.files[h.index],p);
  auto path=unpack(a,dir/L"结果",false,{h.index},false,false);
  if(h.name==L"helloworld.txt"){
   check(p.text==L"hello libarchive test suite!\r\n"&&read(path)=="hello libarchive test suite!\n",L"RAR selection");
  }else{
   check(p.text==L"original\r\n"&&read(path/L"说明.txt")=="original\n"&&!fs::exists(path/L"auxiliary.bin"),L"search selection");
  }
 }
 check(fs::exists(dir/L"结果/素材 (2)/说明.txt"),L"preserve both hits");
 search::Stats body;hits.clear();
 search::scan(root,L"ORIginAL",true,body,collect,true);
 check(hits.size()==2&&body.locked==1&&body.skipped==1,L"text in ZIP and 7Z");
 hits.clear();search::scan(root,L"libarchive",true,body,collect,true);
 check(hits.size()==1&&hits.front().name==L"helloworld.txt",L"RAR text");
 hits.clear();search::scan(root,L"说明.txt",true,body,collect,true);
 check(hits.empty(),L"text does not match name");
 search::Stats noMatch;
 search::scan(root,L"素材",true,noMatch,[](auto){throw S(L"directory matched");});
 bool stopped=false;
 try{
  search::Stats progress;
  search::scan(root,L".txt",true,progress,[](auto){cancelTask=true;});
 }catch(const S& e){stopped=e==L"操作已取消";}
 cancelTask=false;check(stopped,L"cancel search");
 hits.clear();search::Stats indexed;
 search::scan(root,L"说明",true,indexed,collect,false,true);
 check(indexed.indexed==3&&indexed.locked==1&&indexed.skipped==1,L"locked index exclusion");
 auto plain=localData::load(search::indexFile());
 auto includes=[&](const S& word){return plain.find(string((const char*)word.data(),word.size()*2))!=string::npos;};
 check(!includes(L"locked.7z")&&!includes(L"Fixture-Only")&&!includes(L"original"),L"no password or locked archive stored");
 auto token=read(search::indexFile());hits.clear();search::Stats plainText;
 search::scan(root,L"original",true,plainText,collect,true,true);
 check(hits.size()==2&&!plainText.reused&&!plainText.indexed&&read(search::indexFile())==token,L"no body indexing");
 search::clearIndex();
 auto previous=dir/L"original-search.zip";
 fs::rename(zip,previous);fs::copy_file(previous,zip);fs::last_write_time(zip,stale.source->modified);
 bool replaced=false;try{search::reopen(stale);}catch(const S&){replaced=true;}
 check(replaced,L"uncached search hit changed identity with same size and time");
 write(zip,"replaced");
 bool rejected=false;try{search::reopen(stale);}catch(const S&){rejected=true;}
 check(rejected,L"stale search hit");
 cout<<"archive search: ZIP/7Z/RAR, preview, extraction, collisions, recursion, locked, corrupt, cancel, stale PASS"<<endl;
}
// 在稀疏文件里构造合法的超大 Store 条目，后面再写入 65535 项。
// 复用正式 ZIP 本地头和中央目录写入器，不为测试创建几万个实际文件。
void zipLayout(const P& path){
 Handle file(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
 DWORD got=0;
 check(file.h!=INVALID_HANDLE_VALUE&&DeviceIoControl(file,FSCTL_SET_SPARSE,nullptr,0,nullptr,0,&got,nullptr),L"sparse file");
 file.close();ofstream out(path,ios::binary|ios::in);out.exceptions(ios::badbit|ios::failbit);
 zipWriter::Records records{out};
 vector<zipWriter::File> entries(65536);
 auto& head=entries.front();head.name="zero.bin";head.size=head.packed=1ull<<32;
 string zeros(1u<<20,0);
 for(int i=0;i<4096;i++)head.crc=libdeflate_crc32(head.crc,zeros.data(),zeros.size());
 U pos=records.header(head,false)+head.size;out.seekp(streamoff(pos));
 for(unsigned i=1;i<entries.size();i++){
  auto& item=entries[i];item.name=to_string(i)+".txt";item.offset=pos;
  if(i==entries.size()-1){item.crc=libdeflate_crc32(0,"tail",4);item.size=item.packed=4;}
  pos+=records.header(item,false);
  if(item.size){out.write("tail",4);pos+=4;}
 }
 records.finish(entries,pos);out.close();
 auto a=inspect(path);check(a.fast&&a.files.size()==65536&&a.files.back().offset>UINT32_MAX,L"ZIP64 writer offsets");
 unpack(a,{},true,{65535},false,false);
 // ZIP64 locator offsets are relative to the end record, before the comment.
 fstream update(path,ios::binary|ios::in|ios::out);
 update.seekp(-2,ios::end);update.write("\4\0note",6);update.close();
 auto annotated=zipDirectory::read(path);
 check(annotated&&annotated->files.back().offset==a.files.back().offset&&
       archiveComment(*annotated)==L"note",L"ZIP64 comment and offsets");
 unpack(*annotated,{},true,{65535},false,false);
}
int wmain(int argc,wchar_t** argv){
 if(argc==3&&S(argv[1])==L"--disk-holder")return diskTest::child(stoul(argv[2]));
 if(argc==3&&S(argv[1])==L"--zip64-layout"){
  try{zipLayout(argv[2]);return 0;}catch(const S& reason){cerr<<utf8(reason)<<endl;return 1;}
  catch(const exception& e){cerr<<e.what()<<endl;return 2;}
 }
 if(argc==5&&S(argv[1])==menu::zipDropArg&&P(argv[3]).filename()==L"A & B.txt"&&P(argv[4]).filename()==L"说明.txt"){
  auto work=P(argv[3]).parent_path();
  write(work/L"drop.tmp",utf8(S(argv[2])+L"\n"+argv[3]+L"\n"+argv[4]));
  fs::rename(work/L"drop.tmp",work/L"drop.received");return 0;
 }
 if(argc==4&&S(argv[1])==L"/zip"&&P(argv[2]).filename()==L"A & B.txt"&&P(argv[3]).filename()==L"说明.txt"){
  auto work=P(argv[2]).parent_path();
  write(work/L"child.pid",to_string(GetCurrentProcessId()));
  write(work/L"args.tmp",utf8(S(argv[2])+L"\n"+argv[3]));fs::rename(work/L"args.tmp",work/L"received");return 0;
 }
 if(argc!=2)return 1;home=fs::absolute(argv[1]);engineDir=home/L"build/7zip-26.06-norar";OleInitialize(nullptr);

 try{
  Stage scratch(home/L"build");auto dir=scratch.path;localData::storage()=dir/L"state";auto source=dir/L"素材";fs::create_directory(source);
  for(auto name:{L"con",L"aux .log",L"dir\\PrN.txt",L"nul",L"CONOUT$",L"conin$ .txt",L"lpt¹",L"com0",L"..\\file",L"a\\b.",L"a\\b ",L"\\\\server",L"dir:stream"})
   check(!safePath(name),L"reserved name or unsafe path accepted");
  check(safePath(L"hello\\console.log")&&safePath(L"目录\\computer.txt"),L"ordinary path");
  testShell(dir);
  diskTest::run(fs::absolute(argv[0]));
  {
   const auto& formats=saveFormats(false);
   vector<S> suffixes={L".zip",L".7z",L".zipx",L".tar",L".tar.gz",L".tar.bz2",L".tar.xz",L".tgz",L".tbz2",L".txz",L".gz",L".bz2",L".xz",L".iso",L".exe",L".lzh"};
   check(formats.size()==suffixes.size()&&saveFormats(true).size()==2,L"save formats");
   for(DWORD i=1;i<=formats.size();++i){
    auto result=dir/(L"项目.1"+suffixes[i-1]);
    check(saveName(dir/L"项目.1.zip",formats,i)==result,L"change format");
    check(saveName(result,formats,1)==result&&saveName(result,formats,i)==result,L"typed extension");
   }
   check(saveName(dir/L"资料.tar",formats,5)==dir/L"资料.tar.gz",L"tar to tar.gz");
   check(saveName(dir/L"资料.TAR.GZ",formats,7)==dir/L"资料.tar.xz",L"switch compound suffix");
   check(saveName(dir/L"资料",formats,6)==dir/L"资料.tar.bz2",L"missing extension");
   check(saveName(dir/L"资料.zip",saveFormats(true),2)==dir/L"资料.7z",L"secure formats");
   cout<<"Save dialog formats, manual suffix and compound suffix changes PASS"<<endl;
  }
  {
   // 检查非整页长度、映射对象释放以及仅写句柄的回退条件。
   P path=dir/L"mapped.bin";
   // 前段让压缩输入跨多个读取块，后段保留可压缩数据，保证实际使用 Deflate。
   string bytes((3u<<20)+97,'a');bytes.back()='c';
   mt19937 rng(310);generate_n(bytes.begin(),2u<<20,[&]{return char(rng()&255);});
   auto data=reinterpret_cast<const unsigned char*>(bytes.data());
   Handle file(CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
   constexpr U MiB=ZipDiskModel::MiB;
   ZipWritePacer pacer;
   pacer.fast=true;pacer.memory(12ull<<30);
   DISK_PERFORMANCE io{};
   auto step=[&](unsigned speed,unsigned idle,DWORD depth,long long read){
    io.QueryTime.QuadPart+=2000000;io.IdleTime.QuadPart+=20000*idle;io.QueueDepth=depth;
    io.ReadCount++;io.ReadTime.QuadPart+=read;
    io.BytesWritten.QuadPart+=speed*MiB/5;
    pacer.adjust(io);
   };
   step(140,5,1,600);
   check(pacer.limit==350*MiB&&!pacer.busy,L"window follows bandwidth");
   for(int i=0;i<20;++i)step(40,90,0,4800);
   check(!pacer.busy&&pacer.bandwidth==140*MiB&&pacer.baseline()>0.0004,L"idle and expiring read floor");
   for(int i=0;i<12;++i)step(140,0,0,71000);
   step(140,0,0,200000);
   check(pacer.busy&&pacer.readBudget()<0.020,L"queued SSD reads cannot become the idle baseline");
   step(140,90,0,4800);
   pacer.pending=300*MiB;pacer.memory(512*MiB);
   check(pacer.limit==32*MiB&&!pacer.fits(1),L"live memory contracts window without forgiving debt");
   step(40,0,8,300000);
   check(pacer.busy&&pacer.rate==30*MiB&&pacer.pending==292*MiB,L"slow SSD under sustained queue");
   for(int i=0;i<30;++i)step(40,0,8,300000);
   check(pacer.rate<=30*MiB&&!pacer.fits(1),L"no fixed busy floor");
   pacer.directBytes=8*MiB;U debt=pacer.pending;step(40,0,1,4000);
   check(pacer.pending==debt&&!pacer.busy,L"direct completions do not repay cached output");
   pacer.memory(12ull<<30);step(6000,5,1,4000);
   check(pacer.bandwidth>=6000*MiB&&pacer.limit==768*MiB,L"NVMe headroom, memory bound");
   pacer.fast=false;
   for(int i=0;i<15;++i)step(40,5,1,120000);
   check(!pacer.busy&&pacer.limit<110*MiB,L"HDD seek and small time window");
   step(10,0,3,800000);
   check(pacer.busy&&pacer.rate<10*MiB,L"slow spindle backoff");
   ZipWritePacer adaptive;adaptive.fast=true;adaptive.sector=4096;
   adaptive.feedback(0.2,false,true);
   check(!adaptive.pressure,L"idle drive must not be throttled");
   adaptive.feedback(0.2,true,true);
   for(int i=0;i<10;i++)adaptive.service(adaptive.block,0.010);
   check(adaptive.block==adaptive.chunk/4&&adaptive.block%adaptive.sector==0,L"reduce busy writes and retain alignment");
   adaptive.feedback(0.125,true,false);
   check(adaptive.pressure>0&&adaptive.pressure<1,L"avoid oscillation after a single slow read");
   adaptive.feedback(0.6,true,false);
   for(int i=0;i<10;i++)adaptive.service(adaptive.block,0.0001);
   check(adaptive.block==adaptive.chunk&&!adaptive.pressure,L"recover after congestion");
   adaptive.observeRead(0.1,0.100);adaptive.observeRead(0.1,0.150);
   check(adaptive.stalls>0.9,L"repeated slow reads outweigh idle samples");
   adaptive.feedback(0.2,false,false);
   check(!adaptive.pressure&&adaptive.stalls>0,L"do not forget completed stalls");
   adaptive.observeRead(2.5,0.0004);
   check(!adaptive.stalls,L"release write budget after latency recovers");
   {
    // 单路直写时，刚完成慢读的卷完全可能没有排队请求。
    ZipWritePacer disk;disk.fast=true;disk.memory(8ull<<30);
    DISK_PERFORMANCE counters{};
    auto observe=[&](long long latency,int idle=0){
     counters.QueryTime.QuadPart+=1250000;
     counters.IdleTime.QuadPart+=idle*12500;
     counters.BytesWritten.QuadPart+=8*MiB;
     if(latency){++counters.ReadCount;counters.ReadTime.QuadPart+=latency;}
     disk.adjust(counters);
    };
    observe(4000);observe(4500);
    check(!disk.protectReads()&&disk.rate>disk.bandwidth,L"fast reads leave write rate unrestricted");
    observe(1000000);
    check(!disk.protectReads(),L"no extended backoff on an isolated slow read");
    observe(1100000);observe(0);
    check(disk.protectReads()&&!disk.busy&&disk.rate==48*MiB,L"yield after repeated delays even at zero queue depth");
    check(disk.spacing(disk.chunk,0.003,0)>0,L"reserve time between short writes");
    disk.serviceRate=125*MiB;disk.recovery=disk.period;disk.debt=0;
    check(disk.spacing(disk.chunk,0.0001,0)>0.001,L"short cached writes respect sustained read pressure");
    check(disk.spacing(disk.chunk,0.1,0)<=0,L"no extra wait after long write");
    observe(0,100);
    check(!disk.protectReads()&&disk.rate>disk.bandwidth,L"recover after two quiet periods");
    observe(1200000);observe(1000000);
    disk.fast=false;check(!disk.protectReads(),L"do not apply SSD policy to seek devices");
    disk.fast=true;disk.adjust({});
    check(!disk.protectReads()&&!disk.readHold,L"reset delay history on counter restart");
   }
   {
    ZipDiskModel disk;disk.fast=true;disk.busy=true;disk.last.QueueDepth=2;
    disk.feedback(disk.period,true,true);
    disk.observeRead(0.1,0.1);
    check(!disk.deferWrites(),L"one long read does not trigger background mode");
    disk.observeRead(0.1,0.1);
    check(disk.deferWrites(),L"repeated slow reads on busy SSD");
    disk.last.QueueDepth=0;check(!disk.deferWrites(),L"no background penalty after queue drains");
    disk.last.QueueDepth=2;
    disk.fast=false;check(!disk.deferWrites(),L"preserve spindle scheduling");
    disk.fast=true;disk.feedback(0.2,false,false);
    check(!disk.deferWrites(),L"resume immediately on idle disk");
    auto before=GetThreadPriority(GetCurrentThread());
    try{
     ZipDiskPriority priority;
     priority.update(true);priority.update(true);priority.update(false);
     check(!priority.active,L"background mode is paired");
     priority.update(true);throw S(L"cancel");
    }catch(const S& reason){if(reason!=L"cancel")throw;}
    check(GetThreadPriority(GetCurrentThread())==before,L"restore priority on exception");
   }
   adaptive.busy=true;adaptive.waiter.timer.close();
   bool waited=false;
   adaptive.yieldDisk(adaptive.chunk,0.006,[&](DWORD ms){waited=ms>0;});
   check(waited,L"yield on busy disk");
   adaptive.busy=false;
   adaptive.yieldDisk(adaptive.chunk,0.006,[](DWORD){throw S(L"unexpected wait");});
   check(adaptive.debt==0,L"clear debt after congestion");
   ZipWritePacer paced;
   {
    ZipWritePacer ssd;ssd.fast=true;ssd.sector=4096;
    for(int i=0;i<32;++i)ssd.service(ssd.chunk,0.004);
    check(ssd.serviceRate>0&&ssd.block==ssd.chunk,L"steady sequential writes");
    ssd.service(ssd.chunk,0.1);
    check(ssd.recovery>0&&ssd.block<ssd.chunk&&ssd.block%ssd.sector==0,L"detect stalled write with empty queue");
    auto reduced=ssd.block;
    ssd.service(reduced,0.0005);
    check(ssd.block<=reduced,L"one quick write does not end recovery");
    for(int i=0;i<300;++i)ssd.service(ssd.block,0.0005);
    check(!ssd.recovery&&ssd.block==ssd.chunk,L"restore large writes after stable service");
    ssd.fast=false;ssd.service(ssd.chunk,0.1);
    check(!ssd.recovery&&ssd.block==ssd.chunk,L"preserve sequential writes on hard drives");
    // 同一次长写对不同设备的影响不同，不能把所有 SSD 限制在相同的块长。
    for(unsigned speed:{40u,6000u}){
     ZipWritePacer drive;drive.fast=true;drive.sector=512;
     drive.serviceRate=double(speed)*MiB;
     drive.service(drive.chunk,0.100);
     check(drive.block==(speed==40?drive.chunk/8:drive.chunk),L"scale write size with service rate");
    }
   }
   for(int i=0;i<32;i++)paced.service(paced.chunk,0.004);
   check(abs(paced.serviceRate-125*MiB)<1,L"completed writes measure active throughput");
   paced.busy=true;
   check(paced.spacing(paced.chunk,0.080,0)<=0,L"already stalled write needs no extra wait");
   check(paced.spacing(paced.chunk,0.001,0)>0,L"long stall does not fund another burst");
   check(paced.spacing(paced.chunk,0.001,0.010)<=0,L"account for scheduling and decoder gaps");
   paced.debt=0;
   double delay=paced.spacing(paced.chunk,0.001,0);
   check(abs(delay-0.001/3)<1e-8,L"bound quick write delay by actual service time");
   check(paced.spacing(paced.chunk,0.001,0.016)<-0.010,L"count coarse timer oversleep once");
   paced.debt=0;
   check(abs(paced.spacing(paced.chunk,0.004,0)+0.004-0.004/0.75)<1e-8,L"leave one quarter of service time under pressure");
   paced.busy=false;
   check(!paced.spacing(paced.chunk,0.001,0),L"idle device is unrestricted");
   for(double speed:{40.,6000.}){
    ZipWritePacer device;
    double duration=device.chunk/(speed*MiB);
    for(int i=0;i<2048;++i)device.service(device.chunk,duration);
    device.busy=true;
    check(abs(device.spacing(device.chunk,duration,0)-duration/3)<1e-8,L"scale by device service time");
    check(device.spacing(device.chunk,duration*8,duration/3)<=0,L"no double wait after a slow write");
   }
   adaptive.fast=false;adaptive.service(adaptive.block,0.04);
   check(adaptive.block==adaptive.chunk,L"sequential HDD access");
   bool refused=false;try{pacer.admit(ZipDiskModel::chunk+1,[](DWORD){});}catch(const S&){refused=true;}
   check(refused,L"large write must be split");
   ZipWriteQueue queue;
   check(queue.fits(queue.limit+1),L"oversized entry alone");
   check(queue.limit<=ZipReader::bufferLimit,L"bounded by one maximum decoded entry");
   {
    Entry boundary{};boundary.method=L"Deflate";
    boundary.size=boundary.packed=ZipReader::bufferLimit/2;
    check(!ZipReader::streaming(boundary,true),L"combined buffers fit");
    ++boundary.packed;
    check(ZipReader::streaming(boundary,true)&&!ZipReader::streaming(boundary),L"stream combined buffers only in bulk");
    boundary.method=L"Store";boundary.size=boundary.packed;
    check(!ZipReader::streaming(boundary,true),L"stored entry shares one buffer");
   }
   {
    ZipWriteQueue accounting;accounting.limit=16*MiB;accounting.direct=true;
    Entry deflated{},stored{};
    deflated.size=9*MiB;deflated.packed=6*MiB;deflated.method=L"Deflate";
    stored.size=stored.packed=4*MiB;stored.method=L"Store";
    vector<const Entry*> batch{&deflated,&stored};
    auto first=accounting.claim(batch);
    check(first.entry==&deflated&&!first.compact&&!accounting.fits(accounting.cost(stored)),L"charge both decode buffers");
    accounting.submit(std::move(first));
    check(accounting.fits(accounting.cost(stored)),L"reclaim released input before writing");
    auto second=accounting.claim(batch);
    check(second.entry==&stored&&!second.compact,L"store never needs compact input");
    accounting.submit(std::move(second));
    for(auto entry:batch){
     check(accounting.take().entry==entry,L"queued item order");accounting.release(*entry);
    }
    check(!accounting.reserved&&!accounting.active,L"return each reservation exactly once");
    // 交换两个条目的顺序，让第二项只能靠分块输入与第一项重叠。
    reverse(batch.begin(),batch.end());accounting.next=0;
    accounting.submit(accounting.claim(batch));
    auto compact=accounting.claim(batch);
    auto both=accounting.cost(stored)+accounting.cost(deflated)-deflated.packed;
    check(compact.entry==&deflated&&compact.compact&&accounting.reserved==both+accounting.scratch&&
          accounting.reserved<=accounting.limit,L"bounded input overlaps previous output");
    accounting.submit(std::move(compact));
    check(accounting.reserved==both,L"release compact workspace on submit");
    for(auto entry:batch){
     check(accounting.take().entry==entry,L"compact job order");accounting.release(*entry);
    }
    check(!accounting.reserved&&!accounting.active&&!accounting.claim(batch).entry,L"all compact reservations released");
   }
   {
    ZipWritePacer disk;disk.sector=512;
    STORAGE_ACCESS_ALIGNMENT_DESCRIPTOR device{};
    device.BytesPerLogicalSector=512;device.BytesPerPhysicalSector=4096;
    device.BytesOffsetForSectorAlignment=512;disk.alignSector(device);
    check(disk.sector==512,L"skip shifted volume");
    device.BytesOffsetForSectorAlignment=0;
    for(DWORD n:{0u,256u,1536u,8192u}){
     device.BytesPerPhysicalSector=n;disk.alignSector(device);
     check(disk.sector==512,L"skip unsupported physical sector");
    }
    device.BytesPerPhysicalSector=4096;disk.alignSector(device);
    check(disk.sector==4096,L"align SSD tail with native sector");
   }
   queue.active=1;queue.reserved=queue.limit;
   check(!queue.fits(1),L"bounded queue");
   cancelTask=true;bool stopped=false;
   try{pacer.admit(1,[&](DWORD ms){queue.checkRun(ms);});}catch(const S&){stopped=true;}
   cancelTask=false;check(stopped,L"cancel while waiting");
   cout<<"ZIP latency, throughput, direct accounting, memory limit, queue and cancellation PASS"<<endl;
   // 在同一文件系统上强制走缓存和直写两条路径，比较边界长度与内容。
   for(bool buffered:{true,false}){
    ZipWritePacer disk;disk.start(dir);if(buffered)disk.page.reset();
    ZipWriteQueue writes;
    disk.fast=false;
    check(!disk.direct(4096)&&disk.direct(256u<<10)==bool(disk.page),L"retain buffered small writes on HDD");
    disk.fast=true;
    check(!disk.direct(4095)&&disk.direct(4096)==bool(disk.page),L"one page SSD threshold and cached fallback");
    for(DWORD n:{0u,1u,4095u,4096u,4097u,(256u<<10)-1,256u<<10,(256u<<10)+1,512u<<10,(512u<<10)+17}){
     Entry e{};e.size=n;
     string data(n,'x');if(n)data.back()='y';
     auto block=make_unique<unsigned char[]>(n+1);memcpy(block.get(),data.data(),n);
     auto target=dir/L"boundary.bin";
     writeBulkZip(writes,disk,target,{&e,std::move(block)});
     check(fs::file_size(target)==n&&read(target)==data,L"bulk file length and tail");
     fs::remove(target);
    }
    check(disk.direct(512u<<10)==bool(disk.page),L"direct path eligibility");
    Entry aligned{};aligned.size=disk.chunk;aligned.method=L"Store";
    writes.direct=true;
    size_t capacity=0;unique_ptr<unsigned char[]> owned;
    auto data=ZipReader::buffer(owned,capacity,aligned.size,writes.alignment(aligned));
    check(data&&uintptr_t(data)%disk.pageAlignment==0&&writes.cost(aligned)==capacity-1,L"queue accounts for alignment");
    memset(data,'q',aligned.size);
    size_t shift=data-owned.get();
    if(disk.page)memset(disk.page.get(),0x5a,disk.chunk);
    auto target=dir/L"aligned.bin";
    writeBulkZip(writes,disk,target,{&aligned,std::move(owned),shift});
    check(read(target)==string(aligned.size,'q'),L"aligned output or cached fallback");
    if(disk.page)check(disk.page.get()[0]==0x5a&&disk.page.get()[disk.chunk-1]==0x5a,L"full block bypasses scratch page");
    fs::remove(target);
    disk.pending=disk.limit;
    check(!disk.fits(1)&&disk.direct(1)==bool(disk.page),L"use direct when cache full");
   }
   Entry stored{};stored.size=bytes.size();
   check(file.h!=INVALID_HANDLE_VALUE&&mappedZipWrite(file,data,stored,nullptr),L"map ZIP output");
   file.close();check(read(path)==bytes,L"mapped bytes");
   Handle writeOnly(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
   check(writeOnly.h!=INVALID_HANDLE_VALUE&&!mappedZipWrite(writeOnly,data,stored,nullptr),L"require map fallback");
   writeOnly.close();check(fs::remove(path),L"mapped file released");
   auto original=dir/L"large.dat";write(original,bytes);
   auto archive=inspect(pack({original},dir/L"deflate.zip"));auto e=archive.files.at(0);
   check(e.method==L"Deflate",L"deflate fixture");ZipReader reader(archive.file);
   {
    auto invalid=e;invalid.method=L"Store";invalid.packed=ZipReader::bufferLimit;invalid.size=1;
    bool refused=false;
    try{reader.read(invalid);}catch(const S& why){refused=why==L"ZIP 数据长度不符";}
    check(refused&&!reader.in,L"reject inconsistent Store lengths before input allocation");
   }
   {
    string streamed;
    reader.stream(e,[&](const unsigned char* p,DWORD n){streamed.append(reinterpret_cast<const char*>(p),n);});
    check(streamed==bytes,L"streaming output differs");
    for(int k=0;k<4;++k){
     auto broken=e;
     if(k==0)broken.packed--;else if(k==1)broken.packed++;else if(k==2)broken.size--;else broken.crc^=1;
     bool failed=false;try{reader.stream(broken,[](const unsigned char*,DWORD){});}catch(const S&){failed=true;}
     check(failed,L"invalid streaming input");
    }
   }
   {
    ZipReader compact(archive.file);
    compact.read(e);
    ZipWriteQueue overlap;overlap.direct=true;
    check(e.packed>overlap.scratch,L"multi-block input fixture");
    overlap.limit=overlap.cost(stored)+overlap.cost(e)-e.packed+overlap.scratch;
    vector<const Entry*> pair{&stored,&e};
    overlap.submit(overlap.claim(pair));
    auto job=overlap.claim(pair);
    check(job.entry==&e&&job.compact&&overlap.reserved==overlap.limit,L"actual Deflate fits only with compact input");
    auto result=compact.readCompact(e,overlap.alignment(e),[&]{overlap.checkRun();});
    check(!compact.in&&!compact.ic&&uintptr_t(result)%4096==0,L"compact aligned decode");
    job.shift=result-compact.out.get();job.bytes=std::move(compact.out);compact.oc=0;
    overlap.submit(std::move(job));
    overlap.release(*overlap.take().entry);
    auto ready=overlap.take();
    check(ready.entry==&e&&!memcmp(ready.data(),bytes.data(),bytes.size()),L"compact output contents");
    ready.bytes.reset();overlap.release(e);
    check(!overlap.reserved&&!overlap.active,L"compact decode returns budget");
    bool cancelled=false;int polls=0;
    try{
     compact.readCompact(e,1,[&]{if(++polls==3)cancelTask=true;overlap.checkRun();});
    }catch(const S& msg){cancelled=msg==L"操作已取消";}
    cancelTask=false;check(cancelled,L"cancel before publishing compact job");
    for(int i=0;i<4;++i){
     auto bad=e;
     if(!i)bad.crc^=1;else if(i==1)bad.packed--;else if(i==2)bad.packed++;else bad.size--;
     bool rejected=false;
     try{compact.readCompact(bad,1,checkpoint);}catch(const S&){rejected=true;}
     check(rejected,L"compact CRC and length checks");
    }
    ZipWriteQueue failedQueue;bool interrupted=false;
    failedQueue.fail(make_exception_ptr(S(L"write error")));pausedTask=true;
    try{compact.readCompact(e,1,[&]{failedQueue.checkRun();});}catch(const S& err){interrupted=err==L"write error";}
    pausedTask=false;
    check(interrupted,L"writer failure breaks paused compact decoder");
   }
   {
    ZipReader shared(archive.file);
    auto raw=shared.read(e,nullptr,true);
    check(!shared.in&&raw==shared.out.get()&&!memcmp(raw,bytes.data(),bytes.size()),L"shared input without private copy");
    raw=shared.read(e,nullptr,true,ZipWritePacer::pageAlignment);
    check(!shared.in&&uintptr_t(raw)%ZipWritePacer::pageAlignment==0&&!memcmp(raw,bytes.data(),bytes.size()),L"aligned shared input decode");
    for(int n:{0,1,2}){
     auto bad=e;
     if(!n)bad.crc^=1;else if(n==1)bad.packed--;else bad.packed++;
     bool error=false;
     try{shared.read(bad,nullptr,true);}catch(const S& msg){error=msg.starts_with(n?L"解码失败":L"CRC");}
     check(error,L"shared input integrity");
    }
   }
   auto output=[&](DWORD access){return CreateFileW(path.c_str(),access,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);};
   file.h=output(GENERIC_READ|GENERIC_WRITE);
   check(!reader.read(e,file)&&!reader.out,L"inflate directly without output buffer");
   file.close();check(read(path)==bytes,L"direct mapped output");
   for(int i=0;i<3;i++){
    auto bad=e;if(!i)bad.crc^=1;else if(i==1)bad.packed--;else bad.packed++;
    file.h=output(GENERIC_READ|GENERIC_WRITE);bool rejected=false;
    try{reader.read(bad,file);}catch(const S& err){rejected=err.starts_with(i?L"解码失败":L"CRC");}
    file.close();check(rejected,L"mapped input accepted: "+to_wstring(i));
    check(fs::file_size(path)==0,L"bad mapped data not reusable");
   }
   // 复用小样本走大包路径，避免测试时写入数 GiB 数据。
   archive.diskSize=2ull<<30;auto damaged=e;damaged.crc^=1;
   int before=GetThreadPriority(GetCurrentThread());
   {
    ZipBackground priority(true);
    check(priority.active,L"background mode");
   }
   vector<Entry> copies(6,e);vector<const Entry*> entries;
   for(size_t i=0;i<copies.size();i++){copies[i].name=to_wstring(i);entries.push_back(&copies[i]);}
   auto batch=dir/L"paced";
   fastExtract(archive,entries,batch,false);
   check(workers==int(min(4u,max(1u,thread::hardware_concurrency())))&&GetThreadPriority(GetCurrentThread())==before,L"bulk worker limit and priority");
   for(auto& item:copies)check(read(batch/item.name)==bytes,L"paced output");
   // 强制写线程失败时，等待队列空间的解码线程也必须能退出。
   vector<const Entry*> blocked(512,&copies.front());
   bool conflict=false;
   try{fastExtract(archive,blocked,batch,false);}catch(const S&){conflict=true;}
   check(conflict&&read(batch/copies[0].name)==bytes,L"writer failure wakes producers, preserves destination");
   requestedThreads=3;fastExtract(archive,entries,dir/L"manual",false);requestedThreads=0;
   check(workers==3,L"explicit worker count");
   {
    auto large=dir/L"split.bin";string payload((17u<<20)+131,'z');payload.back()='b';write(large,payload);
    for(auto level:{0u,3u}){
     auto sample=inspect(pack({large},dir/L"write.zip",false,{},PackOptions{level,0}));
     ZipReader alignedReader(sample.file);
     auto decoded=alignedReader.read(sample.files.front(),nullptr,false,ZipWritePacer::pageAlignment);
     check(uintptr_t(decoded)%ZipWritePacer::pageAlignment==0&&!memcmp(decoded,payload.data(),payload.size()),L"aligned store and deflate");
     auto out=dir/to_wstring(level);
     sample.diskSize=bulkZipBytes;doneBytes=0;
     fastExtract(sample,{&sample.files.front()},out,false);
     check(doneBytes==payload.size()&&read(out/large.filename())==payload,L"split write with tail");
    }
   }
   auto scratch=dir/L"bad-entry";bool failed=false;
   try{fastExtract(archive,{&damaged},scratch,false);}catch(const S& err){failed=err.starts_with(L"CRC");}
   check(failed&&fs::is_empty(scratch)&&GetThreadPriority(GetCurrentThread())==before,L"no corrupt output in repair directory");
   writeOnly.h=output(GENERIC_WRITE);
   auto fallback=reader.read(e,writeOnly);
   check(fallback&&!memcmp(fallback,data,bytes.size()),L"buffer fallback");
   writeOnly.close();check(fs::remove(path),L"release mapped output");
   cout<<"Bulk ZIP priority, auto/manual workers, mapped store/deflate, exact length, CRC, truncated/trailing input, write-only fallback PASS"<<endl;
  }
  {
   // 单个输入或输出都不超过 64 MiB，但合计超限。模拟大包里的一个待续解文件。
   auto src=dir/L"combined.bin";
   string bytes(ZipReader::bufferLimit-123,'X');bytes.back()='Y';write(src,bytes);
   auto a=inspect(pack({src},dir/L"combined.zip"));
   auto& e=a.files.front();a.diskSize=bulkZipBytes;
   check(!ZipReader::streaming(e)&&ZipReader::streaming(e,true),L"combined input and output exceed budget");
   auto dest=dir/L"combined";fs::create_directory(dest);
   write(dest/e.name,bytes.substr(0,2*deflateStream::block));
   ZipPartial partial;atomic<U> reused=0;partial.reused=&reused;
   partial.sizes[&e]=2*deflateStream::block;doneBytes=0;
   fastExtract(a,{&e},dest,false,&partial);
   check(doneBytes==e.size&&reused==2*deflateStream::block&&read(dest/e.name)==bytes,L"pipelined bulk prefix and exact tail");
   auto bad=e;bad.crc^=1;
   auto invalid=dir/L"combined-bad";bool rejected=false;
   try{fastExtract(a,{&bad},invalid,false);}catch(const S& reason){rejected=reason.starts_with(L"CRC");}
   check(rejected&&fs::is_empty(invalid),L"pipelined CRC rejected, output removed");
   cout<<"Bulk ZIP streaming threshold, aligned prefix reuse, exact tail and CRC cleanup PASS"<<endl;
  }
  write(source/L"说明.txt","original\n");write(source/L"auxiliary.bin","123");write(dir/L"added.txt","new");
  testEnginePipes(dir);
  testSearch(dir,source);
  testIndex(dir);
  testSevenLevels(dir);
  testSevenGroups(dir);
  auto key=make_shared<Secret>();key->value=L"TestOnly-中文-AES-42";
  for(S ext:{L".zip",L".7z"}){
   key->value=ext==L".zip"?L"TestOnly-AES-42":L"TestOnly-中文-AES-42";
   auto out=pack({source},dir/(L"encrypted"+ext),false,key);
   auto locked=inspect(out);check(locked.locked||locked.files.back().enc,L"missing encryption");
   auto a=inspect(out,0,key);check(!a.locked,L"locked");
   unpack(a,{},true,{},false,false);
   auto folder=unpack(a,dir/L"decrypt",false,{},false,false);
   check(read(folder/L"说明.txt")=="original\n",L"encrypted output");
   auto it=find_if(a.files.begin(),a.files.end(),[](auto& e){return e.name.ends_with(L".txt");});
   check(it!=a.files.end(),L"target missing");Preview p;preview(a,*it,p);check(p.text==L"original\r\n",L"encrypted preview");
   auto wrong=make_shared<Secret>();wrong->value=L"other-TEST";bool rejected=false;
   try{unpack(inspect(out,0,wrong),{},true,{},false,false);}catch(const S&){rejected=true;}check(rejected,L"mismatched key accepted");
   auto retry=unpack(inspect(out,0,key),dir/L"retry",false,{},false,false);
   check(read(retry/L"说明.txt")=="original\n",L"retry with correct password");
   cout<<"AES encrypted create/test/extract/preview + wrong key rejected and retry "<<utf8(ext)<<endl;
  }
  for(S ext:{L".zip",L".7z",L".zipx"}){
   auto path=pack({source},dir/(L"edit"+ext));auto before=read(path);auto a=inspect(path);
   auto backup=modify(a,Edit::Add,{L"added.txt"},dir);check(read(backup)==before,L"backup");
   bool stopped=false;try{modify(a,Edit::Delete,{L"added.txt"});}catch(const S&){stopped=true;}check(stopped,L"stale file");
   a=inspect(path);before=read(path);stopped=false;try{modify(a,Edit::Add,{L"added.txt"},dir);}catch(const S&){stopped=true;}check(stopped&&read(path)==before,L"duplicate");
   modify(a,Edit::Rename,{L"added.txt",L"ADDED.TXT"});
   a=inspect(path);
   check(any_of(a.files.begin(),a.files.end(),[](auto& e){return e.name==L"ADDED.TXT";}),L"case-only rename");
   modify(a,Edit::Rename,{L"ADDED.TXT",L"改名.txt"});
   replaceText(inspect(path),L"素材\\说明.txt","replaced\n");
   auto b=inspect(path);auto it=find_if(b.files.begin(),b.files.end(),[](auto& e){return e.name.ends_with(L"说明.txt");});
   check(it!=b.files.end(),L"nested file");Preview p;preview(b,*it,p);check(p.text==L"replaced\r\n",L"updated text");
   modify(b,Edit::Delete,{L"改名.txt"});
   auto folder=unpack(inspect(path),dir/L"final",false,{},false,false);
   check(read(folder/L"说明.txt")=="replaced\n"&&read(folder/L"auxiliary.bin")=="123",L"updated contents");
   cout<<"editing, backup, conflict and roundtrip "<<utf8(ext)<<endl;
  }
  bool stoppedWriter=false;
  try{
   streamPipeline<256u<<10>([](const auto& send){
    vector<unsigned char> data(1u<<20);
    for(int i=0;i<8;i++)send(data.data(),data.size());
   },[](const auto*,size_t){throw S(L"write failure");},true);
  }catch(const S& msg){stoppedWriter=msg==L"write failure";}
  check(stoppedWriter,L"writer error propagation");
  cout<<"7z pipeline stops on writer failure PASS"<<endl;
  auto solid=inspect(pack({source},dir/L"solid.7z"));
  check(bool(solid.seven),L"7z native route");
  auto found=find_if(solid.files.begin(),solid.files.end(),[](auto& e){return e.name.ends_with(L"说明.txt");});
  check(found!=solid.files.end(),L"7z native entry");
  auto prevEngine=engineDir;engineDir=dir/L"unavailable";
  Preview nativeText;preview(solid,*found,nativeText);
  check(nativeText.text==L"original\r\n",L"7z native preview");
  auto picked=unpack(solid,dir/L"only",false,{int(found-solid.files.begin())});
  check(read(picked/L"说明.txt")=="original\n"&&!fs::exists(picked/L"auxiliary.bin"),L"7z native selection");
  cancelTask=true;bool cancelled=false;
  try{unpack(solid,dir/L"cancelled");}catch(const S& msg){cancelled=msg==L"操作已取消";}
  cancelTask=false;check(cancelled&&fs::is_empty(dir/L"cancelled"),L"7z cancel");
  testRarGroups();
  testStreamDisk(dir);
  testRarLimits();
  if(auto app=_wgetenv(L"FENGZIP_TEST_BIN")){
   executable=fs::absolute(home/app);decodeJob::enabled=true;
  }
  testRarPassword(dir);
  decodeJob::enabled=false;
  auto early=inspect(home/L"build/v11/rar14-solid.rar");
  check(early.files.size()==3&&!early.files.back().hasCrc,L"RAR 1.4 checksum metadata");
  auto tail=unpack(early,dir/L"rar14-tail",false,{2});
  check(fs::file_size(tail)==12&&!fs::exists(tail.parent_path()/early.files[0].name),L"RAR 1.4 solid selection");
  auto rar=inspect(home/L"build/v11/test_read_format_rar5_stored.rar");
  check(rar.rar&&rar.files.size()==1,L"native RAR directory");
  auto rarCoded=inspect(rar.file,936);
  check(rarCoded.rar&&rarCoded.files.front().name==rar.files.front().name,L"RAR encoding override");
  unpack(rarCoded,{},true,{},true);
  Preview rarText;preview(rar,rar.files.front(),rarText);
  check(rarText.text==L"hello libarchive test suite!\r\n",L"native RAR preview");
  archiveSearch::Stats stats;
  check(archiveSearch::matching(rar,L"libarchive",stats).at(0),L"native RAR search");
  auto group=inspect(home/L"build/v11/test_read_format_rar5_multiple_files_solid.rar");
  check(group.rar&&group.files.size()==4&&group.rar->files.back().solid,L"RAR solid group");
  auto last=unpack(group,dir/L"rar-only",false,{3});
  check(last.filename()==group.files.back().name&&fs::file_size(last)==4096&&
        !fs::exists(last.parent_path()/group.files.front().name),L"RAR solid selection");
  cancelTask=true;cancelled=false;
  try{unpack(group,dir/L"rar-cancel");}catch(const S& msg){cancelled=msg==L"操作已取消";}
  cancelTask=false;check(cancelled&&fs::is_empty(dir/L"rar-cancel"),L"rar cancel");
  cout<<"native RAR preview, search, solid selection and cancellation PASS"<<endl;
  engineDir=prevEngine;
  cout<<"native 7z preview, selection and cancellation PASS"<<endl;
  auto uu=dir/L"sample.uu";write(uu,"begin 644 a.txt\n#86)C\nend\nbegin 644 b.txt\n#9&5F\nend\n");
  auto coded=inspect(uu);Preview txt;preview(coded,coded.files.at(1),txt);
  check(txt.text==L"def"&&archiveComment(coded).empty(),L"native preview");
  auto selected=unpack(coded,dir/L"selected",false,{1});
  check(selected.filename()==L"b.txt"&&read(selected)=="def",L"native selection");
  cout<<"native preview and selected extraction PASS"<<endl;
  auto comment=archiveComment(inspect(home/L"build/v11/c.zip"));check(comment==L"first line\nsecond line",L"archive comment "+comment);
  auto notes=zipDirectory::read(home/L"build/v11/comments.zip");
  check(notes&&notes->files.size()==2&&archiveComment(*notes)==L"整包注释\n第二行 🌱"&&
        notes->files[0].comment==L"第一行\r\n第二行"&&notes->files[1].comment==L"last note"&&
        notes->files[0].stamp==L"2026-12-29 10:11:12"&&notes->files[0].stamp==notes->files[1].stamp,L"UTF-8 notes and time");
  S lines;appendPreviewLines(lines,archiveComment(*notes));appendPreviewLines(lines,L"\r\n");
  appendPreviewLines(lines,notes->files[0].comment);
  check(lines==L"整包注释\r\n第二行 🌱\r\n第一行\r\n第二行",L"preview preserves line breaks");
  auto longNote=zipDirectory::read(home/L"build/v11/long-comment.zip");
  check(longNote&&archiveComment(*longNote).size()==65535&&longNote->files.size()==1&&
        longNote->files[0].name==L"kept.txt",L"end marker inside ZIP comment");
  check(zipDirectory::dosStamp(33,0)==L"1980-01-01 00:00:00"&&
        zipDirectory::dosStamp((127<<9)|(12<<5)|31,(23<<11)|(59<<5)|29)==L"2107-12-31 23:59:58",L"DOS time range");
  cout<<"multiline ZIP comment PASS"<<endl;
  auto image=dir/L"tiny.bmp";
  unsigned char bmp[58]={'B','M',58,0,0,0,0,0,0,0,54,0,0,0,40,0,0,0,1,0,0,0,1,0,0,0,1,0,24,0};
  write(image,string((char*)bmp,58));auto pic=inspect(pack({image},dir/L"tiny.zip"));Preview p;preview(pic,pic.files.at(0),p);
  check(p.image&&p.image->GetWidth()==1,L"image preview");cout<<"image preview PASS"<<endl;
  auto staged=dir/L"scan";bool blocked=false;
  try{unpack(pic,staged,false,{},false,false,[](P){throw S(L"blocked");});}catch(const S& s){blocked=s==L"blocked";}
  check(blocked&&fs::is_empty(staged),L"staged failure");cout<<"scan failure stopped publishing PASS"<<endl;
  auto cut=repairZip(home/L"build/v11/cut.zip",dir);check(cut.good==2,L"missing directory");
  cout<<"damaged ZIP directory recovered PASS"<<endl;
  try{scan(pic.file);cout<<"Defender on benign ZIP completed"<<endl;}catch(const S& e){cout<<"Defender unavailable: "<<utf8(e)<<endl;}
 }catch(const S& e){cerr<<utf8(e)<<endl;return 2;}catch(const exception& e){cerr<<e.what()<<endl;return 3;}
 OleUninitialize();return 0;
}
