#pragma once
namespace previewKeys {
inline bool plain(){
 return GetKeyState(VK_CONTROL)>=0&&GetKeyState(VK_SHIFT)>=0&&GetKeyState(VK_MENU)>=0;
}
inline bool allowed(const Archive& ar,const Entry& e){
 if(e.dir||e.link||(e.enc&&!ar.key)||e.size>(32u<<20))return false;
 if(thumbnailPixels::picture(e.name))return true;
 if(e.size>(2u<<20))return false;
 auto dot=e.name.rfind(L'.');
 if(dot==S::npos||e.name.size()-dot>11)return false;
 auto ext=lower(e.name.substr(dot));
 return ext==L".docx"||textFile(ext);
}
// 使用当前列表的行号，排序、筛选、重名文件都和用户看到的顺序一致。
inline int neighbor(const Archive& ar,const vector<int>& rows,int row,int step){
 for(int i=row+step;i>=0&&i<int(rows.size());i+=step){
  if(size_t(rows[i])<ar.files.size()&&allowed(ar,ar.files[rows[i]]))return i;
 }
 return -1;
}
inline LRESULT CALLBACK keys(HWND w,UINT msg,WPARAM key,LPARAM arg,UINT_PTR,DWORD_PTR context){
 auto& p=*reinterpret_cast<Preview*>(context);
 if(msg==WM_NCDESTROY)RemoveWindowSubclass(w,keys,1);
 if((key==VK_LEFT||key==VK_RIGHT||key==VK_SPACE)&&plain()){
  if(msg==WM_GETDLGCODE)return DefSubclassProc(w,msg,key,arg)|DLGC_WANTMESSAGE;
  if(msg==WM_KEYDOWN){
   if(!(arg&(1L<<30))){
    int row=key==VK_LEFT?p.prevRow:p.nextRow;
    if(key==VK_SPACE||row>=0){
     auto dlg=GetAncestor(w,GA_ROOT);
     GetWindowRect(dlg,&p.frame);
     EndDialog(dlg,key==VK_SPACE?0:key==VK_LEFT?2:3);
    }
   }
   return 0;
  }
 }
 return DefSubclassProc(w,msg,key,arg);
}
}
