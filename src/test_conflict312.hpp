#pragma once
inline void testConflict312(const P& parent){
 using namespace extractionUI;
 Stage stage(parent,0,true);
 auto out=stage.path/L"out";
 fs::create_directory(out);
 Archive a;a.file=stage.path/L"sample.zip";ofstream(a.file)<<"source";
 vector<int> selection;
 for(auto name:{L"a.txt",L"b.txt",L"docs\\notes.txt"})a.files.emplace_back().name=name;
 ofstream(out/L"a.txt")<<"original";ofstream(out/L"b.txt")<<"before";
 Plan plan;summary(a,selection,nullptr,&plan);
 Review view{a,selection,plan,out/plan.top,false};
 check(!view.prepare(),L"skip previews on unverified paths");
 view.local=true;
 HWND dialog=CreateDialogParamW(appInst,MAKEINTRESOURCEW(160),nullptr,reviewProc,(LPARAM)&view);
 check(dialog&&view.targets==3&&view.replaceable&&view.batch.conflicts.size()==2&&!view.direct,L"smart wrapper stays default");
 SendDlgItemMessageW(dialog,2114,BM_CLICK,0,0);
 check(view.direct&&view.batch.output==menu::Here&&view.batch.choice==Keep&&
       TreeView_GetCount(GetDlgItem(dialog,2111))==4&&SendDlgItemMessageW(dialog,2116,CB_GETCOUNT,0,0)==3,
       L"direct mode shows actual top-level conflicts");
 auto choose=[&](int n){
  SendDlgItemMessageW(dialog,2116,CB_SETCURSEL,n,0);
  SendMessageW(dialog,WM_COMMAND,MAKEWPARAM(2116,CBN_SELCHANGE),0);
 };
 choose(1);check(view.batch.choice==Skip,L"batch skip");
 choose(2);check(view.batch.choice==Replace,L"batch replace");
 DestroyWindow(dialog);
 auto policy=view.batch;
 undo::Session session(L"sample.zip");session.disable();
 bool prompted=false;
 auto decide=[&](const Conflict& c){
  return policy.resolve(c,[&](const Conflict&){prompted=true;return Skip;});
 };
 check(decide({out/L"a.txt",false,true})==Replace&&!prompted,L"unchanged target can be replaced");
 ofstream(out/L"b.txt")<<"changed after preview";
 check(decide({out/L"b.txt",false,true})==Skip&&prompted,L"changed target needs confirmation");
 prompted=false;
 check(decide({out/L"new.txt",false,true})==Skip&&prompted,L"unseen target needs confirmation");
 auto run=[&]{
  Stage input(stage.path,0,true);
  ofstream(input.path/L"a.txt")<<"one";
  ofstream(input.path/L"b.txt")<<"two";
  fs::create_directory(input.path/L"docs");ofstream(input.path/L"docs/notes.txt")<<"new";
  return publishTree(a,out,input.path,{},policy.output,decide);
 };
 check(run()==out&&fs::file_size(out/L"a.txt")==3&&fs::file_size(out/L"a.txt.panZip.bak")==8&&
       fs::file_size(out/L"b.txt")==21&&fs::exists(out/L"docs/notes.txt"),L"backup and selective publish");
 check(view.prepare()&&!view.replaceable&&view.batch.conflicts.size()==3,L"same-name folder cannot be replaced");
 policy=view.batch;policy.choice=Skip;
 check(run().empty(),L"all skipped");
 policy.choice=Keep;
 check(run()==out&&fs::exists(out/L"docs (2)/notes.txt")&&fs::exists(out/L"a (2).txt"),L"keep both does not merge folders");
 a.nameClashes=true;check(!view.prepare(),L"archive name collisions disable bulk choices");
 a.nameClashes=false;
 while(a.files.size()<=Review::maxTargets)a.files.emplace_back().name=to_wstring(a.files.size());
 check(!view.prepare(),L"bounded local target checks");
 cout<<"Preview conflicts, bulk skip, keep both, replacement backups and identity checks PASS"<<endl;
}
