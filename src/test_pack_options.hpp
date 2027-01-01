#pragma once
void testTarSizeHeaders(){
 namespace tar=tarStream;
 constexpr U edge=1ull<<33;
 for(U bytes:{edge-1,edge,edge+1}){
  // 直接截取真实写入器产生的头，遇到普通文件头立即停止，不读写 8 GiB 文件。
  tar::File file;file.name="large.dat";file.size=bytes;
  struct HeaderComplete{};
  string header;
  try{
   tar::writeTar({file},[&](const tar::Byte* data,DWORD n){
    header.append(reinterpret_cast<const char*>(data),n);
    if(n==512&&data[156]=='0')throw HeaderComplete{};
   });
  }catch(const HeaderComplete&){}
  if(bytes<edge)check(header.size()==512&&header.substr(124,11)=="77777777777",L"TAR maximum octal size");
  else check(header.size()==1536&&header[156]=='x'&&header.substr(512,19)=="19 size="+to_string(bytes)+"\n"&&
             header.substr(1024+124,11)=="00000000000",L"TAR PAX 8 GiB size");
  U decoded=0;
  tar::Parser parser(0,[&](Entry entry,U){decoded=entry.size;},{});
  parser.feed(reinterpret_cast<const tar::Byte*>(header.data()),DWORD(header.size()));
  check(decoded==bytes,L"TAR large header readback");
  bool refused=false;try{parser.finish();}catch(const S&){refused=true;}
  check(refused,L"reject missing large TAR payload");
 }
 cout<<"TAR headers around 8 GiB, PAX fallback and truncated data PASS"<<endl;
}
void testPackOptions(const P& root){
 namespace p=packing;
 using Note=p::CommentDialog;
 testTarSizeHeaders();
 TestRegistry registry;
 auto dir=root/L"压缩选项";fs::create_directory(dir);
 vector<P> files={dir/L"报告.txt",dir/L"清单.txt"};
 ofstream(files[0])<<"abc";ofstream(files[1])<<"xyz";
 S text=L"交付清单\r\n第二行 🌱";
 auto reject=[](auto fn){
  try{fn();}catch(const S&){return;}
  throw S(L"未拒绝无效的注释或格式。");
 };
 auto edit=[&](Note& note){
  auto child=CreateDialogParamW(appInst,MAKEINTRESOURCEW(138),nullptr,Note::proc,(LPARAM)&note);
  check(child&&!IsWindowVisible(child),L"hidden ZIP comment dialog");
  return child;
 };
 auto click=[](HWND dialog,int id){SendDlgItemMessageW(dialog,id,BM_CLICK,0,0);};
 Note note;
 auto child=edit(note);
 check(IsDlgButtonChecked(child,Note::Remember)==BST_UNCHECKED&&Note::load().empty(),L"ZIP comment opt-in");
 SetDlgItemTextW(child,Note::Text,text.c_str());click(child,Note::Remember);click(child,IDOK);DestroyWindow(child);
 check(note.value==text&&Note::load()==text,L"remember ZIP comment");
 DWORD bytes=0;
 check(RegGetValueW(HKEY_CURRENT_USER,menu::settings,Note::name,RRF_RT_REG_BINARY,nullptr,nullptr,&bytes)==ERROR_SUCCESS&&
       bytes>utf8(text).size(),L"protected ZIP comment");
 child=edit(note);click(child,Note::Skip);DestroyWindow(child);
 check(note.value.empty()&&Note::load()==text,L"skip this comment without clearing the saved note");
 p::Dialog d{files};
 auto w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(107),nullptr,p::dialogProc,(LPARAM)&d);
 check(w&&!IsWindowVisible(w)&&d.comment.value.empty()&&d.plan.stamp.empty()&&!d.checked(p::Verify),L"never apply saved note or checks silently");
 auto volume=[&](const wchar_t* text){
  COMBOBOXINFO combo{sizeof(combo)};
  check(SendDlgItemMessageW(w,p::Volume,CB_GETCOMBOBOXINFO,0,(LPARAM)&combo)&&combo.hwndItem,L"editable volume");
  SendMessageW(combo.hwndItem,EM_SETSEL,0,-1);
  SendMessageW(combo.hwndItem,EM_REPLACESEL,FALSE,(LPARAM)text);
 };
 child=edit(d.comment);
 check(field(GetDlgItem(child,Note::Text))==text,L"ZIP note restored on request");
 click(child,Note::Remember);click(child,IDOK);DestroyWindow(child);
 check(Note::load().empty()&&d.comment.value==text,L"forget comment without dropping draft");
 Note::save(text);child=edit(d.comment);click(child,Note::Clear);click(child,IDCANCEL);DestroyWindow(child);
 check(Note::load().empty(),L"clear saved ZIP note");
 d.chooseFormat({L".7z",3});check(!IsWindowEnabled(d.control(IDOK)),L"no silent loss of ZIP note");
 reject([&]{d.accept();});
 d.chooseFormat({L".zip",3});click(w,p::More);click(w,p::Encrypt);
 check(!IsWindowEnabled(d.control(IDOK)),L"avoid disclosing a note in encrypted ZIP");
 click(w,p::Encrypt);volume(L"10");
 check(!IsWindowEnabled(d.control(IDOK)),L"split ZIP comment conflict");
 volume(L"");click(w,p::Separate);click(w,p::DateTime);click(w,p::Verify);
 auto stamp=d.plan.stamp;
 check(stamp.size()==16&&stamp[0]==L'_'&&stamp[9]==L'_'&&stamp.find_first_not_of(L"0123456789_")==S::npos&&
       field(d.control(p::Preview)).find(stamp+L".zip")!=S::npos,L"dated preview");
 d.accept();DestroyWindow(w);
 check(d.plan.options.comment==text&&d.plan.separate&&d.plan.stamp==stamp&&d.plan.options.verify,L"dated pack plan");
 Result result;
 packPlan(files,d.plan,result,false);packPlan(files,d.plan,result,false);
 check(result.error.empty(),L"dated separate packing");
 for(auto& file:files){
  auto base=file.stem().wstring()+stamp;
  for(S tail:{L".zip",L" (2).zip"})
   check(archiveComment(inspect(dir/(base+tail)))==text,L"same timestamp, unique names and ZIP comment");
 }
 d.plan.separate=false;d.plan.dest=dir/L"报告.zipx";
 packPlan(files,d.plan,result);
 check(result.path.filename()==L"报告"+stamp+L".zipx"&&archiveComment(*result.opened)==text,L"UTF-8 ZIPX note");
 success(engine({L"t",L"--",result.path.wstring()}));
 check(p::datedName(dir/L"资料.tar.gz",stamp)==dir/(L"资料"+stamp+L".tar.gz"),L"dated compound extension");
 auto longName=p::datedName(dir/(S(250,L'中')+L".zip"),stamp).filename().native();
 check(longName.size()==255&&longName.ends_with(stamp+L".zip"),L"long dated name");
 check(p::datedName(dir/longName,stamp,true).filename().native().size()<=251,L"long split name");
 check(zipWriter::commentBytes(S(21845,L'好')).size()==UINT16_MAX,L"UTF-8 byte limit");
 reject([&]{pack(files,dir/L"bad.7z",false,{},d.plan.options);});
 reject([&]{pack(files,dir/L"bad.zip",false,{},PackOptions{3,1,text});});
 reject([&]{pack(files,dir/L"bad.zip",false,{},PackOptions{3,0,S(21846,L'好')});});
 check(!fs::exists(dir/L"bad.zip")&&!fs::exists(dir/L"bad.7z"),L"rejected ZIP note not published");
 auto split=pack(files,dir/L"checked.zip",false,{},PackOptions{3,1,{},true});
 check(fs::exists(split)&&!outputFiles::phase.load(),L"verify staged split archive");
 for(auto invalid:{L"0",L"1.5 GB",L"-2",L"1 2 MB",L"1GBB",L"1000000",L"1000 GB",L"977 GiB"})
  check(p::parseVolume(invalid)==MAXDWORD,L"reject invalid volume");
 for(auto input:{L"不分卷",L"",L"1",L" 500 mb ",L"1GB",L"3 GiB",L"999999 MiB"}){
  auto size=p::parseVolume(input);
  check(size!=MAXDWORD&&p::parseVolume(p::volumeLabel(size))==size,L"roundtrip volume units");
 }
 PackOptions limits;
 limits.setVolume(p::parseVolume(L"999999 MB"));
 check(limits.volumeBytes()==999999000000ull,L"largest decimal volume");
 limits.setVolume(p::parseVolume(L"999999 MiB"));
 check(limits.volumeBytes()==(999999ull<<20),L"largest binary volume");
 limits.setVolume(p::parseVolume(L"4 GiB"));
 p::VolumeEstimate boundary;
 boundary.total=(1ull<<32);
 check(limits.volumeBytes()==boundary.total&&boundary.count(limits.volumeBytes(),false)==1,L"4 GiB volume");
 ++boundary.total;check(boundary.count(limits.volumeBytes(),false)==2,L"4 GiB plus one byte");
 boundary.total=UINT64_MAX;
 check(boundary.count(limits.volumeBytes(),false)==(1ull<<32),L"large volume count without rounding overflow");
 check(menu::part(L"big.zip.1000").name(1)==L"big.zip.001"&&
       menu::part(L"big.7z.9999999").number==9999999&&!menu::part(L"big.7z.10000000").number,L"part number width");
 auto folder=dir/L"素材";fs::create_directory(folder);
 ofstream(folder/L"视频.bin",ios::binary)<<string(2200000,'a');
 vector<P> samples={folder,files.front()};
 p::VolumeEstimate estimate;
 check(estimate.measure(samples,{})&&estimate.total==2200003&&estimate.count(1000000,false)==3&&
       estimate.count(1000000,true)==4,L"estimate volumes by folder and separate files");
 stop_source stop;stop.request_stop();
 check(!p::VolumeEstimate{}.measure(samples,stop.get_token())&&!p::VolumeEstimate{}.measure({dir/L"missing"},{}),L"cancel or unavailable estimate");
 p::Dialog v{samples};
 w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(107),nullptr,p::dialogProc,(LPARAM)&v);
 check(w&&!v.estimate,L"defer scan until volume selected");
 v.chooseFormat({L".zip",0});click(w,p::More);click(w,p::Verify);
 v.select(p::Volume,1);v.command(p::Volume,CBN_SELCHANGE);
 check(v.estimate&&field(v.control(p::Summary)).find(L"25 MB")!=S::npos,L"volume suggestion");
 v.scan.join();
 v.select(p::Volume,0);v.command(p::Volume,CBN_SELCHANGE);
 check(!p::parseVolume(field(v.control(p::Volume)))&&IsWindowEnabled(v.control(p::Comment)),L"clear split preset");
 SetDlgItemTextW(w,p::Volume,L"1 MB");v.command(p::Volume,CBN_EDITCHANGE);
 check(field(v.control(p::VolumeHint)).find(L"3 卷")!=S::npos,L"decimal estimate");
 v.accept();DestroyWindow(w);
 check(v.plan.options.volumeBytes()==1000000&&v.plan.options.verify,L"split pack plan");
 for(S ext:{L".zip",L".7z"}){
  auto first=pack(samples,dir/(L"send"+ext),false,{},v.plan.options);
  check(fs::file_size(first)==1000000&&inspect(first).bytes==2200003,L"verified 1 MB split");
 }
 cout<<"Dated filenames, ZIP/ZIPX comments, private settings and verification PASS"<<endl;
}
