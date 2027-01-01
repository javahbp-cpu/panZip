#pragma once
namespace archiveSpace {
enum {Summary=2600,Rows,Action};
inline void populate(HWND w,const Report& report){
 auto list=GetDlgItem(w,Rows);
 SetDlgItemTextW(w,Summary,report.summary().c_str());
 SetDlgItemTextW(w,Action,report.duplicates?tr(L"每组只解压一份…"):report.all?tr(L"按文件夹查看"):tr(L"查看所有文件"));
 EnableWindow(GetDlgItem(w,Action),!report.duplicates||report.groups);
 ListView_SetItemCountEx(list,0,0);ListView_SetItemCountEx(list,int(report.view().size()),0);
 if(!report.view().empty())ListView_SetItemState(list,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
 EnableWindow(GetDlgItem(w,IDOK),!report.view().empty());
}
inline INT_PTR CALLBACK dialog(HWND w,UINT msg,WPARAM a,LPARAM b){
 try{
  auto r=reinterpret_cast<Report*>(GetWindowLongPtrW(w,DWLP_USER));
  if(msg==WM_INITDIALOG){
   SetWindowLongPtrW(w,DWLP_USER,b);r=reinterpret_cast<Report*>(b);
   appearance::dialog(w);
   if(r->duplicates)SetWindowTextW(w,tr(L"重复文件  -  panZip"));
   auto list=GetDlgItem(w,Rows);appearance::listColors(list);
   ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
   int i=0;
   for(auto name:{r->duplicates?tr(L"相同内容"):tr(L"空间占比"),tr(L"包内路径"),tr(L"原始大小"),r->duplicates?tr(L"提取建议"):tr(L"文件数")}){
    LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_FMT;c.pszText=const_cast<LPWSTR>(name);
    c.fmt=i>1?LVCFMT_RIGHT:LVCFMT_LEFT;c.cx=px(90);ListView_InsertColumn(list,i,&c);i++;
   }
   populate(w,*r);SendMessageW(w,WM_SIZE,0,0);return TRUE;
  }
  if(!r)return FALSE;
  auto list=GetDlgItem(w,Rows);
  if(msg==WM_GETMINMAXINFO){((MINMAXINFO*)b)->ptMinTrackSize={px(540),px(320)};return TRUE;}
  if(msg==WM_SIZE){
   RECT rc{};GetClientRect(w,&rc);
   auto d=[&](int x){return appearance::scale(w,x);};
   auto width=rc.right-2*d(14),bottom=rc.bottom-d(44);
   MoveWindow(GetDlgItem(w,Summary),d(14),d(14),width,d(24),TRUE);
   MoveWindow(list,d(14),d(44),width,bottom-d(56),TRUE);
   MoveWindow(GetDlgItem(w,Action),d(14),bottom,d(164),d(30),TRUE);
   MoveWindow(GetDlgItem(w,IDOK),rc.right-d(190),bottom,d(84),d(30),TRUE);
   MoveWindow(GetDlgItem(w,IDCANCEL),rc.right-d(98),bottom,d(84),d(30),TRUE);
   ListView_SetColumnWidth(list,0,d(88));ListView_SetColumnWidth(list,1,max<long>(d(100),width-d(312)));
   ListView_SetColumnWidth(list,2,d(110));ListView_SetColumnWidth(list,3,d(84));return TRUE;
  }
  if(msg==WM_NOTIFY&&((NMHDR*)b)->hwndFrom==list){
   auto h=(NMHDR*)b;
   if(h->code==NM_DBLCLK){SendMessageW(w,WM_COMMAND,IDOK,0);return TRUE;}
   if(h->code==LVN_GETDISPINFOW){
    auto& item=((NMLVDISPINFOW*)b)->item;
    if(!(item.mask&LVIF_TEXT)||size_t(item.iItem)>=r->view().size())return FALSE;
    auto& row=r->view()[item.iItem];auto& entry=r->archive->files.at(row.id);S value;
    switch(item.iSubItem){
     case 0:if(r->duplicates)value=tr(L"第 ")+to_wstring(row.group)+tr(L" 组");
      else{wchar_t label[24];swprintf(label,size(label),L"%.1f%%",r->total?100.*row.bytes/r->total:0);value=label;}break;
     case 1:value=row.prefix?nameSafety::visible(entry.name.substr(0,row.prefix)+L"\\"):
        nameSafety::rowLabel(entry.name,false,row.id,entry.nameClash,true);break;
     case 2:value=sizeText(row.bytes);break;
     case 3:value=r->duplicates?(item.iItem==0||r->rows[item.iItem-1].group!=row.group?tr(L"保留"):tr(L"跳过")):to_wstring(row.count);break;
    }
    lstrcpynW(item.pszText,value.c_str(),item.cchTextMax);return TRUE;
   }
  }
  if(msg==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
  if(msg==WM_COMMAND){
   int id=LOWORD(a);
   if(id==Action&&!r->duplicates){r->all=!r->all;populate(w,*r);return TRUE;}
   if(id==IDOK){
    int i=ListView_GetNextItem(list,-1,LVNI_SELECTED);
    if(i>=0)EndDialog(w,100+i);
   }else if(id==Action||id==IDCANCEL)EndDialog(w,id);
   return TRUE;
  }
 }catch(...){EndDialog(w,IDCANCEL);warning(failure());}
 return FALSE;
}
inline void show(Report& report){
 auto result=DialogBoxParamW(appInst,MAKEINTRESOURCEW(159),win,dialog,(LPARAM)&report);
 check(result!=-1,tr(L"无法打开分析窗口。"));
 if(current!=report.archive||busy)return;
 if(result>=100){
  auto& row=report.view().at(result-100);
  auto& name=current->files.at(row.id).name;
  if(row.prefix)navigation::enter(name.substr(0,row.prefix)+L"\\",-1);
  else{
   navigation::remember(field(query));
   auto pos=name.rfind(L'\\');navigation::show({name.substr(0,pos==S::npos?0:pos+1),pos!=S::npos,row.id,0});
  }
 }else if(result==Action&&!report.keep.empty()){
  // 直接传已核对的文件序号，避免为大量副本反复刷新主列表的选择状态。
  extractEntries(CHOSEN,std::move(report.keep));
 }
}
}
