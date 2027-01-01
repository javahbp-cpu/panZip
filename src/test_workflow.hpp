#pragma once
void testChecksums(const P& root){
 using namespace checksums;
 Stage temp(root);
 auto path=temp.path/L"核对.txt";
 ofstream(path,ios::binary)<<"123456789";
 auto info=calculate(path);
 check(info.length==9&&info.crc==L"CBF43926"&&info.sha==L"15E2B0D3C33891EBB0F1EF609EC419420C20E320CE94C65FBC8C3312448EB225",L"SHA-256 + CRC32");
 check(comparison(info,L"\tcbf43926 ").ends_with(L" 一致")&&comparison(info,L"CBF43927").find(L"不一致")!=S::npos&&
       comparison(info,L"xZ").starts_with(L"请输入"),L"checksum comparison");
 auto w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(114),nullptr,dialog,(LPARAM)&info);
 check(w&&field(GetDlgItem(w,Sha))==info.sha&&field(GetDlgItem(w,Crc))==info.crc,L"checksum controls");
 SetDlgItemTextW(w,Compare,lower(info.sha).c_str());
 check(field(GetDlgItem(w,Status))==L"SHA-256 一致",L"checksum result");
 DestroyWindow(w);
 ofstream(path,ios::binary).close();
 check(calculate(path).crc==L"00000000"&&calculate(path).sha==updates::hex(updates::digest("")),L"empty file CRC");
 string data(1200000,'0');data.back()='X';ofstream(path,ios::binary)<<data;
 check(calculate(path).sha==updates::hex(updates::digest(data)),L"large streamed digest");
 cancelTask=true;bool stopped=false;
 try{calculate(path);}catch(const S&){stopped=true;}
 cancelTask=false;check(stopped,L"cancel hash");
 workers=0;doneBytes=totalBytes=0;
 cout<<"Local files: SHA-256, CRC32, compare, empty, multi-chunk, cancel PASS"<<endl;
}
void testCompletion(const P& root){
 namespace post=afterExtract;
 Stage stage(root);auto src=stage.path/L"item.txt";ofstream(src)<<"same";
 auto source=pack({src},stage.path/L"archive.zip");auto archive=inspect(source);
 IFileOpenDialog* dialog=nullptr;IFileDialogCustomize* ui=nullptr;
 check(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))&&
       SUCCEEDED(dialog->QueryInterface(IID_PPV_ARGS(&ui))),L"extract picker");
 post::Options options;options.canRecycle=true;options.setup(ui);options.read(ui);
 check(options.choice==post::Stay,L"default stays");
 check(post::shouldExit(post::Exit,false)&&post::shouldExit(post::RecycleExit,true)&&
       !post::shouldExit(post::RecycleExit,false)&&!post::shouldExit(post::Recycle,true),L"cancel recycling keeps window open");
 for(auto id:{post::Open,post::Exit,post::Recycle,post::RecycleExit}){
  check(SUCCEEDED(ui->SetSelectedControlItem(1702,id)),L"picker choice");options.read(ui);
  check(options.choice==id,L"read completion action");
  check(!post::apply(nullptr,id,archive,{}),L"skip after incomplete");
 }
 ui->Release();dialog->Release();
 if(IsWindows8OrGreater()&&GetDriveTypeW(source.root_path().c_str())==DRIVE_FIXED){
  check(post::unchanged(archive),L"local normal ZIP eligible");
  auto part=archive;part.file=source.native()+L".001";
  check(!post::allowed(part),L"split archive excluded");
  part=archive;part.fromEngine=true;
  check(!post::allowed(part),L"compatibility excluded");
  part=archive;part.locked=true;
  check(!post::allowed(part),L"locked excluded");
  ofstream(source,ios::binary|ios::app)<<"modified";
  check(!post::unchanged(archive),L"modified archive retained");
 }
 check(fs::exists(source),L"completion never removed test source");
 cout<<"Picker completion choices, safe default, skipped, changed and split archives PASS"<<endl;
}
void testDropIn(HWND w,const P& root){
 Stage stage(root);auto dir=stage.path;
 auto from=dir/L"原件.txt",add=dir/L"新文件.txt",docs=dir/L"docs";
 ofstream(from)<<"A";ofstream(add)<<"new";fs::create_directories(docs/L"sub");ofstream(docs/L"sub/B.txt")<<"B";
 auto photos=dir/L"新照片";fs::create_directories(photos/L"空目录");ofstream(photos/L"C.txt")<<"C";
 for(S ext:{L".zip",L".7z",L".zipx"}){
  auto file=pack({from},dir/(L"追加"+ext));auto a=inspect(file);
  check(acceptsAddition(a),L"can add "+ext);
  auto before=a;before.locked=true;
  check(!acceptsAddition(before),L"no overlay for locked archive");
  auto backup=modify(a,Edit::Add,{add.filename().native(),docs.filename().native()},dir);
  check(inspect(backup).bytes==1,L"backup of original "+ext);
  auto revised=inspect(file);check(revised.bytes==5,L"folder added "+ext);unpack(revised,{},true);
  for(auto name:{add.filename(),file.filename()}){
   bool refused=false;try{modify(revised,Edit::Add,{name.native()},dir);}catch(const S&){refused=true;}
   check(refused&&inspect(file).bytes==5,L"name clash or self");
  }
  S folder=L"docs\\sub\\",name=folder+add.filename().native();
  auto old=modify(revised,Edit::Add,{add.filename().native(),photos.filename().native()},dir,folder);
  auto nested=make_shared<Archive>(inspect(file));
  check(inspect(old).bytes==5&&nested->bytes==9,L"nested add backup "+ext);
  auto output=unpack(*nested,dir/L"out",false,{},false,false,{},menu::Folder);
  check(fs::is_regular_file(output/name)&&fs::is_regular_file(output/add.filename())&&
        fs::is_directory(output/folder/L"新照片/空目录")&&fs::file_size(output/folder/L"新照片/C.txt")==1,L"nested files "+ext);
  for(S target:{folder,S(L"missing\\"),S(L"..\\")}){
   bool refused=false;try{modify(*nested,Edit::Add,{add.filename().native()},dir,target);}catch(const S&){refused=true;}
   check(refused&&inspect(file).bytes==9,L"invalid nested addition "+ext);
  }
  if(ext!=L".zip")continue;
  auto saved=current;current=make_shared<Archive>(revised);
  auto target=new dropIn::Target(w);
  auto data=new dragOut::Source;
  POINT top{20,20};RECT rect{};GetClientRect(w,&rect);POINT bottom{20,rect.bottom-20};
  ClientToScreen(w,&top);ClientToScreen(w,&bottom);DWORD effect=DROPEFFECT_COPY;
  check(target->DragEnter(data,0,{top.x,top.y},&effect)==S_OK&&target->overlay&&effect==DROPEFFECT_COPY&&
        GetWindowLongPtrW(target->overlay,GWLP_USERDATA)==0,L"drop overlay add");
  target->DragOver(0,{bottom.x,bottom.y},&effect);
  check(GetWindowLongPtrW(target->overlay,GWLP_USERDATA)==1,L"drop overlay open");
  target->DragLeave();check(!target->overlay,L"drop overlay cleanup");
  target->Release();data->Release();current=saved;
  displayArchive(make_shared<Archive>(revised));navigation::enter(folder,-1);
  begin(L"添加并校验",[&](Result& r){r.opened=nested;r.added=name;});
  auto end=GetTickCount64()+10000;
  while(busy){
   MSG msg;
   if(PeekMessageW(&msg,w,FINISHED,FINISHED,PM_REMOVE))DispatchMessageW(&msg);
   else Sleep(1);
   check(GetTickCount64()<end,L"refresh timeout");
  }
  auto ids=selection();
  check(ids.size()==1&&nested->files[ids.front()].name==name&&folderPrefix==folder,L"focus new item in current folder");
  navigation::go(navigation::Up);check(folderPrefix==L"docs\\",L"parent after add");
  command(CLEAR);
 }
 cout<<"Drop zones, nested addition, focus, parent, backup, self and collision guard PASS"<<endl;
}
void testEncryptedConflicts(const P& root){
 Stage stage(root);auto dir=stage.path;auto source=dir/L"report.txt";
 ofstream(source)<<"new";
 auto key=make_shared<Secret>();key->value=L"demo-only";
 auto file=pack({source},dir/L"sealed.7z",false,key);
 ofstream(P(file.native()+L":Zone.Identifier"),ios::binary)<<"[ZoneTransfer]\r\nZoneId=3\r\n";
 auto a=inspect(file,0,key);
 bool asked=false;
 auto read=[](P path){ifstream in(path,ios::binary);return string(istreambuf_iterator<char>(in),{});};
 auto output=dir/L"out",dest=output/source.filename();fs::create_directory(output);
 ofstream(dest)<<"old";
 auto extract=[&](outputFiles::Decision decision){
  asked=false;
  return unpack(a,output,false,{},false,false,{},menu::Smart,[&](auto& conflict){
   check(conflict.path==dest&&conflict.canReplace&&!asked,L"single conflict prompt");asked=true;return decision;
  });
 };
 check(extract(outputFiles::Skip).empty()&&asked&&read(dest)=="old",L"encrypted skip");
 bool cancelled=false;try{extract(outputFiles::Cancel);}catch(const S&){cancelled=cancelTask.load();}
 cancelTask=false;check(cancelled&&asked&&read(dest)=="old",L"encrypted cancel");
 auto kept=extract(outputFiles::Keep);check(asked&&kept!=dest&&read(dest)=="old"&&read(kept)=="new",L"encrypted keep both");
 {
  undo::Session history(file.filename().native(),true);
  check(extract(outputFiles::Replace)==dest&&asked&&read(dest)=="new"&&read(P(dest.native()+L".panZip.bak"))=="old",L"encrypted replace backup");
 }
 check(read(P(dest.native()+L":Zone.Identifier")).find("ZoneId=3")!=string::npos,L"encrypted origin");
 cout<<"Encrypted 7Z conflict: skip, cancel, keep both, replace with backup and origin PASS"<<endl;
}
