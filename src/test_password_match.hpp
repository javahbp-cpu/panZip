#pragma once
// 仅用内存中的模拟名称和凭据，不访问当前用户的 Windows 凭据管理器。
void testPasswordMatch(){
 auto match=[](const P& file,initializer_list<const wchar_t*> names){
  savedPassword::Match candidate(file);int index=0;
  for(auto name:names)candidate.consider(name,index++);
  return candidate.index;
 };
 check(match(L"D:/资料/报表.2025.zip",{L"报表.2025",L"报表.2025.zip"})==1&&
       match(L"报表.2025.zip",{L"报表.2025.zip",L"报表.2025"})==0,L"prefer exact archive name");
 check(match(L"报表.2025.zip",{L"报表",L"报表.2025"})==1&&
       match(L"备份.tar.gz",{L"备份.tar",L"备份"})==1,L"match whole archive stem");
 check(match(L"D:/docs/Report.zip",{L"docs",L"report",L"Report ",L"Report.ZIP",L"Rep",L"D:/docs/Report.zip"})<0&&
       match({},{L"",L"sample"})<0,L"no partial, case-folded, folder or empty password match");
 check(match(L"工作.7z.001",{L"工作.7z",L"工作"})==1&&
       match(L"工作.part01.rar",{L"工作",L"工作.part01.rar"})==1&&
       match(L"工作.part02.rar",{L"工作.part01.rar",L"工作"})==1,L"match split archive names");
 savedPassword::Match unavailable(L"demo.zip");unavailable.consider(L"demo.zip",CB_ERR);
 check(unavailable.index<0,L"ignore failed combo insertion");
 wchar_t sample[]=L"示例🔒";
 CREDENTIALW record{};record.Type=CRED_TYPE_GENERIC;
 record.CredentialBlob=reinterpret_cast<LPBYTE>(sample);
 record.CredentialBlobSize=sizeof(sample)-sizeof(wchar_t);
 Secret decoded;
 check(savedPassword::decode(record,decoded)&&decoded.value==sample,L"mock credential UTF-16");
 auto invalid=[&](DWORD bytes){
  record.CredentialBlobSize=bytes;Secret unused;
  check(!savedPassword::decode(record,unused),L"reject invalid mock credential");
 };
 invalid(0);invalid(1);invalid(sizeof(sample));invalid(513*sizeof(wchar_t));
 record.Type=CRED_TYPE_DOMAIN_PASSWORD;invalid(sizeof(sample)-sizeof(wchar_t));
 savedPassword::wipe(&record);
 check(all_of(begin(sample),end(sample),[](wchar_t c){return !c;}),L"clear credential data");
 cout<<"Exact password suggestions, split names and mock credential cleanup PASS"<<endl;
}

void testPasswordTools(const P& root){
 Stage stage(root);
 {
  TestRegistry isolated;
  DWORD enabled=1;
  check(!RegSetKeyValueW(HKEY_CURRENT_USER,menu::settings,vaultConsent::setting,REG_DWORD,&enabled,sizeof(enabled))
        &&vaultConsent::enabled(),L"isolated vault lock");
  for(int kind:{0,1,2}){
   BatchPasswords batch;PasswordPrompt ctx{kind==2,{},L"sample.zip",kind==1?&batch:nullptr};
   HWND dialog=CreateDialogParamW(appInst,MAKEINTRESOURCEW(103),nullptr,passwordDlg,(LPARAM)&ctx);
   check(dialog&&SendDlgItemMessageW(dialog,1100,CB_GETCOUNT,0,0)==1&&
         SendDlgItemMessageW(dialog,1100,CB_GETITEMDATA,0,0)==unlockItem&&field(GetDlgItem(dialog,1101)).empty(),
         L"locked vault never fills password");
   check(bool(GetWindowLongPtrW(GetDlgItem(dialog,1106),GWL_STYLE)&WS_VISIBLE)==(kind==1)&&
         !IsDlgButtonChecked(dialog,1106),L"batch sharing is opt-in and extraction only");
   DestroyWindow(dialog);
  }
 }

 auto file=stage.path/L"original.txt";ofstream(file)<<"sample";
 auto tag=passwordTools::fingerprint(file);
 auto moved=stage.path/L"copy.txt";fs::copy_file(file,moved);
 check(!tag.empty()&&tag==passwordTools::fingerprint(moved),L"rename and move");
 ofstream(moved)<<"Sample";
 check(tag!=passwordTools::fingerprint(moved)&&passwordTools::fingerprint({}).empty(),L"changed content");
 savedPassword::Match m(file);m.consider(L"original",0);m.linked(tag,tag,1);
 check(m.result()==1,L"explicit binding wins");m.linked(tag,tag,2);
 check(m.result()<0,L"ambiguous binding");
 passwordTools::Clipboard clip;clip.sequence=42;auto w=(HWND)1;
 check(clip.owns(42,w,w)&&!clip.owns(43,w,w)&&!clip.owns(42,nullptr,w),L"clipboard ownership and replacement");
 for(int result=0;result<=6;result++){
  auto finish=[&](INT32* out){*out=result;return S_OK;};
  check(vaultConsent::outcome(S_OK,Completed,finish)==(result?IDCANCEL:IDOK)&&
        vaultConsent::outcome(E_FAIL,Completed,finish)==IDCANCEL&&vaultConsent::outcome(S_OK,Canceled,finish)==IDCANCEL&&
        !vaultConsent::outcome(S_OK,Started,finish),L"only verified consent");
 }
 check(vaultConsent::outcome(S_OK,Completed,[](INT32*){return E_FAIL;})==IDCANCEL,L"failed Hello result");
 struct Reset{decltype(requestArchiveKey) old=requestArchiveKey;~Reset(){requestArchiveKey=std::move(old);cancelTask=false;}} reset;
 auto first=make_shared<Secret>(),second=make_shared<Secret>();first->value=L"Example-a";second->value=L"Example-b";
 auto a=pack({file},stage.path/L"a.zip",false,first);
 auto b=pack({file},stage.path/L"b.zip",false,second);
 auto c=pack({file},stage.path/L"c.7z",false,first);
 int prompts=0;
 {
  BatchPasswords batch;BatchPasswords::Scope scope(&batch);
  requestArchiveKey=[&](const P& p){++prompts;batch.share=true;return p==b?second:first;};
  auto extract=[&](const P& path){check(fs::file_size(unpack(inspect(path),stage.path/path.stem()))==6,L"encrypted output");};
  extract(a);check(prompts==1&&batch.verified==first,L"remember after success");
  auto copy=stage.path/L"copy.zip";fs::copy_file(a,copy);extract(copy);
  check(prompts==1,L"reuse only verified key");
  extract(b);check(prompts==2&&batch.verified==second,L"ask again for changed ZIP password");
  extract(c);check(prompts==3&&batch.verified==first,L"ask again for changed 7Z password");
  int calls=0;
  try{BatchPasswords::use(a,[&](Key)->P{++calls;throw S(L"disk error");});}catch(const S&){}
  check(calls==1&&prompts==3,L"never retry I/O");
  batch.verified.reset();
  requestArchiveKey=[](const P&){return Key{};};
  try{extract(b);}catch(const S&){}
  check(cancelTask&&!batch.verified,L"cancel clears batch");cancelTask=false;
 }
 check(!BatchPasswords::active,L"password batch ended");
 cout<<"Password batch ZIP and 7Z, binding, consent and clipboard guards PASS"<<endl;
}
