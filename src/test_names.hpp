#pragma once
inline void testNames(const P& parent){
 using namespace nameSafety;
 for(auto name:{L"报告.pdf",L"项目.tar.gz",L"app.1.2.exe",L"工具.exe",L"demo.min.js",L"目录\\手册.pdf.bak"})
  check(!suspicious(name)&&label(name,false,true)==name,L"ordinary file label");
 check(!suspicious(L"相册.jpg.exe",true),L"folder extension");
 check(label(L"资料\\合同.PDF.EXE")==L"注意 [.EXE]  合同.PDF.EXE",L"actual extension");
 check(suspicious(L"文件.txt  .lnk")&&suspicious(L"照片.png.js"),L"misleading extension");
 auto hidden=L"资料\\报\u202e告.txt";
 check(suspicious(hidden)&&label(hidden)==L"注意 [.txt]  报◇告.txt"&&suspicious(L"图\u2067片\\封面.jpg"),L"direction mark");
 S secret=L"临时内容";wipePreview(secret);
 check(secret==S(4,0),L"preview cleanup");
 P temporary;
 {
  Stage stage(parent,0,true);temporary=stage.path;
  auto copy=stage.path/L"副本.txt";ofstream(copy)<<"test";
  for(const auto& path:{stage.path,copy}){
   DWORD n=0;GetFileSecurityW(path.c_str(),DACL_SECURITY_INFORMATION,nullptr,0,&n);
   vector<BYTE> data(n);
   check(n&&GetFileSecurityW(path.c_str(),DACL_SECURITY_INFORMATION,data.data(),n,&n),L"private ACL");
   BOOL present=FALSE,defaults=FALSE;PACL acl=nullptr;
   check(GetSecurityDescriptorDacl(data.data(),&present,&acl,&defaults)&&present&&acl&&acl->AceCount==2,L"private ACL inheritance");
  }
 }
 check(!fs::exists(temporary),L"private workspace cleanup");
 {
  Stage stage(parent,255);
  auto file=stage.path/(S(246,L'a')+L"\U0001F331abc.txt");
  ofstream(file)<<"first";
  auto next=uniqueName(file,false);
  check(next==stage.path/(S(246,L'a')+L" (2).txt"),L"UTF-16 boundary on keep both");
  ofstream(next)<<"second";
  check(uniqueName(file,false)==stage.path/(S(246,L'a')+L" (3).txt"),L"keep previous copies");
  auto tar=stage.path/(S(248,L'b')+L".tar.gz");ofstream(tar)<<"tar";
  check(uniqueName(tar,false)==stage.path/(S(244,L'b')+L" (2).tar.gz"),L"keep compound extension");
  auto folder=stage.path/S(255,L'c');
  check(fs::create_directory(folder)&&uniqueName(folder,true)==stage.path/(S(251,L'c')+L" (2)"),L"long folder");
 }
 cout<<"Long file and folder numbering, UTF-16 and compound extensions PASS"<<endl;
 cout<<"Filename warnings, private temp ACL, preview and cleanup PASS"<<endl;
}
