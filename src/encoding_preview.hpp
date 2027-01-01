#pragma once
inline constexpr auto& encodings=menu::encodings;
namespace encodingPreview {
inline constexpr const wchar_t* labels[]={L"自动",L"简体中文 GBK",L"UTF-8",L"日文 Shift-JIS",L"简体中文 GB18030"};
static_assert(size(labels)==size(encodings)&&CP18030-CPAUTO+1==size(encodings));
enum {Label=2580,Choice,Hint,Rows,Status};
constexpr UINT Finished=WM_APP+98;
inline shared_ptr<Archive> reopen(const Archive& source,int cp){
 ArchiveLock lock(source);
 auto next=make_shared<Archive>(inspect(source.file,cp,source.key));
 check(!next->locked,tr(L"请先用密码打开压缩包。"));
 return next;
}
inline void apply(const shared_ptr<Archive>& source,int cp){
 if(cp==source->cp)return;
 begin(tr(L"读取文件名"),[source,cp](Result& r){r.opened=reopen(*source,cp);});
}
struct Dialog{
 shared_ptr<Archive> source,preview,incoming;
 HWND w=nullptr,list=nullptr;
 vector<int> changes;
 int focus=-1,choice=0;
 S error;
 bool closing=false;
 jthread prior,worker;
 int px(int n)const{return appearance::scale(w,n);}
 void layout(){
  RECT area{};GetClientRect(w,&area);
  int m=px(14),width=area.right-2*m,btn=px(84),bottom=area.bottom-m-px(30);
  auto move=[&](int id,int x,int y,int dx,int dy){MoveWindow(GetDlgItem(w,id),x,y,dx,dy,TRUE);};
  move(Label,m,m+px(4),px(68),px(23));move(Choice,m+px(70),m,px(186),px(168));
  move(Hint,m+px(270),m+px(4),width-px(270),px(24));
  move(Rows,m,m+px(40),width,bottom-m-px(86));move(Status,m,bottom-px(35),width,px(26));
  move(IDOK,m+width-2*btn-px(8),bottom,btn,px(30));move(IDCANCEL,m+width-btn,bottom,btn,px(30));
  int space=width-appearance::scrollWidth(appearance::dpiFor(w,dpi))-px(8);
  for(int i=0;i<2;i++)ListView_SetColumnWidth(list,i,space/2);
 }
 void status(const S& text){SetDlgItemTextW(w,Status,text.c_str());}
 void render(){
  ListView_SetItemCountEx(list,int(changes.empty()?source->files.size():changes.size()),0);
  int row=focus;
  if(!changes.empty()){
   auto it=find(changes.begin(),changes.end(),focus);
   row=it==changes.end()?0:int(it-changes.begin());
  }
  if(row>=0){
   ListView_SetItemState(list,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
   ListView_EnsureVisible(list,row,FALSE);
  }
  InvalidateRect(list,nullptr,TRUE);
  EnableWindow(GetDlgItem(w,IDOK),preview&&preview!=source);
  if(!preview)status(error);
  else if(preview==source)status(tr(L"选择另一种编码，查看解压后的文件名。"));
  else if(changes.empty())status(tr(L"文件名与当前相同。"));
  else status(tr(L"仅显示有变化的 ")+to_wstring(changes.size())+tr(L" 项，共 ")+to_wstring(source->files.size())+tr(L" 项。"));
 }
 void init(HWND window){
  w=window;list=GetDlgItem(w,Rows);appearance::listColors(list);
  ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
  ListView_SetImageList(list,ImageList_Create(px(2),px(26),ILC_COLOR32,1,1),LVSIL_SMALL);
  for(int i=0;i<int(size(labels));++i){
   SendDlgItemMessageW(w,Choice,CB_ADDSTRING,0,(LPARAM)tr(labels[i]));
   if(source->cp==encodings[i])choice=i;
  }
  SendDlgItemMessageW(w,Choice,CB_SETCURSEL,choice,0);
  S from=S(tr(L"当前 · "))+tr(labels[choice]);
  for(int i=0;i<2;++i){
   LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=(LPWSTR)(i?tr(L"预览"):from.c_str());c.cx=px(240);
   ListView_InsertColumn(list,i,&c);
  }
  layout();preview=source;render();
 }
 void display(LVITEMW& item){
  if(!(item.mask&LVIF_TEXT)||item.iItem<0||worker.joinable())return;
  if(!item.pszText||item.cchTextMax<=0)return;
  *item.pszText=0;
  auto a=item.iSubItem?preview:source;
  if(!a||size_t(item.iItem)>=(changes.empty()?a->files.size():changes.size()))return;
  auto index=changes.empty()?item.iItem:changes[item.iItem];
  auto& e=a->files[index];
  auto name=nameSafety::rowLabel(e.name,e.dir,index,e.nameClash,true);
  lstrcpynW(item.pszText,name.c_str(),item.cchTextMax);
 }
 void start(){
  if(closing)return;
  if(worker.joinable()){cancelTask=true;return;}
  auto cp=encodings[choice];
  ListView_SetItemCountEx(list,0,0);changes.clear();preview.reset();incoming.reset();error.clear();
  EnableWindow(GetDlgItem(w,IDOK),FALSE);
  if(cp==source->cp){preview=source;render();return;}
  status(tr(L"正在读取文件名…"));
  worker=jthread([this,cp]{
   try{
    if(prior.joinable())prior.join();
    checkpoint();
    auto next=reopen(*source,cp);
    // 兼容引擎可能重排条目。不能确认是同一项时，不把两个名字并排展示。
    constexpr auto mismatch=L"两次读取的目录不一致，无法逐项对照。";
    check(next->files.size()==source->files.size()&&next->cp==cp,mismatch);
    for(size_t i=0;i<next->files.size();++i){
     checkpoint();
     auto& a=source->files[i];auto& b=next->files[i];
     check(a.dir==b.dir&&a.size==b.size&&(!a.hasCrc||!b.hasCrc||a.crc==b.crc)&&
           (a.offset==UINT64_MAX||b.offset==UINT64_MAX||a.offset==b.offset),mismatch);
     if(a.name!=b.name)changes.push_back(int(i));
    }
    incoming=std::move(next);
   }catch(...){error=failure();}
   PostMessageW(w,Finished,0,0);
  });
 }
 void finish(){
  if(!worker.joinable())return;
  worker.join();bool stopped=cancelTask.exchange(false);
  if(closing){EndDialog(w,IDCANCEL);return;}
  if(stopped){start();return;}
  if(!incoming)changes.clear();
  preview=std::move(incoming);render();
 }
 void close(int id){
  if(worker.joinable()){
   if(id==IDCANCEL){closing=true;cancelTask=true;status(tr(L"正在停止…"));}
   return;
  }
  if(id==IDCANCEL||(id==IDOK&&preview&&preview!=source))EndDialog(w,id);
 }
};
inline INT_PTR CALLBACK dialogProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 auto d=(Dialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
 try{
  if(msg==WM_INITDIALOG){
   appearance::dialog(w);d=(Dialog*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);d->init(w);return TRUE;
  }
  if(!d)return FALSE;
  if(msg==WM_GETMINMAXINFO){((MINMAXINFO*)b)->ptMinTrackSize={d->px(600),d->px(290)};return TRUE;}
  if(msg==WM_SIZE&&d->list&&a!=SIZE_MINIMIZED){d->layout();return TRUE;}
  if(msg==WM_CLOSE){d->close(IDCANCEL);return TRUE;}
  if(msg==Finished){d->finish();return TRUE;}
  if(msg==WM_COMMAND&&HIWORD(a)==CBN_SELCHANGE&&LOWORD(a)==Choice){
   int index=int(SendDlgItemMessageW(w,Choice,CB_GETCURSEL,0,0));
   if(index>=0&&index<int(size(encodings))){d->choice=index;d->start();}
   return TRUE;
  }
  if(msg==WM_COMMAND&&HIWORD(a)==BN_CLICKED){d->close(LOWORD(a));return TRUE;}
  if(msg==WM_NOTIFY&&((NMHDR*)b)->hwndFrom==d->list&&((NMHDR*)b)->code==LVN_GETDISPINFOW)d->display(((NMLVDISPINFOW*)b)->item);
 }catch(...){warning(failure(),w);}
 return FALSE;
}
inline void show(const shared_ptr<Archive>& a){
 check(!a->locked,tr(L"请先用密码打开压缩包。"));
 Dialog d;d.source=a;
 int row=ListView_GetNextItem(listBox,-1,LVNI_SELECTED);
 if(row>=0&&size_t(row)<visible.size())d.focus=visible[row];
 d.prior=thumbnails::suspend();cancelTask=false;busy=true;
 auto rc=DialogBoxParamW(appInst,MAKEINTRESOURCEW(158),win,dialogProc,(LPARAM)&d);
 busy=false;
 check(rc!=-1,tr(L"无法打开文件名编码对照窗口。"));
 if(rc==IDOK&&d.preview){
  // 直接采用对照过的目录，避免再读一遍大包。用户停留在对话框期间原包也可能已更改。
  begin(tr(L"应用文件名"),[preview=std::move(d.preview)](Result& r){
   ArchiveLock lock(*preview);checkpoint();r.opened=preview;
  });
 }else controls();
}
} // namespace encodingPreview
