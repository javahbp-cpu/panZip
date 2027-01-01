#pragma once
void testPackOptions(const P& root){
 namespace p=packing;
 using Note=p::CommentDialog;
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
 check(w&&!IsWindowVisible(w)&&d.comment.value.empty()&&d.plan.stamp.empty(),L"never apply saved note silently");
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
 click(w,p::Encrypt);SetDlgItemTextW(w,p::Volume,L"10");
 check(!IsWindowEnabled(d.control(IDOK)),L"split ZIP comment conflict");
 SetDlgItemTextW(w,p::Volume,L"");click(w,p::Separate);click(w,p::DateTime);
 auto stamp=d.plan.stamp;
 check(stamp.size()==16&&stamp[0]==L'_'&&stamp[9]==L'_'&&stamp.find_first_not_of(L"0123456789_")==S::npos&&
       field(d.control(p::Preview)).find(stamp+L".zip")!=S::npos,L"dated preview");
 d.accept();DestroyWindow(w);
 check(d.plan.options.comment==text&&d.plan.separate&&d.plan.stamp==stamp,L"dated pack plan");
 d.plan.options.verify=true;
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
 cout<<"Dated filenames, ZIP/ZIPX comments, private settings and verification PASS"<<endl;
}
