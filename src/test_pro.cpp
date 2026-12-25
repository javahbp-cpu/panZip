#include "core.hpp"
#include "archive_search.hpp"
#include "archive_ops.hpp"
#include "extras.hpp"
#include <iostream>
void write(P p,string data){ofstream o(p,ios::binary);o.write(data.data(),data.size());o.close();check(o.good(),L"write");}
string read(P p){ifstream f(p,ios::binary);return {istreambuf_iterator<char>(f),istreambuf_iterator<char>()};}
string_view resource(int){throw S(L"unexpected resource");}
#include "test_shell.hpp"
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
 write(zip,"replaced");
 bool rejected=false;try{search::reopen(stale);}catch(const S&){rejected=true;}
 check(rejected,L"stale search hit");
 cout<<"archive search: ZIP/7Z/RAR, preview, extraction, collisions, recursion, locked, corrupt, cancel, stale PASS"<<endl;
}
int wmain(int argc,wchar_t** argv){
 if(argc==4&&S(argv[1])==L"/zip"&&P(argv[2]).filename()==L"A & B.txt"&&P(argv[3]).filename()==L"说明.txt"){
  auto work=P(argv[2]).parent_path();
  write(work/L"child.pid",to_string(GetCurrentProcessId()));
  write(work/L"args.tmp",utf8(S(argv[2])+L"\n"+argv[3]));fs::rename(work/L"args.tmp",work/L"received");return 0;
 }
 if(argc!=2)return 1;home=fs::absolute(argv[1]);engineDir=home/L"build/7zip-26.06";OleInitialize(nullptr);

 try{
  Stage scratch(home/L"build");auto dir=scratch.path;auto source=dir/L"素材";fs::create_directory(source);
  testShell(dir);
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
   string bytes((1u<<20)+97,'a');bytes.front()='b';bytes.back()='c';
   auto data=reinterpret_cast<const unsigned char*>(bytes.data());
   Handle file(CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
   ZipWritePacer idle;
   check(!idle.mayFlush(1000),L"no backlog");
   idle.pending=600ll<<20;idle.nextFlush=1000;
   check(!idle.mayFlush(999)&&idle.mayFlush(1000),L"writeback cooldown");
   idle.pressure=1;check(!idle.mayFlush(1000),L"defer on read pressure");
   idle.pressure=0;idle.last.QueueDepth=2;check(!idle.mayFlush(1000),L"defer on busy queue");
   ZipWritePacer pacing;DISK_PERFORMANCE stats{};
   pacing.pending=900ll<<20;stats.BytesWritten.QuadPart=48ll<<20;
   pacing.adjust(stats,250);check(pacing.rate==256&&pacing.pending==852ll<<20,L"disk backlog");
   stats.ReadCount=1;stats.ReadTime.QuadPart=180000;
   pacing.adjust(stats,250);check(pacing.rate==192,L"slow read");
   stats.QueueDepth=9;
   for(int i=0;i<10;++i)pacing.adjust(stats,250);
   check(pacing.rate==96,L"pressure lower bound");
   stats.QueueDepth=0;
   for(int i=0;i<12;++i)pacing.adjust(stats,250);
   check(pacing.rate==192&&pacing.pending>768ll<<20,L"deferred writes do not stall extraction");
   ++stats.ReadCount;stats.ReadTime.QuadPart+=10000;
   pacing.adjust(stats,250);check(pacing.rate==224,L"responsive idle disk permits recovery");
   stats.BytesWritten.QuadPart=2ll<<30;
   for(int i=0;i<40;++i)pacing.adjust(stats,250);
   check(pacing.rate==1024&&pacing.pending==0,L"recovery and upper bound");
   bool oversized=false;try{pacing.admit(ZipWritePacer::chunk+1);}catch(const S&){oversized=true;}
   check(oversized,L"one large entry cannot bypass pacing");
   pacing.creditTime=GetTickCount64();pacing.admit(ZipWritePacer::chunk);
   pacing.admit(ZipWritePacer::chunk);pacing.admit(4096);
   check(pacing.credit>=0&&pacing.pending==(16ll<<20)+4096,L"charge each block once");
   pacing.credit=0;pacing.rate=0;cancelTask=true;
   bool stopped=false;try{pacing.admit(1);}catch(const S&){stopped=true;}
   cancelTask=false;check(stopped,L"cancel while waiting for disk");
   Entry stored{};stored.size=bytes.size();
   check(file.h!=INVALID_HANDLE_VALUE&&mappedZipWrite(file,data,stored,nullptr),L"map ZIP output");
   file.close();check(read(path)==bytes,L"mapped bytes");
   Handle writeOnly(CreateFileW(path.c_str(),GENERIC_WRITE,0,nullptr,TRUNCATE_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr));
   check(writeOnly.h!=INVALID_HANDLE_VALUE&&!mappedZipWrite(writeOnly,data,stored,nullptr),L"require map fallback");
   writeOnly.close();check(fs::remove(path),L"mapped file released");
   auto original=dir/L"large.dat";write(original,bytes);
   auto archive=inspect(pack({original},dir/L"deflate.zip"));auto e=archive.files.at(0);
   check(e.method==L"Deflate",L"deflate fixture");ZipReader reader(archive.file);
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
   requestedThreads=3;fastExtract(archive,entries,dir/L"manual",false);requestedThreads=0;
   check(workers==3,L"explicit worker count");
   auto scratch=dir/L"bad-entry";bool failed=false;
   try{fastExtract(archive,{&damaged},scratch,false);}catch(const S& err){failed=err.starts_with(L"CRC");}
   check(failed&&fs::is_empty(scratch)&&GetThreadPriority(GetCurrentThread())==before,L"no corrupt output in repair directory");
   writeOnly.h=output(GENERIC_WRITE);
   auto fallback=reader.read(e,writeOnly);
   check(fallback&&!memcmp(fallback,data,bytes.size()),L"buffer fallback");
   writeOnly.close();check(fs::remove(path),L"release mapped output");
   // 用伪造的归档总大小走大包路径，同时覆盖整块、非整块尾部和 CRC 错误。
   auto even=dir/L"even.dat",odd=dir/L"odd.dat";
   string payload(2*ZipWritePacer::chunk,'a');payload[ZipWritePacer::chunk]='b';
   write(even,payload);payload+="tail";write(odd,payload);
   auto large=inspect(pack({even,odd},dir/L"chunked.zip"));large.diskSize=2ull<<30;
   auto chunks=dir/L"chunks";
   fastExtract(large,{&large.files.at(0),&large.files.at(1)},chunks,false);
   check(read(chunks/L"even.dat")==payload.substr(0,payload.size()-4)&&read(chunks/L"odd.dat")==payload,L"exact and partial chunk lengths");
   writeOnly.h=output(GENERIC_WRITE);
   atomic_bool writeFailed=false;ZipWritePacer sequential;
   sequential.writeChunks(writeOnly,reinterpret_cast<const unsigned char*>(payload.data()),DWORD(payload.size()),writeFailed,false);
   writeOnly.close();check(read(path)==payload&&fs::remove(path),L"chunked write-only fallback");
   auto corrupt=large.files.front();corrupt.crc^=1;failed=false;
   try{fastExtract(large,{&corrupt},scratch,false);}catch(const S& err){failed=err.starts_with(L"CRC");}
   check(failed&&fs::is_empty(scratch),L"bad CRC must not publish chunks");
   cout<<"ZIP 8 MiB chunks, exact and partial tails, CRC before write PASS"<<endl;
   cout<<"Bulk ZIP priority, auto/manual workers, mapped store/deflate, exact length, CRC, truncated/trailing input, write-only fallback PASS"<<endl;
  }
  write(source/L"说明.txt","original\n");write(source/L"auxiliary.bin","123");write(dir/L"added.txt","new");
  testSearch(dir,source);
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
   cout<<"AES encrypted create/test/extract/preview + wrong key rejected "<<utf8(ext)<<endl;
  }
  for(S ext:{L".zip",L".7z",L".zipx"}){
   auto path=pack({source},dir/(L"edit"+ext));auto before=read(path);auto a=inspect(path);
   auto backup=modify(a,Edit::Add,{L"added.txt"},dir);check(read(backup)==before,L"backup");
   bool stopped=false;try{modify(a,Edit::Delete,{L"added.txt"});}catch(const S&){stopped=true;}check(stopped,L"stale file");
   a=inspect(path);before=read(path);stopped=false;try{modify(a,Edit::Add,{L"added.txt"},dir);}catch(const S&){stopped=true;}check(stopped&&read(path)==before,L"duplicate");
   modify(a,Edit::Rename,{L"added.txt",L"改名.txt"});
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
   sevenWin::pipeline([](const auto& send){
    vector<unsigned char> data(1u<<20);
    for(int i=0;i<8;i++)send(data.data(),data.size());
   },[](const auto*,size_t){throw S(L"write failure");});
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
  engineDir=prevEngine;
  cout<<"native 7z preview, selection and cancellation PASS"<<endl;
  auto uu=dir/L"sample.uu";write(uu,"begin 644 a.txt\n#86)C\nend\nbegin 644 b.txt\n#9&5F\nend\n");
  auto coded=inspect(uu);Preview txt;preview(coded,coded.files.at(1),txt);
  check(txt.text==L"def"&&archiveComment(coded).empty(),L"native preview");
  auto selected=unpack(coded,dir/L"selected",false,{1});
  check(selected.filename()==L"b.txt"&&read(selected)=="def",L"native selection");
  cout<<"native preview and selected extraction PASS"<<endl;
  auto comment=archiveComment(inspect(home/L"build/v11/c.zip"));check(comment==L"first line\nsecond line",L"archive comment "+comment);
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
