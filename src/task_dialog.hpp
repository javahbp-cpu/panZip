#pragma once
namespace extraction {
// 写完最后一块后还要校验、写来源标记并发布。成功回调才代表本次任务完成。
inline int runningPercent(U done,U total){
 return total?min(99,int(min(done,total)*100.0/total)):0;
}
inline void marquee(HWND bar,bool rolling){
 auto style=GetWindowLongPtrW(bar,GWL_STYLE);
 if(bool(style&PBS_MARQUEE)==rolling)return;
 SetWindowLongPtrW(bar,GWL_STYLE,rolling?style|PBS_MARQUEE:style&~PBS_MARQUEE);
 SendMessageW(bar,PBM_SETMARQUEE,rolling,24);
}
enum {Add=1300,Remove,Resume,Rows,Label,Folder,Browse,Bar,Status,Pause,Stop,Retry};
constexpr UINT Finished=WM_APP+62;
enum State{Waiting,Running,Stopped,Failed,Complete};
struct Job{P file;State state=Waiting;S detail;int cp=0;};
struct Dialog{
 int px(int n)const{return appearance::scale(w,n);}
 HWND w=nullptr,list=nullptr;
 vector<Job> jobs;
 int active=-1;
 bool closing=false,retrying=false,waitingDisk=false;
 unique_ptr<BatchPasswords> passwords;
 undo::Batch undoBatch;
 bool undoSaved=false;
 int lastJob=-1;
 enum Mode{Reading,Regular,Direct,Durable};
 atomic<Mode> mode=Reading;
 resumeZip::Progress progress;
 diskTasks::PauseControl control;
 U since=0,baseline=0;
 P dest,saved;
 S error;
 jthread worker;

 void status(const S& s){SetDlgItemTextW(w,Status,s.c_str());}
 int selected()const{return ListView_GetNextItem(list,-1,LVNI_SELECTED);}
 void enable(){
  bool idle=active<0;
  for(int id:{Add,Folder,Browse,Resume})EnableWindow(GetDlgItem(w,id),idle);
  EnableWindow(GetDlgItem(w,Remove),idle&&selected()>=0);
  EnableWindow(GetDlgItem(w,IDOK),idle&&any_of(jobs.begin(),jobs.end(),[](auto& j){return j.state==Waiting||j.state==Stopped;}));
  EnableWindow(GetDlgItem(w,Retry),idle&&any_of(jobs.begin(),jobs.end(),[](auto& j){return j.state==Failed;}));
  EnableWindow(GetDlgItem(w,Stop),!idle&&!cancelTask);
  EnableWindow(GetDlgItem(w,Pause),!idle&&!cancelTask&&mode>=Direct);
  SetDlgItemTextW(w,Pause,control.paused?tr(L"继续"):tr(L"暂停"));
 }
 void layout(){
  RECT r;GetClientRect(w,&r);
  auto move=[&](int id,int x,int y,int dx,int dy){MoveWindow(GetDlgItem(w,id),x,y,dx,dy,TRUE);};
  int m=px(14),width=r.right-2*m,bottom=r.bottom-m-px(30),right=r.right-m;
  move(Add,m,m,px(120),px(30));move(Remove,m+px(128),m,px(76),px(30));
  move(Resume,right-px(160),m,px(160),px(30));
  move(Rows,m,px(54),width,bottom-px(168));
  int space=width-appearance::scrollWidth(appearance::dpiFor(w,dpi))-px(10);
  ListView_SetColumnWidth(list,0,space*34/100);
  ListView_SetColumnWidth(list,1,px(106));
  ListView_SetColumnWidth(list,2,space-space*34/100-px(106));
  move(Label,m,bottom-px(99),px(86),px(23));
  move(Folder,m+px(88),bottom-px(104),width-px(176),px(28));
  move(Browse,right-px(80),bottom-px(104),px(80),px(28));
  move(Bar,m,bottom-px(64),width,px(10));
  move(Status,m,bottom-px(43),width,px(36));
  move(IDOK,m,bottom,px(84),px(30));move(Pause,m+px(92),bottom,px(84),px(30));
  move(Stop,m+px(184),bottom,px(84),px(30));move(Retry,m+px(276),bottom,px(110),px(30));
  move(IDCANCEL,right-px(84),bottom,px(84),px(30));
 }
 void row(int i,S state){
  auto& job=jobs[i];
  ListView_SetItemText(list,i,1,state.data());
  auto detail=job.detail.empty()?job.file.parent_path().wstring():job.detail;
  replace(detail.begin(),detail.end(),L'\n',L' ');
  ListView_SetItemText(list,i,2,detail.data());
 }
 void add(const vector<P>& paths){
  set<S> seen;
  for(auto& j:jobs)seen.insert(lower(j.file.wstring()));
  for(auto& path:paths){
   auto file=volumes::first(fs::absolute(path).lexically_normal());
   if(!seen.insert(lower(file.wstring())).second)continue;
   if(field(GetDlgItem(w,Folder)).empty())SetDlgItemTextW(w,Folder,file.parent_path().c_str());
   auto name=file.filename().wstring();
   LVITEMW item{};item.mask=LVIF_TEXT;item.iItem=int(jobs.size());item.pszText=name.data();
   jobs.push_back({file});ListView_InsertItem(list,&item);row(item.iItem,tr(L"等待"));
  }
  enable();
 }
 void init(HWND dialog){
  w=dialog;list=GetDlgItem(w,Rows);
  appearance::listColors(list);
  ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
  ListView_SetImageList(list,ImageList_Create(px(2),px(26),ILC_COLOR32,1,1),LVSIL_SMALL);
  int i=0;
  for(auto name:{tr(L"压缩包"),tr(L"状态"),tr(L"位置或说明")}){
   LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=(LPWSTR)name;c.cx=px(120);
   ListView_InsertColumn(list,i,&c);++i;
  }
  CheckDlgButton(w,Resume,BST_CHECKED);
  SendDlgItemMessageW(w,Folder,EM_SETCUEBANNER,TRUE,(LPARAM)tr(L"选择保存位置"));
  layout();
  if(current){add({current->file});jobs.front().cp=current->cp;}
  enable();
  status(tr(L"续解时选原包和原目录。分卷只需添加一次。"));
 }
 void tick(){
  if(cancelTask){status(tr(L"正在停止…"));return;}
  auto m=mode.load();
  EnableWindow(GetDlgItem(w,Pause),m>=Direct);
  bool queued=diskTasks::waiting&&!control.paused;
  if(queued!=waitingDisk){
   waitingDisk=queued;
   row(active,queued?tr(L"等待磁盘"):control.paused?tr(L"暂停中"):tr(L"正在解压"));
  }
  if(queued){since=0;status(tr(diskTasks::message));return;}
  auto phase=outputFiles::phase.load();if(phase)phase=tr(phase);
  marquee(GetDlgItem(w,Bar),phase&&!control.paused);
  if(phase){status(control.paused?S(tr(L"暂停中    "))+phase:S(phase));return;}
  if(m<Direct){status(m==Reading?tr(L"正在读取压缩包…"):tr(L"正在解压，当前格式不支持暂停或续解。"));return;}
  U total=totalBytes,done=min(doneBytes.load(),total);
  if(total&&done==total&&!control.paused&&!progress.checking){
   marquee(GetDlgItem(w,Bar),true);status(tr(L"正在收尾…"));return;
  }
  int percent=runningPercent(done,total);
  SendDlgItemMessageW(w,Bar,PBM_SETPOS,percent,0);
  S msg=to_wstring(percent)+L"%    "+sizeText(done)+L" / "+sizeText(total);
  if(control.paused){status(tr(L"暂停中    ")+msg);return;}
  if(progress.checking){since=0;status(tr(L"正在校验已有文件    已复用 ")+to_wstring(progress.reused.load())+tr(L" 个"));return;}
  U now=GetTickCount64(),written=done-min(done,progress.reusedBytes.load());
  if(!since){since=now;baseline=written;}
  if(now>since&&written>baseline){
   U speed=U((written-baseline)*1000.0/(now-since));
   if(speed&&done<total){
    U seconds=(total-done-1)/speed+1;
    msg+=L"    "+sizeText(speed)+tr(L"/s    预计还需 ");
    if(seconds>=60)msg+=to_wstring(seconds/60)+tr(L" 分 ");
    msg+=to_wstring(seconds%60)+tr(L" 秒");
   }
  }
  status(msg+(m==Durable?tr(L"    可断点续解"):tr(L"    停止后需重新解压")));
 }
 bool scheduled(State s)const{return retrying?s==Failed:s==Waiting||s==Stopped;}
 void next(int first){
  // 顺序处理各个压缩包，包内仍按原有线程策略并行。重试不触碰已成功的项目。
  int i=first;
  while(i<int(jobs.size())&&!scheduled(jobs[i].state))++i;
  if(i==int(jobs.size())){
   passwords.reset();
   auto count=[&](State s){return count_if(jobs.begin(),jobs.end(),[=](auto& j){return j.state==s;});};
   status(tr(L"已完成 ")+to_wstring(count(Complete))+tr(L" 个    失败 ")+to_wstring(count(Failed))+tr(L" 个    双击任务查看详情"));
   enable();return;
  }
  auto& job=jobs[i];
  bool resume=IsDlgButtonChecked(w,Resume)==BST_CHECKED;
  cancelTask=false;control.pause(false);mode=Reading;since=0;waitingDisk=false;
  doneBytes=0;totalBytes=0;workers=0;progress.checking=false;progress.reused=0;progress.reusedBytes=0;
  saved.clear();error.clear();
  worker=jthread([this,file=job.file,cp=job.cp,resume,last=i==lastJob]{
   try{
    checkpoint();auto a=inspect(file,cp);checkpoint();
    if(!nameSafety::confirm(w,a)){cancelTask=true;checkpoint();}
    bool durable=resume&&resumeZip::supported(a);
    mode=durable?Durable:(a.fast||a.seven||a.rar||a.tar)?Direct:Regular;
    if(mode>=Direct)diskTasks::task=&control;
    BatchPasswords::Scope scope(passwords.get());
    undo::Session session(undoBatch);
    saved=durable?resumeZip::run(a,dest,progress):unpack(a,dest);
   }catch(...){error=failure();}
   // 整批结束或中途停止后，仅登记真正发布的文件，避免逐包改写历史。
   if(last||cancelTask)undoSaved=undoBatch.save();
   PostMessageW(w,Finished,0,0);
  });
  active=i;job.state=Running;job.detail.clear();row(i,tr(L"正在解压"));ListView_EnsureVisible(list,i,FALSE);
  SendDlgItemMessageW(w,Bar,PBM_SETPOS,0,0);
  SetTimer(w,1,180,nullptr);enable();tick();
 }
 void finish(){
  if(active<0)return;
  worker.join();KillTimer(w,1);marquee(GetDlgItem(w,Bar),false);
  bool stopped=cancelTask.exchange(false);control.pause(false);
  int i=exchange(active,-1);auto& job=jobs[i];
  if(!saved.empty()){
   job.state=Complete;lastResult=saved;job.detail=saved.wstring();
   if(progress.reused)job.detail=tr(L"复用 ")+to_wstring(progress.reused.load())+tr(L" 个文件    ")+job.detail;
   row(i,tr(L"已完成"));SendDlgItemMessageW(w,Bar,PBM_SETPOS,100,0);
  }else if(stopped){
   job.state=Stopped;job.detail=mode==Durable?tr(L"用原包和同一目录继续"):tr(L"需重新解压");row(i,tr(L"已停止"));
  }else{
   job.state=Failed;job.detail=error;row(i,tr(L"失败"));
  }
  // 用户可能在工作线程发送完成消息后才点停止。
  if(closing||stopped)passwords.reset();
  if((closing||stopped)&&!undoSaved)undoSaved=undoBatch.save();
  if(closing){EndDialog(w,0);return;}
  if(stopped){enable();status(tr(L"队列已停止。点击「开始」继续未完成的任务。"));return;}
  next(i+1);
 }
 void command(int id){
  if(id==IDCANCEL||id==Stop){
   if(active<0){if(id==IDCANCEL)EndDialog(w,0);return;}
   closing|=id==IDCANCEL;cancelTask=true;control.pause(false);enable();tick();return;
  }
  if(active>=0){
   if(id==Pause&&!cancelTask&&mode>=Direct){
    control.pause(!control.paused);since=0;
    row(active,control.paused?tr(L"暂停中"):tr(L"正在解压"));enable();tick();
   }
   return;
  }
  if(id==Add)add(choose(true,true,w));
  else if(id==Remove&&selected()>=0){
   int i=selected();ListView_DeleteItem(list,i);jobs.erase(jobs.begin()+i);enable();
   status(tr(L"已从列表移除，磁盘上的文件不变。"));
  }else if(id==Browse){
   auto path=pickFolder(tr(L"选择解压目录"),field(GetDlgItem(w,Folder)),w);
   if(!path.empty())SetDlgItemTextW(w,Folder,path.c_str());
  }else if(id==IDOK||id==Retry){
   dest=field(GetDlgItem(w,Folder));check(dest.is_absolute(),tr(L"请选择解压目录。"));
   retrying=id==Retry;
   int count=0;
   for(int i=0;i<int(jobs.size());++i)if(scheduled(jobs[i].state)){lastJob=i;++count;}
   if(!count)return;
   passwords=count>1?make_unique<BatchPasswords>():nullptr;
   undoSaved=false;undoBatch={};
   undoBatch.record.archive=count==1?jobs[lastJob].file.filename().native():to_wstring(count)+tr(L" 个压缩包");
   next(0);
  }
 }
};
inline INT_PTR CALLBACK dialogProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 auto d=(Dialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
 try{
  if(msg==WM_INITDIALOG){appearance::dialog(w);
   d=(Dialog*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);d->init(w);return TRUE;
  }
  if(!d)return FALSE;
  if(msg==WM_GETMINMAXINFO){((MINMAXINFO*)b)->ptMinTrackSize={d->px(590),d->px(370)};return TRUE;}
  if(msg==WM_SIZE&&d->list&&a!=SIZE_MINIMIZED){d->layout();return TRUE;}
  if(msg==WM_CLOSE){d->command(IDCANCEL);return TRUE;}
  if(msg==WM_COMMAND&&HIWORD(a)==BN_CLICKED){d->command(LOWORD(a));return TRUE;}
  if(msg==WM_TIMER&&a==1&&d->active>=0){d->tick();return TRUE;}
  if(msg==Finished){d->finish();return TRUE;}
  if(msg==WM_NOTIFY){
   auto hdr=(NMHDR*)b;if(hdr->hwndFrom!=d->list)return FALSE;
   if(hdr->code==LVN_ITEMCHANGED)d->enable();
   if(hdr->code==NM_DBLCLK){
    int i=((NMITEMACTIVATE*)b)->iItem;
    if(size_t(i)<d->jobs.size()){
     auto& j=d->jobs[i];auto text=j.file.wstring()+L"\n\n"+j.detail;
     MessageBoxW(w,text.c_str(),tr(L"任务详情"),MB_OK);
    }
   }
  }
 }catch(...){warning(failure(),w);}
 return FALSE;
}
} // namespace extraction
