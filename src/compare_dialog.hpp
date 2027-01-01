#pragma once
namespace archiveDiff {
enum {Old=1800,Newer,PickOld,PickNew,Swap,Rows,Status,Extract,Changes,Stop,OldLabel,NewLabel,Hint};
constexpr UINT Finished=WM_APP+72;
struct Dialog{
 HWND w=nullptr,list=nullptr;
 jthread worker;
 int operation=0;
 bool closing=false;
 unique_ptr<Comparison> result,incoming;
 S error;P saved;
 int px(int n)const{return appearance::scale(w,n);}
 void status(const S& value){SetDlgItemTextW(w,Status,value.c_str());}
 void enable(){
  for(int id:initializer_list<int>{Old,Newer,PickOld,PickNew,Swap,Changes,IDOK})EnableWindow(GetDlgItem(w,id),!operation);
  EnableWindow(GetDlgItem(w,Stop),operation!=0);
  EnableWindow(GetDlgItem(w,Extract),!operation&&result&&!result->delta.empty());
 }
 void reset(){
  result.reset();
  ListView_SetItemCountEx(list,0,0);
  status(tr(L"选择或拖入两个压缩包，按包内路径、文件大小和 CRC 对比。"));enable();
 }
 void showRows(){
  if(!result)return;
  auto count=result->rows.size();
  if(IsDlgButtonChecked(w,Changes)==BST_CHECKED)count-=result->counts[Same];
  ListView_SetItemCountEx(list,int(count),0);
  status(result->summary());
 }
 void layout(){
  RECT r;GetClientRect(w,&r);
  auto move=[&](int id,int x,int y,int dx,int dy){MoveWindow(GetDlgItem(w,id),x,y,dx,dy,TRUE);};
  int m=px(14),width=r.right-2*m,right=r.right-m,btn=px(84),bottom=r.bottom-m-px(30);
  for(int i=0;i<2;++i){
   int y=m+i*px(36);
   move(i?NewLabel:OldLabel,m,y+px(5),px(44),px(22));
   move(i?Newer:Old,m+px(46),y,width-px(230),px(28));
   move(i?PickNew:PickOld,right-px(176),y,btn,px(28));
  }
  move(Swap,right-btn,m,btn,px(28));move(IDOK,right-btn,m+px(36),btn,px(28));
  move(Changes,m,px(89),px(133),px(25));
  move(Hint,m+px(136),px(92),width-px(136),px(24));
  move(Rows,m,px(121),width,bottom-px(162));move(Status,m,bottom-px(31),width,px(24));
  move(Extract,m,bottom,px(177),px(30));
  move(Stop,right-px(176),bottom,btn,px(30));move(IDCANCEL,right-btn,bottom,btn,px(30));
  int space=width-appearance::scrollWidth(appearance::dpiFor(w,dpi))-px(10);
  int sizes[]={px(88),space-px(292),px(102),px(102)};
  for(int i=0;i<4;i++)ListView_SetColumnWidth(list,i,sizes[i]);
 }
 void init(HWND window){
  w=window;list=GetDlgItem(w,Rows);
  appearance::listColors(list);
  ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
  ListView_SetImageList(list,ImageList_Create(px(2),px(26),ILC_COLOR32,1,1),LVSIL_SMALL);
  int i=0;
  for(auto name:{tr(L"变化"),tr(L"包内路径"),tr(L"旧版大小"),tr(L"新版大小")}){
   LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_FMT;c.pszText=(LPWSTR)name;c.cx=px(90);
   c.fmt=i>1?LVCFMT_RIGHT:LVCFMT_LEFT;ListView_InsertColumn(list,i,&c);++i;
  }
  if(current)SetDlgItemTextW(w,Old,current->file.c_str());
  CheckDlgButton(w,Changes,BST_CHECKED);
  DragAcceptFiles(w,TRUE);layout();reset();
 }
 void display(LVITEMW& item){
  if(!result||!(item.mask&LVIF_TEXT)||size_t(item.iItem)>=result->rows.size())return;
  auto& r=result->rows[item.iItem];S value;
  switch(item.iSubItem){
   case 0:value=tr(labels[r.kind]);break;
   case 1:value=nameSafety::label(result->file(r).name,false,true);break;
   case 2:if(r.oldId>=0)value=sizeText(result->before.archive.files[r.oldId].size);break;
   case 3:if(r.newId>=0)value=sizeText(result->after.archive.files[r.newId].size);break;
  }
  lstrcpynW(item.pszText,value.c_str(),item.cchTextMax);
 }
 void drop(HDROP files){
  struct Cleanup{HDROP files;~Cleanup(){DragFinish(files);}} cleanup{files};
  if(operation)return;
  UINT count=DragQueryFileW(files,UINT_MAX,nullptr,0);
  check(count==1||count==2,tr(L"请拖入一个或两个压缩包。"));
  for(UINT i=0;i<count;i++){
   wchar_t path[32768]{};DragQueryFileW(files,i,path,32768);
   int id=count==2?(i?Newer:Old):(GetWindowTextLengthW(GetDlgItem(w,Old))?Newer:Old);
   SetDlgItemTextW(w,id,path);
  }
 }
 void start(int op,P dest={}){
  if(operation)return;
  P oldPath=field(GetDlgItem(w,Old)),newPath=field(GetDlgItem(w,Newer));
  if(op==IDOK){
   check(oldPath.is_absolute()&&newPath.is_absolute(),tr(L"请先选择两个压缩包。"));
   reset();
  }else if(!result||result->delta.empty()||dest.empty())return;
  cancelTask=false;error.clear();saved.clear();incoming.reset();
  worker=jthread([this,op,oldPath,newPath,dest]{
   try{
    if(op==IDOK)incoming=make_unique<Comparison>(oldPath,newPath);
    else saved=result->extract(dest,true);
   }catch(...){error=failure();}
   PostMessageW(w,Finished,0,0);
  });
  operation=op;enable();status(op==IDOK?tr(L"正在对比…"):tr(L"正在提取…"));
 }
 void finish(){
  if(!operation)return;
  worker.join();int op=exchange(operation,0);bool stopped=cancelTask.exchange(false);
  if(!saved.empty())lastResult=saved;
  if(closing){EndDialog(w,0);return;}
  if(!saved.empty())status(tr(L"已提取到 ")+saved.native());
  else if(stopped)status(tr(L"已停止"));
  else if(!error.empty()){status(tr(L"操作未完成"));warning(error,w);}
  else if(op==IDOK){result=std::move(incoming);showRows();}
  enable();
 }
 void command(int id){
  if(id==IDCANCEL||id==Stop){
   if(operation){closing|=id==IDCANCEL;cancelTask=true;status(tr(L"正在停止…"));}
   else if(id==IDCANCEL)EndDialog(w,0);
   return;
  }
  if(operation)return;
  if(id==PickOld||id==PickNew){
   auto files=choose(true,false,w);
   if(!files.empty())SetDlgItemTextW(w,id==PickOld?Old:Newer,files[0].c_str());
  }else if(id==Swap){
   auto old=field(GetDlgItem(w,Old)),fresh=field(GetDlgItem(w,Newer));
   SetDlgItemTextW(w,Old,fresh.c_str());SetDlgItemTextW(w,Newer,old.c_str());
  }else if(id==Changes)showRows();
  else if(id==IDOK)start(id);
  else if(id==Extract&&result&&!result->delta.empty()){
   if(!nameSafety::confirm(w,result->after.archive,result->delta))return;
   auto dest=pickFolder(tr(L"在此处新建文件夹，只提取新版中新增和修改的文件"),result->after.archive.file.parent_path(),w);
   if(!dest.empty())start(id,dest);
  }
 }
};
inline INT_PTR CALLBACK dialogProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 auto d=(Dialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
 try{
  if(msg==WM_INITDIALOG){
   appearance::dialog(w);d=(Dialog*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);d->init(w);
   SetFocus(GetDlgItem(w,current?Newer:Old));return FALSE;
  }
  if(!d)return FALSE;
  if(msg==WM_GETMINMAXINFO){((MINMAXINFO*)b)->ptMinTrackSize={d->px(640),d->px(390)};return TRUE;}
  if(msg==WM_SIZE&&d->list&&a!=SIZE_MINIMIZED){d->layout();return TRUE;}
  if(msg==WM_CLOSE){d->command(IDCANCEL);return TRUE;}
  if(msg==WM_DROPFILES){d->drop((HDROP)a);return TRUE;}
  if(msg==WM_COMMAND&&HIWORD(a)==EN_CHANGE&&(LOWORD(a)==Old||LOWORD(a)==Newer)){if(!d->operation)d->reset();return TRUE;}
  if(msg==WM_COMMAND&&HIWORD(a)==BN_CLICKED){d->command(LOWORD(a));return TRUE;}
  if(msg==Finished){d->finish();return TRUE;}
  if(msg==WM_NOTIFY&&((NMHDR*)b)->hwndFrom==d->list&&((NMHDR*)b)->code==LVN_GETDISPINFOW)d->display(((NMLVDISPINFOW*)b)->item);
 }catch(...){warning(failure(),w);}
 return FALSE;
}
} // namespace archiveDiff
