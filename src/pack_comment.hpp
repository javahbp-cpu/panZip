#pragma once
namespace packing {
// 仅用户主动打开注释窗口时读取。新建压缩包和右键快捷命令都不会自动带入历史注释。
struct CommentDialog{
 enum {Text=1430,Remember,Clear,Hint,Skip};
 static constexpr wchar_t name[]=L"ZipComment1";
 S value;
 bool edited=false;
 static void forget(){
  auto rc=RegDeleteKeyValueW(HKEY_CURRENT_USER,menu::settings,name);
  check(rc==ERROR_SUCCESS||rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND,tr(L"无法清除已记住的注释。"));
 }
 static void save(const S& text){
  auto data=localData::protect("PZC1"+zipWriter::commentBytes(text),true);
  check(RegSetKeyValueW(HKEY_CURRENT_USER,menu::settings,name,REG_BINARY,data.data(),DWORD(data.size()))==ERROR_SUCCESS,
        tr(L"无法记住注释。"));
 }
 static S load(){
  DWORD bytes=0;
  auto rc=RegGetValueW(HKEY_CURRENT_USER,menu::settings,name,RRF_RT_REG_BINARY,nullptr,nullptr,&bytes);
  if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND)return {};
  localData::valid(rc==ERROR_SUCCESS&&bytes>0&&bytes<=UINT16_MAX+4096);
  string blob(bytes,0);
  localData::valid(!RegGetValueW(HKEY_CURRENT_USER,menu::settings,name,RRF_RT_REG_BINARY,nullptr,blob.data(),&bytes));
  auto utf=localData::protect(string_view(blob).substr(0,bytes),false);
  localData::valid(utf.starts_with("PZC1"));
  auto result=zipDirectory::strictName(string_view(utf).substr(4),CP_UTF8);
  localData::valid(!result.empty()&&zipWriter::commentBytes(result)==string_view(utf).substr(4));
  return result;
 }
 static INT_PTR CALLBACK proc(HWND w,UINT msg,WPARAM a,LPARAM b){
  auto d=(CommentDialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
  try{
   if(msg==WM_INITDIALOG){
    appearance::dialog(w);d=(CommentDialog*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);
    SendDlgItemMessageW(w,Text,EM_SETLIMITTEXT,UINT16_MAX,0);
    S saved;
    try{saved=load();EnableWindow(GetDlgItem(w,Clear),!saved.empty());}
    catch(...){SetDlgItemTextW(w,Hint,tr(L"无法读取已记住的注释，请先清除记录。"));}
    auto& initial=d->edited?d->value:saved;
    SetDlgItemTextW(w,Text,initial.c_str());
    CheckDlgButton(w,Remember,!saved.empty()&&initial==saved?BST_CHECKED:BST_UNCHECKED);
    return TRUE;
   }
   if(!d)return FALSE;
   if(msg==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
   if(msg==WM_COMMAND)switch(LOWORD(a)){
    case IDCANCEL:EndDialog(w,IDCANCEL);return TRUE;
    case Skip:
     d->value.clear();d->edited=true;EndDialog(w,IDOK);return TRUE;
    case Clear:
     forget();CheckDlgButton(w,Remember,BST_UNCHECKED);
     EnableWindow(GetDlgItem(w,Clear),FALSE);
     SetDlgItemTextW(w,Hint,tr(L"已清除记录。本次仍可使用框内的注释。"));
     return TRUE;
    case IDOK:{
     auto text=field(GetDlgItem(w,Text));
     if(!text.empty()&&IsDlgButtonChecked(w,Remember)==BST_CHECKED)save(text);
     else{
      zipWriter::commentBytes(text);
      if(IsWindowEnabled(GetDlgItem(w,Clear)))forget();
     }
     d->value=std::move(text);d->edited=true;EndDialog(w,IDOK);return TRUE;
    }
   }
  }catch(...){warning(failure(),w);}
  return FALSE;
 }
};
} // namespace packing
