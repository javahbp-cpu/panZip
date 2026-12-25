#pragma once
namespace menuEditor {
enum {Rows=1500,Up,Down,Reset};
struct Dialog{
 int px(int n)const{return appearance::scale(w,n);}
 HWND w=nullptr,list=nullptr;
 menu::Order order;
 int selected(){return ListView_GetNextItem(list,-1,LVNI_SELECTED);}
 void state(){
  int i=selected();
  EnableWindow(GetDlgItem(w,Up),i>0);
  EnableWindow(GetDlgItem(w,Down),i>=0&&i+1<int(order.size()));
 }
 void read(){
  for(int i=0;i<int(order.size());i++)
   order[i]=BYTE(menu::actionOf(order[i]))|(ListView_GetCheckState(list,i)?0:menu::hidden);
 }
 void render(int focus){
  SendMessageW(list,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(list);
  for(int i=0;i<int(order.size());i++){
   LVITEMW item{};item.iItem=i;item.mask=LVIF_TEXT;
   item.pszText=(LPWSTR)menu::items[menu::actionOf(order[i])].title;
   ListView_InsertItem(list,&item);ListView_SetCheckState(list,i,!(order[i]&menu::hidden));
  }
  ListView_SetItemState(list,focus,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
  SendMessageW(list,WM_SETREDRAW,TRUE,0);ListView_EnsureVisible(list,focus,FALSE);InvalidateRect(list,nullptr,TRUE);state();
 }
 void init(HWND dialog){
  w=dialog;list=GetDlgItem(w,Rows);order=menu::readOrder();
  appearance::listColors(list);
  ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_CHECKBOXES);
  ListView_SetImageList(list,ImageList_Create(px(2),px(28),ILC_COLOR32,1,1),LVSIL_SMALL);
  RECT rc;GetClientRect(list,&rc);
  LVCOLUMNW col{};col.mask=LVCF_WIDTH;col.cx=rc.right-appearance::scrollWidth(appearance::dpiFor(w,dpi))-px(4);
  ListView_InsertColumn(list,0,&col);render(0);
 }
 void command(int id){
  if(id==IDCANCEL){EndDialog(w,0);return;}
  if(id==Reset){order=menu::defaults();render(0);return;}
  if(id==Up||id==Down){
   int i=selected(),j=i+(id==Up?-1:1);
   if(i<0||j<0||j>=int(order.size()))return;
   read();swap(order[i],order[j]);render(j);
  }
  if(id==IDOK){
   read();
   check(menu::valid(order),L"至少保留一项右键命令。");
   check(menu::writeOrder(order),L"无法保存右键菜单设置。");
   SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);EndDialog(w,IDOK);
  }
 }
};
inline INT_PTR CALLBACK dialogProc(HWND w,UINT m,WPARAM a,LPARAM b){
 auto d=(Dialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
 try{
  if(m==WM_INITDIALOG){appearance::dialog(w);d=(Dialog*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);d->init(w);return TRUE;}
  if(!d)return FALSE;
  if(m==WM_CLOSE){EndDialog(w,0);return TRUE;}
  if(m==WM_NOTIFY&&((NMHDR*)b)->code==LVN_ITEMCHANGED)d->state();
  if(m==WM_COMMAND&&HIWORD(a)==BN_CLICKED){d->command(LOWORD(a));return TRUE;}
 }catch(...){warning(failure(),w);}
 return FALSE;
}
inline void show(){
 Dialog dialog;
 check(DialogBoxParamW(appInst,MAKEINTRESOURCEW(108),win,dialogProc,(LPARAM)&dialog)!=-1,L"无法打开菜单设置。");
}
} // namespace menuEditor
