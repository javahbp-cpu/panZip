#pragma once
#include "preset_dialog.hpp"
namespace menuEditor {
enum {Rows=1500,Up,Down,Reset,Add,Edit,Remove};
struct Dialog{
 int px(int n)const{return appearance::scale(w,n);}
 HWND w=nullptr,list=nullptr;
 menu::Order order=menu::defaults();
 menu::Presets presets;
 menu::Layout rows{order,presets};
 int selected(){return ListView_GetNextItem(list,-1,LVNI_SELECTED);}
 int custom(int i)const{return i<0||i>=rows.size?-1:int(rows.entries[i]&~menu::hidden)-menu::Count;}
 void state(){
  int i=selected();
  EnableWindow(GetDlgItem(w,Up),i>0);
  EnableWindow(GetDlgItem(w,Down),i>=0&&i+1<rows.size);
  EnableWindow(GetDlgItem(w,Add),presets.count<menu::limit);
  for(int id:{Edit,Remove})EnableWindow(GetDlgItem(w,id),custom(i)>=0);
 }
 void read(int from=-1,int to=-1){
  for(int i=0;i<rows.size;i++)
   rows.entries[i]=BYTE(menu::actionOf(rows.entries[i]))|(ListView_GetCheckState(list,i)?0:menu::hidden);
  if(from>=0)swap(rows.entries[from],rows.entries[to]);
  int fixed=0;
  for(int i=0;i<rows.size;i++){
   int slot=custom(i);
   if(slot>=0)presets.data[slot].position=BYTE(i)|(rows.entries[i]&menu::hidden);
   else order[fixed++]=rows.entries[i];
  }
 }
 void render(int focus){
  rows=menu::Layout(order,presets);
  SendMessageW(list,WM_SETREDRAW,FALSE,0);ListView_DeleteAllItems(list);
  for(int i=0;i<rows.size;i++){
   LVITEMW item{};item.iItem=i;item.mask=LVIF_TEXT;
   int slot=custom(i);
   item.pszText=slot>=0?presets.data[slot].title:(LPWSTR)menu::title(menu::actionOf(rows.entries[i]));
   ListView_InsertItem(list,&item);ListView_SetCheckState(list,i,!(rows.entries[i]&menu::hidden));
  }
  ListView_SetItemState(list,focus,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
  SendMessageW(list,WM_SETREDRAW,TRUE,0);ListView_EnsureVisible(list,focus,FALSE);InvalidateRect(list,nullptr,TRUE);state();
 }
 void init(HWND dialog){
  w=dialog;list=GetDlgItem(w,Rows);order=menu::readOrder();menu::readPresets(presets);
  appearance::listColors(list);
  ListView_SetExtendedListViewStyle(list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_CHECKBOXES);
  ListView_SetImageList(list,ImageList_Create(px(2),px(28),ILC_COLOR32,1,1),LVSIL_SMALL);
  RECT rc;GetClientRect(list,&rc);
  LVCOLUMNW col{};col.mask=LVCF_WIDTH;col.cx=rc.right-appearance::scrollWidth(appearance::dpiFor(w,dpi))-px(4);
  ListView_InsertColumn(list,0,&col);render(0);
 }
 void insert(menu::Preset item){
  check(presets.count<menu::limit,tr(L"最多保存 8 项快捷操作。"));
  int pos=0;
  while(pos<rows.size&&menu::actionOf(rows.entries[pos])!=menu::Customize)++pos;
  for(DWORD j=0;j<presets.count;j++)if((presets.data[j].position&~menu::hidden)>=pos)++presets.data[j].position;
  item.position=BYTE(pos);presets.data[presets.count++]=item;render(pos);
 }
 void remove(int pos){
  auto slot=custom(pos);if(slot<0)return;
  for(DWORD j=slot;j+1<presets.count;j++)presets.data[j]=presets.data[j+1];
  presets.data[--presets.count]={};
  for(DWORD j=0;j<presets.count;j++)if((presets.data[j].position&~menu::hidden)>pos)--presets.data[j].position;
  render(min(pos,rows.size-2));
 }
 void command(int id){
  if(id==IDCANCEL){EndDialog(w,0);return;}
  if(id==Reset){
   if(presets.count&&MessageBoxW(w,tr(L"恢复默认顺序并移除所有快捷操作？保存后生效。"),tr(L"恢复默认"),MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
   order=menu::defaults();presets={};render(0);return;
  }
  if(id==Add||id==Edit||id==Remove){
   read();int pos=selected(),slot=custom(pos);
   if((id!=Add&&slot<0)||(id==Add&&presets.count>=menu::limit))return;
   if(id==Remove){remove(pos);return;}
   PresetDialog dialog{presets,id==Add?presets.count:DWORD(slot)};
   if(id==Edit)dialog.choice=presets.data[slot];
   auto rc=DialogBoxParamW(appInst,MAKEINTRESOURCEW(150),w,presetProc,(LPARAM)&dialog);
   check(rc!=-1,tr(L"无法打开快捷操作设置。"));
   if(rc==IDOK){
    if(id==Add)insert(dialog.choice);
    else{presets.data[slot]=dialog.choice;render(pos);}
   }
   return;
  }
  if(id==Up||id==Down){
   int i=selected(),j=i+(id==Up?-1:1);
   if(i<0||j<0||j>=rows.size)return;
   read(i,j);render(j);
  }
  if(id==IDOK){
   read();
   check(menu::valid(order),tr(L"请至少保留一项内置命令。"));
   auto old=menu::readOrder();
   check(menu::writeOrder(order),tr(L"无法保存右键菜单设置。"));
   if(!menu::writePresets(presets)){menu::writeOrder(old);throw S(tr(L"无法保存快捷操作。"));}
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
  if(m==WM_NOTIFY&&((NMHDR*)b)->code==NM_DBLCLK){d->command(Edit);return TRUE;}
  if(m==WM_COMMAND&&HIWORD(a)==BN_CLICKED){d->command(LOWORD(a));return TRUE;}
 }catch(...){warning(failure(),w);}
 return FALSE;
}
inline void show(){
 Dialog dialog;
 check(DialogBoxParamW(appInst,MAKEINTRESOURCEW(108),win,dialogProc,(LPARAM)&dialog)!=-1,tr(L"无法打开菜单设置。"));
}
} // namespace menuEditor
