#pragma once
// 不移动鼠标或操作资源管理器。窗口判别用合成句柄，解压和同卷发布使用真实文件。
inline void testDragTarget(const P& root){
 namespace dt=dragTarget;
 dt::Hit hit{HWND(1),HWND(2),HWND(3),HWND(4),42,{30,50}};
 check(dt::background(hit,UIA_ListControlTypeId,42,hit.list)&&
       !dt::background(hit,UIA_ListItemControlTypeId,42,hit.list)&&
       !dt::background(hit,UIA_TextControlTypeId,42,hit.list)&&
       !dt::background(hit,UIA_ListControlTypeId,41,hit.list)&&
       !dt::background(hit,UIA_ListControlTypeId,42,HWND(10)),L"only the matching list background");
 auto saved=current;Stage stage(root);
 auto first=stage.path/L"first";fs::create_directory(first);
 auto desktop=[](int id){
  wchar_t text[MAX_PATH]{};SHGetFolderPathW(nullptr,id|CSIDL_FLAG_DONT_VERIFY,nullptr,SHGFP_TYPE_CURRENT,text);return P(text);
 };
 check(!dt::localFolder(desktop(CSIDL_DESKTOPDIRECTORY))&&!dt::localFolder(desktop(CSIDL_COMMON_DESKTOPDIRECTORY))&&
       !dt::localFolder(LR"(\\server\share\files)")&&!dt::localFolder(L"relative")&&
       !dt::localFolder(first/L"../other"),L"desktop, UNC and ambiguous folders use OLE");
 auto identify=[&](const P& path){
  dt::Directory locked;auto stamp=locked.lock(path);
  check(stamp.directory()&&stamp.file,L"ordinary local drop directory");
  return dt::Destination{hit,path,stamp};
 };
 auto dest=identify(first);
 auto changed=dest;
 check(dest.same(changed),L"same tab and same path");
 changed.hit.view=HWND(99);check(!dest.same(changed),L"different Explorer tab");
 changed=dest;changed.hit.point.x++;
 check(!dest.same(changed)&&dest.hit.sameView(changed.hit),L"moving within the view requires a fresh hit test");
 changed=dest;changed.hit.receiver=HWND(5);check(!dest.same(changed),L"OLE receiver changed");
 changed=dest;changed.hit.root=HWND(8);check(!dest.same(changed),L"another frame");
 changed=dest;changed.path=first.parent_path();check(!dest.same(changed),L"navigation in same tab");
 dragOut::Source source;
 IDropSourceNotify* notify=nullptr;
 check(SUCCEEDED(source.QueryInterface(IID_PPV_ARGS(&notify)))&&notify,L"OLE target notifications");
 notify->DragEnterTarget(nullptr);source.GiveFeedback(DROPEFFECT_COPY);
 check(source.hover.update().empty()&&source.QueryContinueDrag(FALSE,0)==DRAGDROP_S_DROP&&source.released,
       L"uncertain release keeps ordinary OLE");
 notify->DragLeaveTarget();notify->Release();
 dt::Probe verify;
 jthread signal([&]{SetEvent(verify.ready);});
 check(verify.confirm(),L"OLE apartment can receive the background result");
 signal.join();
 auto input=stage.path/L"docs";
 fs::create_directories(input/L"docs");fs::create_directories(input/L"extra");
 ofstream(input/L"docs/inner.txt")<<"inner";ofstream(input/L"outer.txt")<<"outer";ofstream(input/L"extra/other.txt")<<"other";
 auto read=[](const P& path){
  ifstream in(path,ios::binary);return string(istreambuf_iterator<char>(in),{});
 };
 const string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
 int seq=0;
 for(S ext:{L".zip",L".7z"}){
  auto archive=pack({input},stage.path/(L"sample"+ext));ofstream(P(archive.native()+L":Zone.Identifier"),ios::binary)<<mark;
  current=make_shared<Archive>(inspect(archive));
  auto transfer=[&](const dt::Destination& target,vector<S> names,bool success=true){
   vector<int> selected;
   for(auto& name:names){
    auto& entries=current->files;
    auto it=find_if(entries.begin(),entries.end(),[&](auto& e){return e.name==name;});
    check(it!=entries.end(),L"drag target fixture entry");selected.push_back(int(it-entries.begin()));
   }
   auto ids=expanded(selected);
   dragOut::Transfer job;Result result;
   jthread worker([&]{job.run(*current,selected,ids,result);});
   job.destination=target;SetEvent(job.finished);worker.join();
   check(WaitForSingleObject(job.request,0)==WAIT_TIMEOUT&&!job.items&&
         (success?result.path==target.path&&result.dragError.empty():result.path.empty()&&!result.dragError.empty()),
         L"direct extraction without OLE rendering "+result.dragError);
   for(auto& file:fs::directory_iterator(target.path))
    check(!file.path().filename().native().starts_with(L".fz-"),L"direct stage cleanup");
  };
  auto folder=stage.path/(L"drop"+to_wstring(++seq));fs::create_directory(folder);
  auto target=identify(folder);
  ofstream(folder/L"outer.txt")<<"keep";
  transfer(target,{L"docs\\docs",L"docs\\outer.txt"});
  check(read(folder/L"docs/inner.txt")=="inner"&&read(folder/L"outer.txt")=="keep"&&
        read(folder/L"outer (2).txt")=="outer"&&!fs::exists(folder/L"docs/docs")&&
        read(folder/L"docs/inner.txt:Zone.Identifier")==mark,L"drag same parent, collision and mark");
  transfer(target,{L"docs\\docs\\inner.txt"});
  check(read(folder/L"inner.txt")=="inner",L"drag single nested file");
  auto other=stage.path/(L"tree"+to_wstring(++seq));fs::create_directory(other);
  transfer(identify(other),{L"docs\\docs\\inner.txt",L"docs\\extra\\other.txt"});
  check(read(other/L"docs/docs/inner.txt")=="inner"&&read(other/L"docs/extra/other.txt")=="other"&&
        !fs::exists(other/L"docs/outer.txt"),L"different parents retain selected subtree");
  auto overlap=stage.path/(L"overlap"+to_wstring(++seq));fs::create_directory(overlap);
  transfer(identify(overlap),{L"docs",L"docs\\docs"});
  check(read(overlap/L"docs/docs/inner.txt")=="inner"&&read(overlap/L"docs/outer.txt")=="outer"&&
        !fs::exists(overlap/L"docs (2)"),L"selected parent and child appear once");
  if(ext==L".zip"){
   fs::rename(first,stage.path/L"moved");fs::create_directory(first);
   check(!dest.same(identify(first)),L"changed directory identity");
   transfer(dest,{L"docs\\outer.txt"},false);
   check(fs::is_empty(first)&&fs::is_empty(stage.path/L"moved"),L"no files in replacement directory");
  }
 }
 current=saved;
 cout<<"Explorer drop identity, OLE fallback, direct ZIP/7Z, nesting, collisions and origin marks PASS"<<endl;
}
