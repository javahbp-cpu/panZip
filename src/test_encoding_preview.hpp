#pragma once
void writeTestEntries(const P& path,const vector<pair<string,string>>& entries);
inline void testEncodingPreview(const P& parent){
 namespace ep=encodingPreview;
 using zipDirectory::fileName;
 string rare="\x95\x32\x82\x36.txt",gbk="\xd6\xd0\xce\xc4.txt",jp="\x93\xfa\x96\x7b.txt";
 S chinese=L"\U00020000.txt",known=L"说明.txt";
 check(fileName(rare,false,{})==chinese&&fileName(gbk,false,{})==L"中文.txt",L"GB18030 and GBK auto");
 check(gb18030::decode("\xd6\xd0\xa2\xe3\x81\x30\x81\x30")==L"中€\u0080",L"GB18030 two and four byte tables");
 check(gb18030::four(39419)==65535&&!gb18030::four(39420)&&!gb18030::four(188999)&&
       gb18030::four(189000)==65536&&gb18030::four(1237575)==0x10ffff&&!gb18030::four(1237576),L"GB18030 range boundaries");
 check(fileName(rare,true,{}).empty()&&fileName(rare.substr(0,3),false,{}).empty(),L"strict UTF-8 and incomplete GB18030");
 check(fileName(gbk,false,utf8(known),932)==known&&fileName(utf8(known),true,{},932)==known,L"Unicode names win");
 check(!zipDirectory::fourByteName("\x81\x81\x30\x81\x30"),L"trail byte is not a GB18030 lead");
 Stage stage(parent);
 auto sample=[&](P path,const string& raw){
  auto other=utf8(known);
  writeTestEntries(path,{{raw,"a"},{other,"b"}});
  // 只去掉首项的 UTF-8 标记，第二项仍为声明过编码的中文。
  fstream zip(path,ios::binary|ios::in|ios::out);
  auto directory=2*(30+1)+raw.size()+other.size();
  zip.seekp(7).put(0);zip.seekp(directory+9).put(0);
  check(bool(zip),L"make legacy ZIP");return path;
 };
 auto file=sample(stage.path/L"rare.zip",rare);
 auto automatic=inspect(file);
 check(automatic.fast&&!automatic.fromEngine&&automatic.files.at(0).name==chinese,L"direct GB18030 ZIP");
 auto manual=ep::reopen(automatic,54936);
 check(manual->cp==54936&&manual->files.at(1).name==known,L"explicit GB18030 mixed UTF-8");
 // 系统 54936 转换在 AppContainer 中可能不可用，必须测到真正的解码进程。
 auto savedApp=executable;bool enabled=decodeJob::enabled;
 wchar_t app[32768]{};check(GetModuleFileNameW(nullptr,app,32768)>0,L"encoding test executable");
 executable=app;decodeJob::enabled=true;
 unpack(automatic,{},true);
 auto out=unpack(*manual,stage.path/L"out",false,{},false,false);
 check(ifstream(out/chinese).get()=='a'&&ifstream(out/known).get()=='b',L"GB18030 extraction");
 ep::Dialog d;d.source=make_shared<Archive>(inspect(sample(stage.path/L"legacy.zip",jp)));
 auto w=CreateDialogParamW(appInst,MAKEINTRESOURCEW(158),nullptr,ep::dialogProc,(LPARAM)&d);
 check(w&&!IsWindowVisible(w)&&ListView_GetItemCount(d.list)==2,L"hidden name comparison");
 auto select=[&](int index){
  SendDlgItemMessageW(w,ep::Choice,CB_SETCURSEL,index,0);
  SendMessageW(w,WM_COMMAND,MAKEWPARAM(ep::Choice,CBN_SELCHANGE),(LPARAM)GetDlgItem(w,ep::Choice));
 };
 auto wait=[&]{
  auto end=GetTickCount64()+10000;
  while(d.worker.joinable()){
   MSG msg{};
   if(PeekMessageW(&msg,w,ep::Finished,ep::Finished,PM_REMOVE))DispatchMessageW(&msg);
   else Sleep(1);
   check(GetTickCount64()<end,L"encoding preview timed out");
  }
 };
 select(CPUTF-CPAUTO);wait();
 check(!d.preview&&!d.error.empty()&&!IsWindowEnabled(GetDlgItem(w,IDOK)),L"reject invalid preview");
 select(CP18030-CPAUTO);select(CPJP-CPAUTO);wait();
 check(d.preview&&d.preview->cp==932&&d.changes==vector<int>{0}&&IsWindowEnabled(GetDlgItem(w,IDOK)),L"latest choice wins");
 wchar_t text[100]{};
 ListView_GetItemText(d.list,0,1,text,100);
 check(S(text)==L"日本.txt"&&d.source->files[0].name!=text,L"show changed names without applying");
 auto saved=unpack(*d.preview,stage.path/L"jp",false,{},false,false);
 check(ifstream(saved/text).get()=='a'&&ifstream(saved/known).get()=='b',L"preview and extraction agree");
 select(0);wait();
 check(d.source==d.preview&&ListView_GetItemCount(d.list)==2&&!cancelTask,L"return to automatic");
 ofstream(d.source->file,ios::binary|ios::app).put('x');
 select(CPJP-CPAUTO);wait();
 check(!d.preview&&!IsWindowEnabled(GetDlgItem(w,IDOK)),L"do not compare a replaced archive");
 DestroyWindow(w);
 decodeJob::enabled=enabled;executable=savedApp;
 cout<<"GB18030, mixed Unicode ZIP, encoding comparison and extracted names PASS"<<endl;
}
