#pragma once
inline void testBrowse(HWND w,const P& root){
 {
  TestRegistry registry;
  using namespace browseOptions;
  check(recentPaths().empty(),L"history initially off");
  remember(root/L"ignore.zip");check(!fs::exists(file()),L"opt out stores nothing");
  command(Record);
  for(int i=0;i<12;i++)remember(root/(to_wstring(i)+L".zip"));
  remember(root/L"8.zip");
  auto recent=recentPaths();
  check(recent.size()==10&&recent.front().filename()==L"8.zip"&&recent.back().filename()==L"2.zip",L"recent MRU");
  command(Clear);check(read(recordKey)&&recentPaths().empty(),L"clear recent");
  remember(root/L"last.zip");command(Record);check(!read(recordKey)&&!fs::exists(file()),L"disable deletes history");
 }
 Stage stage(root);
 auto folder=stage.path/L"docs";fs::create_directories(folder/L"inner");
 ofstream(folder/L"a.txt")<<"same";
 ofstream(folder/L"inner"/L"copy.txt")<<"same";
 ofstream(folder/L"b.txt")<<"diff";
 ofstream(folder/L"empty");
 for(auto ext:{L".zip",L".7z",L".tar.gz"}){
  auto archive=make_shared<Archive>(inspect(pack({folder},stage.path/(S(L"duplicates")+ext))));
  if(archive->file.extension()==L".zip"){
   TestRegistry registry;using namespace browseOptions;
   displayArchive(archive);controls();
   auto saved=hidden;hidden=0;
   command(HideBase+2);layout();
   check(!(GetWindowLongW(GetDlgItem(w,VIEW),GWL_STYLE)&WS_VISIBLE)&&read(hiddenKey)==4&&shown(MORE),L"custom toolbar");
   command(Restore);check(shown(VIEW)&&(GetWindowLongW(GetDlgItem(w,VIEW),GWL_STYLE)&WS_VISIBLE),L"toolbar reset");
   hidden=saved;layout();
   command(CLEAR);
   check(!current&&!(GetWindowLongW(GetDlgItem(w,VIEW),GWL_STYLE)&WS_VISIBLE)&&
         (GetWindowLongW(welcomeOpen,GWL_STYLE)&WS_VISIBLE),L"return to compact home");
  }
  archiveSpace::Report report(archive);report.analyze({});
  check(report.rows.size()==1&&report.rows[0].bytes==12&&report.rows[0].count==4&&report.files.size()==4,L"directory analysis");
  archiveSpace::Report sub(archive);sub.analyze(L"docs\\");
  check(sub.rows.size()==4&&sub.total==12,L"nested directory usage");
  for(auto& e:archive->files)e.hasCrc=false;
  archiveSpace::Report matches(archive);matches.compare();
  check(matches.groups==1&&matches.rows.size()==2&&matches.saved==4&&matches.keep.size()==3,L"nonempty duplicates by SHA-256");
  check(archive->files[matches.rows[0].id].name!=archive->files[matches.rows[1].id].name,L"different names same bytes");
  auto result=unpack(*archive,stage.path/(S(L"unique")+ext),false,matches.keep,false,false,{},menu::Here);
  int files=0;for(auto& item:fs::recursive_directory_iterator(result))files+=item.is_regular_file();
  check(files==3,L"one copy per group with unique files retained");
  for(auto data:{&report,&matches}){
   auto d=CreateDialogParamW(appInst,MAKEINTRESOURCEW(159),w,archiveSpace::dialog,(LPARAM)data);
   check(d&&ListView_GetItemCount(GetDlgItem(d,archiveSpace::Rows))==int(data->rows.size()),L"space report rows");
   if(!data->duplicates){
    SendMessageW(d,WM_COMMAND,archiveSpace::Action,0);
    check(ListView_GetItemCount(GetDlgItem(d,archiveSpace::Rows))==4,L"large files view");
   }
   DestroyWindow(d);
  }
 }
 auto synthetic=make_shared<Archive>();
 synthetic->files={{L"abc\\inner\\1.txt"},{L"abc\\2.txt"},{L"abc1\\3.txt"}};
 for(auto& e:synthetic->files)e.size=5;
 archiveSpace::Report implicit(synthetic);implicit.analyze({});
 check(implicit.rows.size()==2&&implicit.rows.front().bytes==10,L"implicit folders");
 check(clipFiles::paths(*synthetic,{1,2})==L"abc\\2.txt\r\nabc1\\3.txt",L"full path copy");
 P temp;
 begin(L"低内存测试",[&](Result&){
  Stage draft(stage.path);temp=draft.path;ofstream(temp/L"unfinished")<<"partial";throw bad_alloc();
 });
 MSG finished{};auto end=GetTickCount64()+10000;
 while(!PeekMessageW(&finished,w,FINISHED,FINISHED,PM_REMOVE)){
  check(GetTickCount64()<end,L"allocation failure completion");Sleep(1);
 }
 auto result=reinterpret_cast<Result*>(finished.lParam);
 check(result&&result->error.find(L"内存不足")!=S::npos&&!fs::exists(temp),L"low memory unwinds private stage");
 // 已确认错误内容，按已取消任务处理，避免在测试时显示警告窗口。
 cancelTask=true;finish(result);check(!busy,L"recovered after low memory");
 cout<<"Directory totals, duplicate SHA-256, unique extraction, toolbar, recent opt-out and memory failure cleanup PASS"<<endl;
}
