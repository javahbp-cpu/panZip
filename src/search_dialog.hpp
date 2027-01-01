#pragma once
#include "archive_search.hpp"

namespace archiveSearch {
enum {Folder=1200,Browse,Term,Recursive,Rows,Status,Show,Extract,Open,Stop,PathLabel,NameLabel,Cache,ClearIndex,CacheHint};
constexpr UINT Finished=WM_APP+61;
struct Dialog{
 int px(int n)const{return appearance::scale(w,n);}
 HWND w=nullptr,list=nullptr;
 Stats stats;
 IndexSession session;
 vector<Hit> rows,incoming;
 map<S,size_t> byName;
 mutex guard;
 S error;
 P saved,base;
 shared_ptr<Preview> view;
 shared_ptr<Archive> opened;
 int target=-1,operation=0;
 bool closing=false;
 jthread worker;

 int selected()const{return ListView_GetNextItem(list,-1,LVNI_SELECTED);}
 void status(const S& text){SetDlgItemTextW(w,Status,text.c_str());}
 void enable(){
  for(int id:initializer_list<int>{Folder,Browse,Term,Recursive,NameLabel,IDOK})EnableWindow(GetDlgItem(w,id),!operation);
  for(int id:{Show,Extract,Open})EnableWindow(GetDlgItem(w,id),!operation&&selected()>=0);
  EnableWindow(GetDlgItem(w,Stop),operation!=0);
  EnableWindow(GetDlgItem(w,Cache),!operation&&!content());
  EnableWindow(GetDlgItem(w,ClearIndex),!operation);
 }
 void layout(){
  RECT r;GetClientRect(w,&r);
  auto move=[&](int id,int x,int y,int dx,int dy){MoveWindow(GetDlgItem(w,id),x,y,dx,dy,TRUE);};
  int m=px(14),width=r.right-2*m,bottom=r.bottom-m-px(30),left=m+px(64);
  move(PathLabel,m,m+px(5),px(62),px(22));
  move(Folder,left,m,width-px(164),px(28));
  move(Browse,r.right-m-px(90),m,px(90),px(28));
  move(NameLabel,m,m+px(37),px(90),px(96));
  move(Term,m+px(98),m+px(37),width-px(334),px(28));
  move(Recursive,r.right-m-px(226),m+px(37),px(130),px(28));
  move(IDOK,r.right-m-px(90),m+px(37),px(90),px(28));
  move(Cache,m,px(88),px(152),px(28));
  move(CacheHint,m+px(156),px(93),width-px(254),px(23));
  move(ClearIndex,r.right-m-px(90),px(88),px(90),px(28));
  move(Rows,m,px(125),width,bottom-px(170));
  move(Status,m,bottom-px(34),width,px(24));
  move(Show,m,bottom,px(86),px(30));
  move(Extract,m+px(94),bottom,px(100),px(30));
  move(Open,m+px(202),bottom,px(104),px(30));
  move(Stop,r.right-m-px(178),bottom,px(84),px(30));
  move(IDCANCEL,r.right-m-px(84),bottom,px(84),px(30));
  int space=width-appearance::scrollWidth(appearance::dpiFor(w,dpi))-px(10);
  int sizes[]={space*24/100,space*33/100,space*43/100-px(92),px(92)};
  for(int i=0;i<4;i++)ListView_SetColumnWidth(list,i,sizes[i]);
 }
 void init(HWND dialog){
  w=dialog;list=GetDlgItem(w,Rows);
  appearance::listColors(list);
  ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
  ListView_SetImageList(list,ImageList_Create(px(2),px(26),ILC_COLOR32,1,1),LVSIL_SMALL);
  int col=0;
  for(auto name:{tr(L"文件名"),tr(L"所在压缩包"),tr(L"包内目录"),tr(L"大小")}){
   LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_FMT;c.pszText=(LPWSTR)name;c.cx=px(120);
   c.fmt=col==3?LVCFMT_RIGHT:LVCFMT_LEFT;ListView_InsertColumn(list,col,&c);col++;
  }
  for(auto name:{tr(L"文件名"),tr(L"文本内容")})SendDlgItemMessageW(w,NameLabel,CB_ADDSTRING,0,(LPARAM)name);
  SendDlgItemMessageW(w,NameLabel,CB_SETITEMHEIGHT,WPARAM(-1),px(23));
  SendDlgItemMessageW(w,NameLabel,CB_SETCURSEL,0,0);
  SendDlgItemMessageW(w,Folder,EM_SETCUEBANNER,TRUE,(LPARAM)tr(L"选择或输入要搜索的文件夹"));
  if(current)SetDlgItemTextW(w,Folder,current->file.parent_path().c_str());
  CheckDlgButton(w,Recursive,BST_CHECKED);
  layout();enable();
  hint();
 }
 bool content(){return SendDlgItemMessageW(w,NameLabel,CB_GETCURSEL,0,0)==1;}
 void hint(){
  enable();
  SendDlgItemMessageW(w,Term,EM_SETCUEBANNER,TRUE,(LPARAM)(content()?tr(L"输入正文关键词"):tr(L"例如 合同 或 .xlsx")));
  status(content()?tr(L"搜索 2 MiB 以内的常见文本文件，跳过加密内容。"):tr(L"双击搜索结果可预览图片或文本。"));
 }
 void display(LVITEMW& item){
  if(size_t(item.iItem)>=rows.size()||!(item.mask&LVIF_TEXT)||!item.pszText)return;
  const auto& h=rows[item.iItem];S text;
  switch(item.iSubItem){
   case 0:text=nameSafety::rowLabel(h.name,false,h.index,h.nameClash)+(h.encrypted?tr(L"（加密）"):L"");break;
   case 1:text=nameSafety::visible(h.source->file.lexically_relative(base).wstring());break;
   case 2:text=nameSafety::visible(P(h.name).parent_path().wstring());break;
   case 3:text=sizeText(h.size);break;
  }
  lstrcpynW(item.pszText,text.c_str(),item.cchTextMax);
 }
 void flush(){
  // 仅在界面线程更新虚拟列表。工作线程不碰控件。
  vector<Hit> batch;
  {lock_guard lock(guard);batch.swap(incoming);}
  if(!batch.empty()){
   // 索引未保存重名标记。同一个包的命中连续到达，跨批次也标出第一条重名行。
   bool changed=false;
   for(auto& hit:batch){
    if(rows.empty()||rows.back().source!=hit.source)byName.clear();
    if(hit.source->indexed){
     auto [it,first]=byName.emplace(lower(hit.name),rows.size());
     if(!first){
      if(!rows[it->second].nameClash)changed=true;
      rows[it->second].nameClash=hit.nameClash=true;
     }
    }
    rows.push_back(std::move(hit));
   }
   ListView_SetItemCountEx(list,(int)rows.size(),LVSICF_NOSCROLL|(changed?0:LVSICF_NOINVALIDATEALL));
  }
 }
 void report(S label){
  flush();
  S message=label+tr(L"    已检查 ")+to_wstring(stats.scanned.load())+tr(L" 个包    找到 ")+to_wstring(rows.size())+tr(L" 个文件");
  if(stats.skipped)message+=tr(L"    跳过 ")+to_wstring(stats.skipped.load())+tr(L" 项");
  if(stats.locked)message+=tr(L"    目录加密 ")+to_wstring(stats.locked.load())+tr(L" 个包");
  if(stats.reused)message+=tr(L"    复用索引 ")+to_wstring(stats.reused.load())+tr(L" 个包");
  if(!operation){
   if(stats.indexError)message+=tr(L"    索引未能保存");
   else if(stats.indexFull)message+=tr(L"    索引已满，余下按常规搜索");
   else if(stats.indexed&&!stats.reused)message+=tr(L"    已索引 ")+to_wstring(stats.indexed)+tr(L" 个包");
  }
  status(message);
 }
 void start(int op){
  if(operation)return;
  function<void()> work;
  if(op==IDOK){
   P root=field(GetDlgItem(w,Folder));S key=field(GetDlgItem(w,Term));
   check(!root.empty()&&root.is_absolute(),tr(L"请先选择搜索文件夹。"));
   check(key.find_first_not_of(L" \t")!=S::npos,tr(L"请输入搜索关键词。"));
   bool deep=IsDlgButtonChecked(w,Recursive)==BST_CHECKED;
   bool cache=IsDlgButtonChecked(w,Cache)==BST_CHECKED;
   work=[this,root,key,deep,cache,body=content()]{
    scan(root,key,deep,stats,[this](Hit h){lock_guard lock(guard);incoming.push_back(std::move(h));},body,cache,&session);
   };
   base=root;rows.clear();byName.clear();ListView_SetItemCountEx(list,0,0);
   stats.scanned=0;stats.skipped=0;stats.locked=0;stats.limited=false;stats.reused=0;
   stats.indexed=0;stats.indexError=false;stats.indexFull=false;
   status(tr(L"正在搜索…"));
  }else{
   int i=selected();if(size_t(i)>=rows.size())return;
   auto h=rows[i];P dest;
   if(op==Extract){dest=pickFolder(tr(L"将选中文件提取到（保留包内目录）"),h.source->file.parent_path(),w);if(dest.empty())return;}
   work=[this,h,op,dest]{
    auto a=reopen(h);checkpoint();
    if(op==Open){target=h.index;opened=make_shared<Archive>(std::move(a));return;}
    uniqueEntry(a,h);
    if(op==Show){
     check(!h.encrypted,tr(L"请打开原包，在工具菜单中选择“使用密码打开”。"));
     view=make_shared<Preview>();preview(a,a.files[h.index],*view);
    }else{
     if(!nameSafety::confirm(w,a,{h.index})){cancelTask=true;checkpoint();}
     undo::Session session(a.file.filename().native());saved=unpack(a,dest,false,{h.index});
    }
   };
   status(op==Extract?tr(L"正在提取…"):tr(L"正在读取…"));
  }
  error.clear();view.reset();saved.clear();opened.reset();cancelTask=false;
  worker=jthread([this,work=std::move(work)]{
   try{work();}catch(...){error=failure();}
   PostMessageW(w,Finished,0,0);
  });
  operation=op;enable();
  if(op==IDOK)SetTimer(w,1,150,nullptr);
 }
 void finish(){
  if(!operation)return;
  worker.join();KillTimer(w,1);
  bool stopped=cancelTask.exchange(false);
  int op=exchange(operation,0);
  if(closing){opened.reset();EndDialog(w,0);return;}
  if(op==IDOK)report(stopped?tr(L"已停止"):stats.limited?tr(L"结果过多，请缩小范围"):tr(L"搜索完成"));
  else status(stopped?tr(L"已停止"):tr(L"就绪"));
  enable();
  if(!error.empty()){
   if(!stopped){status(tr(L"操作未完成"));warning(error,w);}
   return;
  }
  if(!saved.empty()){lastResult=saved;status(tr(L"已提取到 ")+saved.wstring());}
  if(stopped)return;
  if(opened){EndDialog(w,IDOK);return;}
  if(view){DialogBoxParamW(appInst,MAKEINTRESOURCEW(101),w,viewDlg,(LPARAM)view.get());view.reset();}
 }
 void command(int id){
  if(id==IDCANCEL||id==Stop){
   if(operation){closing|=id==IDCANCEL;cancelTask=true;status(tr(L"正在停止…"));}
   else if(id==IDCANCEL)EndDialog(w,0);
  }else if(id==IDOK&&GetFocus()==list&&selected()>=0)start(Open);
  else if(id==ClearIndex&&!operation){
   clearIndex();session={};CheckDlgButton(w,Cache,BST_UNCHECKED);status(tr(L"已清除本机索引，压缩包和文件不受影响。"));
  }else if(id==Cache&&!operation&&IsDlgButtonChecked(w,Cache)!=BST_CHECKED)session={};
  else if(id==Browse&&!operation){
   auto path=pickFolder(tr(L"选择要搜索的文件夹"),field(GetDlgItem(w,Folder)),w);
   if(!path.empty()){SetDlgItemTextW(w,Folder,path.c_str());SetFocus(GetDlgItem(w,Term));}
  }else if(id==IDOK||id==Show||id==Extract||id==Open)start(id);
 }
};
inline INT_PTR CALLBACK dialogProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 auto d=(Dialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
 try{
  if(msg==WM_INITDIALOG){appearance::dialog(w);
   d=(Dialog*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);d->init(w);
   SetFocus(GetDlgItem(w,current?Term:Folder));return FALSE;
  }
  if(!d)return FALSE;
  if(msg==WM_GETMINMAXINFO){((MINMAXINFO*)b)->ptMinTrackSize={d->px(640),d->px(400)};return TRUE;}
  if(msg==WM_SIZE&&d->list&&a!=SIZE_MINIMIZED){d->layout();return TRUE;}
  if(msg==WM_CLOSE){d->command(IDCANCEL);return TRUE;}
  if(msg==WM_COMMAND&&LOWORD(a)==NameLabel&&HIWORD(a)==CBN_SELCHANGE){d->hint();return TRUE;}
  if(msg==WM_COMMAND&&HIWORD(a)==BN_CLICKED){d->command(LOWORD(a));return TRUE;}
  if(msg==WM_TIMER&&a==1&&d->operation==IDOK){d->report(cancelTask?tr(L"正在停止…"):tr(L"正在搜索…"));return TRUE;}
  if(msg==Finished){d->finish();return TRUE;}
  if(msg==WM_NOTIFY){
   auto hdr=(NMHDR*)b;if(hdr->hwndFrom!=d->list)return FALSE;
   if(hdr->code==LVN_GETDISPINFOW)d->display(((NMLVDISPINFOW*)b)->item);
   if(hdr->code==LVN_ITEMCHANGED||hdr->code==LVN_ODSTATECHANGED)d->enable();
   if(hdr->code==NM_DBLCLK&&((NMITEMACTIVATE*)b)->iItem>=0)d->start(Show);
   if(hdr->code==LVN_KEYDOWN&&((NMLVKEYDOWN*)b)->wVKey==VK_F4)d->start(Show);
  }
 }catch(...){warning(failure(),w);}
 return FALSE;
}
} // namespace archiveSearch
