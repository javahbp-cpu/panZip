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
