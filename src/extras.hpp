#pragma once
#include "appearance.hpp"
#include "name_safety.hpp"
#include <wincred.h>
#include <shlwapi.h>
#include <versionhelpers.h>
#include "after_extract.hpp"
HWND win,listBox,query,progress;
HINSTANCE appInst;
S field(HWND w){int n=GetWindowTextLengthW(w);S s(n+1,0);GetWindowTextW(w,s.data(),n+1);s.resize(n);return s;}
void warning(S s,HWND w=nullptr){MessageBoxW(w?w:win,s.c_str(),L"panZip",MB_OK|MB_ICONWARNING);}
P pickFolder(S title,P initial={},HWND owner=win,const S& summary={},const P& alternate={},afterExtract::Options* after=nullptr){
 initial=uiPath::initialFolder(initial);
 IFileOpenDialog* dialog=nullptr;P path;
 if(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))){
  dialog->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);dialog->SetTitle(title.c_str());
  IFileDialogCustomize* custom=nullptr;
  if(!summary.empty()&&SUCCEEDED(dialog->QueryInterface(IID_PPV_ARGS(&custom)))){
   custom->AddText(1700,summary.c_str());
   if(!alternate.empty())custom->AddText(1701,(tr(L"选 ")+alternate.root_name().wstring().substr(0,1)+tr(L" 盘上的文件夹，可减少系统盘写入。")).c_str());
   if(after)after->setup(custom);
  }
  IShellItem* item=nullptr;
  if(!alternate.empty()&&uiPath::local(alternate)&&SUCCEEDED(SHCreateItemFromParsingName(alternate.c_str(),nullptr,IID_PPV_ARGS(&item)))){
   dialog->AddPlace(item,FDAP_TOP);item->Release();
  }
  if(!initial.empty()&&SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(),nullptr,IID_PPV_ARGS(&item)))){dialog->SetFolder(item);item->Release();}
  if(SUCCEEDED(dialog->Show(owner))&&SUCCEEDED(dialog->GetResult(&item))){
   PWSTR p=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&p))){path=p;CoTaskMemFree(p);}item->Release();
  }
  if(custom){if(after&&!path.empty())after->read(custom);custom->Release();}
  dialog->Release();
 }
 return path;
}
vector<P> choose(bool archives,bool multi,HWND owner=win,LPCWSTR title=nullptr){
 vector<wchar_t> buf(65536);OPENFILENAMEW of{sizeof(of)};of.hwndOwner=owner;of.lpstrFile=buf.data();of.nMaxFile=DWORD(buf.size());
 S filter;
 auto add=[&](LPCWSTR label,LPCWSTR pattern){filter+=label;filter+=L'\0';filter+=pattern;filter+=L'\0';};
 if(archives)add(tr(L"压缩文件"),L"*.zip;*.7z;*.rar;*.tar;*.gz;*.tgz;*.bz2;*.xz;*.iso;*.jar;*.cab;*.wim;*.001;*.zip.???;*.7z.???;*.apk;*.zipx;*.zst;*.lzma;*.xpi;*.msi;*.deb;*.rpm;*.txz;*.tbz;*.tbz2;*.tlz;*.lzma;*.arj;*.lzh;*.lha;*.exe;*.dmg;*.cpio;*.vhd;*.vhdx;*.vmdk;*.img;*.udf;*.chm;*.z;*.xar;*.zstd;*.br;*.asar;*.lz4;*.uu;*.uue;*.xxe");
 add(tr(L"所有文件"),L"*.*");of.lpstrFilter=filter.c_str();
 of.lpstrTitle=title?title:archives?tr(L"打开压缩包"):tr(L"选择要压缩的文件");
 of.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|(multi?OFN_ALLOWMULTISELECT:0);
 vector<P> v;
 if(GetOpenFileNameW(&of)){
  P first=buf.data();auto p=buf.data()+wcslen(buf.data())+1;
  if(!multi||!*p)v.push_back(first);else for(;*p;p+=wcslen(p)+1)v.push_back(first/p);
 }
 return v;
}
struct SaveFormat{const wchar_t* label;const wchar_t* suffix;};
const vector<SaveFormat>& saveFormats(bool secure){
 static const vector<SaveFormat> encrypted={{L"ZIP · AES-256",L".zip"},{L"7Z · 加密文件名",L".7z"}};
 static const vector<SaveFormat> normal={
  {L"ZIP 文件",L".zip"},{L"7Z 文件",L".7z"},{L"ZIPX (LZMA)",L".zipx"},{L"TAR 文件",L".tar"},
  {L"TAR.GZ 文件",L".tar.gz"},{L"TAR.BZ2 文件",L".tar.bz2"},{L"TAR.XZ 文件",L".tar.xz"},
  {L"TGZ 文件",L".tgz"},{L"TBZ2 文件",L".tbz2"},{L"TXZ 文件",L".txz"},
  {L"GZip 单文件",L".gz"},{L"BZip2 单文件",L".bz2"},{L"XZ 单文件",L".xz"},
  {L"ISO 光盘镜像",L".iso"},{L"自解压程序",L".exe"},{L"LZH 文件 (LH7)",L".lzh"}
 };
 return secure?encrypted:normal;
}
P saveName(P path,const vector<SaveFormat>& formats,DWORD index,bool typed=true){
 auto chosen=formats.at(index-1).suffix;
 S suffix=lower(archiveSuffix(path));
 bool known=any_of(formats.begin(),formats.end(),[&](auto& f){return suffix==f.suffix;});
 // 默认类型下允许直接键入完整后缀，切换类型时只替换已识别的格式。
 if(known&&typed&&index==1)return path;
 auto name=path.filename().wstring();
 if(known)name.resize(name.size()-suffix.size());
 if(lower(name).ends_with(L".tar")&&wstring_view(chosen).starts_with(L".tar."))name.resize(name.size()-4);
 return path.parent_path()/(name+chosen);
}
#include "password_tools.hpp"
const S vaultPrefix=L"FengZip/v1/";
namespace savedPassword {
// 优先使用明确关联的候选。未关联时按完整文件名、去后缀名称依次匹配。
struct Match{
 S file,stem;
 int index=-1,bound=-1;
 int result()const{return bound==-1?index:bound;}
 void linked(wstring_view id,wstring_view comment,int position){
  if(position>=0&&!id.empty()&&id==comment)bound=bound==-1?position:CB_ERRSPACE;
 }
 explicit Match(const P& archive):file(archive.filename().native()){
  if(file.empty())return;
  auto part=menu::part(file);
  if(part.number){
   stem=part.prefix.substr(0,part.prefix.size()-(part.tail.empty()?1:5));
   if(part.tail.empty())stem=P(stem).stem().native();
  }else stem=file.substr(0,file.size()-archiveSuffix(file).size());
 }
 void consider(wstring_view name,int position){
  if(position<0||name.empty())return;
  if(name==file||(index<0&&name==stem))index=position;
 }
};
inline void wipe(CREDENTIALW* record){
 if(record&&record->CredentialBlob&&record->CredentialBlobSize)
  SecureZeroMemory(record->CredentialBlob,record->CredentialBlobSize);
}
inline bool decode(const CREDENTIALW& record,Secret& value){
 auto bytes=record.CredentialBlobSize;
 if(record.Type!=CRED_TYPE_GENERIC||!record.CredentialBlob||!bytes||
    bytes%sizeof(wchar_t)||bytes>512*sizeof(wchar_t))return false;
 value.value.resize(bytes/sizeof(wchar_t));
 memcpy(value.value.data(),record.CredentialBlob,bytes);
 return value.value.find(L'\0')==S::npos;
}
inline bool selected(HWND box,int index,Secret& value){
 wchar_t name[256]{};
 auto length=SendMessageW(box,CB_GETLBTEXTLEN,index,0);
 if(length<=0||length>=int(size(name))||SendMessageW(box,CB_GETLBTEXT,index,(LPARAM)name)!=length)return false;
 auto target=vaultPrefix+name;
 PCREDENTIALW record=nullptr;
 if(!CredReadW(target.c_str(),CRED_TYPE_GENERIC,0,&record))return false;
 auto release=[](PCREDENTIALW r){wipe(r);CredFree(r);};
 unique_ptr<CREDENTIALW,decltype(release)> guard(record,release);
 return record->TargetName&&target==record->TargetName&&decode(*record,value);
}
inline void read(HWND edit,Secret& value){
 value.value.resize(GetWindowTextLengthW(edit)+1);
 int length=GetWindowTextW(edit,value.value.data(),int(value.value.size()));
 value.value.resize(length);
}
inline void clear(HWND edit){
 SetWindowTextW(edit,L"");
 SendMessageW(edit,EM_EMPTYUNDOBUFFER,0,0);
}
}
constexpr LPARAM unlockItem=0x5032;
int fillCredentials(HWND box,const P& archive={},bool unlocked=false){
 if(!unlocked&&vaultConsent::enabled()){
  auto i=SendMessageW(box,CB_ADDSTRING,0,(LPARAM)L"Windows Hello…");
  if(i>=0)SendMessageW(box,CB_SETITEMDATA,i,unlockItem);
  return -1;
 }
 optional<S> id;
 savedPassword::Match match(archive);
 DWORD count=0;PCREDENTIALW* records=nullptr;
 if(CredEnumerateW((vaultPrefix+L"*").c_str(),0,&count,&records)){
  for(DWORD i=0;i<count;i++){
   auto r=records[i];
   savedPassword::wipe(r);
   if(r->Type!=CRED_TYPE_GENERIC||!r->TargetName||!wstring_view(r->TargetName).starts_with(vaultPrefix))continue;
   auto name=r->TargetName+vaultPrefix.size();
   int position=int(SendMessageW(box,CB_ADDSTRING,0,(LPARAM)name));
   if(r->Comment&&wstring_view(r->Comment).starts_with(passwordTools::prefix)){
    if(!id)id=passwordTools::fingerprint(archive);
    match.linked(*id,r->Comment,position);
   }else match.consider(name,position);
  }
  CredFree(records);
 }
 return match.result();
}
bool passwordControl(HWND w,WPARAM a,bool creating,const P& file={}){
 int id=LOWORD(a);auto box=GetDlgItem(w,1100);
 if(id==1100&&(HIWORD(a)==CBN_SELCHANGE||HIWORD(a)==CBN_SELENDOK)){
  int sel=int(SendMessageW(box,CB_GETCURSEL,0,0));
  if(sel<0)return TRUE;
  if(SendMessageW(box,CB_GETITEMDATA,sel,0)==unlockItem){
   if(HIWORD(a)!=CBN_SELENDOK)return TRUE;
   SendMessageW(box,CB_SETCURSEL,-1,0);
   if(!vaultConsent::verify(w))return TRUE;
   SendMessageW(box,CB_RESETCONTENT,0,0);
   sel=fillCredentials(box,file,true);
   if(sel<0){PostMessageW(box,CB_SHOWDROPDOWN,TRUE,0);return TRUE;}
  }else if(HIWORD(a)==CBN_SELENDOK)return TRUE;
  Secret value;
  bool ok=savedPassword::selected(box,sel,value);
  SetDlgItemTextW(w,1101,ok?value.value.c_str():L"");
  if(creating)SetDlgItemTextW(w,1103,ok?value.value.c_str():L"");
  SendMessageW(box,CB_SETCURSEL,ok?sel:-1,0);
  return TRUE;
 }
 if(id==1104){for(int i:{1101,1103}){SendDlgItemMessageW(w,i,EM_SETPASSWORDCHAR,IsDlgButtonChecked(w,id)?0:0x25cf,0);InvalidateRect(GetDlgItem(w,i),nullptr,TRUE);}return TRUE;}
 return false;
}
struct PasswordPrompt {bool creating;Key result;P archive;BatchPasswords* batch;};
INT_PTR CALLBACK passwordDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 auto ctx=(PasswordPrompt*)GetWindowLongPtrW(w,GWLP_USERDATA);HWND box=GetDlgItem(w,1100);
 if(m==WM_INITDIALOG){appearance::dialog(w);
  ctx=(PasswordPrompt*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);
  if(ctx->batch&&!ctx->creating)ShowWindow(GetDlgItem(w,1106),SW_SHOW);
  if(ctx->creating)SetWindowTextW(w,tr(L"加密压缩 · AES-256"));
  else{ShowWindow(GetDlgItem(w,1102),SW_HIDE);ShowWindow(GetDlgItem(w,1103),SW_HIDE);}
  SendDlgItemMessageW(w,1101,EM_SETLIMITTEXT,512,0);SendDlgItemMessageW(w,1103,EM_SETLIMITTEXT,512,0);
  if(!ctx->creating&&!ctx->archive.empty()){
   auto title=field(w)+L"  -  "+nameSafety::visible(ctx->archive.filename().native());
   SetWindowTextW(w,title.c_str());
  }
  int match=fillCredentials(box,ctx->creating?P{}:ctx->archive);
  // 复用手动选择流程，只读唯一命中的凭据，仍需用户点击确定。
  if(match>=0){
   SendMessageW(box,CB_SETCURSEL,match,0);
   passwordControl(w,MAKEWPARAM(1100,CBN_SELCHANGE),false);
   SendDlgItemMessageW(w,1101,EM_SETSEL,0,-1);
  }
  SetFocus(GetDlgItem(w,1101));return FALSE;
 }
 if(m==WM_DESTROY){
  for(int id:{1101,1103})savedPassword::clear(GetDlgItem(w,id));
  return FALSE;
 }
 if(m==WM_CLOSE){EndDialog(w,0);return TRUE;}
 if(m!=WM_COMMAND||!ctx)return FALSE;
 int id=LOWORD(a);
 if(id==IDCANCEL){EndDialog(w,0);return TRUE;}
 if(id==1101&&HIWORD(a)==EN_CHANGE)SendMessageW(box,CB_SETCURSEL,-1,0);
 if(passwordControl(w,a,ctx->creating,ctx->archive))return TRUE;
 if(id==IDOK){
  auto value=make_shared<Secret>();savedPassword::read(GetDlgItem(w,1101),*value);
  Secret repeat;if(ctx->creating)savedPassword::read(GetDlgItem(w,1103),repeat);
  if(value->value.empty()||(ctx->creating&&value->value!=repeat.value)){warning(tr(L"请输入密码，并确认两次输入一致。"),w);return TRUE;}
  if(ctx->batch)ctx->batch->share=IsDlgButtonChecked(w,1106)==BST_CHECKED;
  ctx->result=value;EndDialog(w,1);return TRUE;
 }
 return FALSE;
}
Key askKey(bool creating=false,const P& archive={},BatchPasswords* batch=nullptr){
 PasswordPrompt ctx{creating,{},archive,batch};DialogBoxParamW(appInst,MAKEINTRESOURCEW(103),GetLastActivePopup(win),passwordDlg,(LPARAM)&ctx);
 return ctx.result;
}
INT_PTR CALLBACK renameDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 if(m==WM_INITDIALOG){appearance::dialog(w);
  SetWindowLongPtrW(w,GWLP_USERDATA,b);SetDlgItemTextW(w,1105,((S*)b)->c_str());
  SendDlgItemMessageW(w,1105,EM_SETLIMITTEXT,255,0);return TRUE;
 }
 if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(a)==IDCANCEL)){EndDialog(w,0);return TRUE;}
 if(m==WM_COMMAND&&LOWORD(a)==IDOK){
  S name=field(GetDlgItem(w,1105));if(!safePath(name)||name.find(L'\\')!=S::npos){warning(tr(L"请输入有效的文件名。"),w);return TRUE;}
  *(S*)GetWindowLongPtrW(w,GWLP_USERDATA)=name;EndDialog(w,1);return TRUE;
 }
 return FALSE;
}
INT_PTR CALLBACK vaultDlg(HWND w,UINT m,WPARAM a,LPARAM){
 auto combo=GetDlgItem(w,1002),pass=GetDlgItem(w,1003);
 if(m==WM_INITDIALOG){appearance::dialog(w);
  SendMessageW(pass,EM_SETLIMITTEXT,512,0);SendMessageW(combo,CB_LIMITTEXT,100,0);
  CheckDlgButton(w,1008,vaultConsent::enabled()?BST_CHECKED:BST_UNCHECKED);
  fillCredentials(combo,{},true);
  return TRUE;
 }
 if(m==WM_DESTROY){savedPassword::clear(pass);return FALSE;}
 if(m==WM_CLOSE){EndDialog(w,0);return TRUE;}
 if(m!=WM_COMMAND)return FALSE;
 int id=LOWORD(a);
 if(id==IDCANCEL){EndDialog(w,0);return TRUE;}
 if(id==1004){SendMessageW(pass,EM_SETPASSWORDCHAR,IsDlgButtonChecked(w,id)?0:0x25cf,0);InvalidateRect(pass,nullptr,TRUE);return TRUE;}
 if(id==1002&&HIWORD(a)==CBN_EDITCHANGE){SetWindowTextW(pass,L"");return FALSE;}
 if(id==1002&&HIWORD(a)==CBN_SELCHANGE){
  int k=int(SendMessageW(combo,CB_GETCURSEL,0,0));Secret value;
  SetWindowTextW(pass,k>=0&&savedPassword::selected(combo,k,value)?value.value.c_str():L"");
  return TRUE;
 }
 if(id==1008){
  if(!vaultConsent::change(w,IsDlgButtonChecked(w,id)==BST_CHECKED))
   CheckDlgButton(w,id,vaultConsent::enabled()?BST_CHECKED:BST_UNCHECKED);
  return TRUE;
 }
 if(id<1005||(id>1007&&id!=1009))return FALSE;
 S name=field(combo),key=vaultPrefix+name;
 if(id!=1007&&name.empty()){warning(tr(L"请输入名称。"),w);return TRUE;}
 auto found=SendMessageW(combo,CB_FINDSTRINGEXACT,-1,(LPARAM)name.c_str());
 if(id==1009){
  if(found==CB_ERR){warning(tr(L"请先选择已保存的密码。"),w);return TRUE;}
  auto files=choose(true,false,w);if(files.empty())return TRUE;
  if(passwordTools::bind(key,passwordTools::fingerprint(files.front())))SetWindowTextW(w,tr(L"密码管理 · 已关联"));
  else warning(tr(L"关联失败，请选择本机压缩包。"),w);
  return TRUE;
 }
 if(id==1005){
  if(found!=CB_ERR&&MessageBoxW(w,tr(L"从本机删除这条密码？"),tr(L"密码管理"),MB_YESNO|MB_DEFBUTTON2)==IDYES){
   if(CredDeleteW(key.c_str(),CRED_TYPE_GENERIC,0)){SendMessageW(combo,CB_DELETESTRING,found,0);SetWindowTextW(combo,L"");SetWindowTextW(pass,L"");}else warning(tr(L"删除失败。"),w);
  }
  return TRUE;
 }
 Secret secret;savedPassword::read(pass,secret);auto& pwd=secret.value;
 if(pwd.empty()){warning(tr(L"请先输入密码。"),w);return TRUE;}
 if(id==1006&&(found==CB_ERR||MessageBoxW(w,tr(L"更新同名密码？"),tr(L"密码管理"),MB_YESNO|MB_DEFBUTTON2)==IDYES)){
  CREDENTIALW c{};c.Type=CRED_TYPE_GENERIC;c.TargetName=key.data();c.CredentialBlobSize=DWORD(pwd.size()*2);c.CredentialBlob=(LPBYTE)pwd.data();c.Persist=CRED_PERSIST_LOCAL_MACHINE;
  S comment;PCREDENTIALW old=nullptr;
  if(found!=CB_ERR&&CredReadW(key.c_str(),CRED_TYPE_GENERIC,0,&old)){
   if(old->Comment){comment=old->Comment;c.Comment=comment.data();}
   savedPassword::wipe(old);CredFree(old);
  }
  if(CredWriteW(&c,0)){if(found==CB_ERR)SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)name.c_str());SetWindowTextW(w,tr(L"密码管理 · 已保存"));}
  else warning(tr(L"无法保存凭据。"),w);
 }
 if(id==1007){
  if(passwordTools::clipboard.copy(win,pwd))SetWindowTextW(w,tr(L"已复制密码，30 秒后清除"));
  else warning(tr(L"无法复制密码。"),w);
 }
 return TRUE;
}
template<class T> void wipePreview(T& data){
 if(!data.empty())SecureZeroMemory(data.data(),data.size()*sizeof(typename T::value_type));
}
struct Preview{bool sensitive=false;S title,text,entry;string data;double zoom=1.0;bool editing=false,lf=false,bom=false;IStream* stream=nullptr;unique_ptr<Gdiplus::Image> image;
 ULONG_PTR graphics=0;
 int index=-1,prevRow=-1,nextRow=-1;
 RECT frame{};
 bool unsaved=false;
 void edited(S value){
  // 写回成功前保留编辑框中的内容，编码后的数据不能直接用于恢复编辑框。
  text=std::move(value);unsaved=true;
  data=utf8(text);
  if(lf){
   size_t n=0;
   for(size_t i=0;i<data.size();++i){
    if(data[i]=='\r'&&i+1<data.size()&&data[i+1]=='\n')continue;
    data[n++]=data[i];
   }
   data.resize(n);
  }
  if(bom)data.insert(0,"\xEF\xBB\xBF");
 }
 ~Preview(){if(sensitive){wipePreview(text);wipePreview(data);}image.reset();if(stream)stream->Release();if(graphics)Gdiplus::GdiplusShutdown(graphics);}
};
inline bool textFile(const S& ext);
#include "preview_keys.hpp"
INT_PTR CALLBACK viewDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 auto p=(Preview*)GetWindowLongPtrW(w,GWLP_USERDATA);
 if(m==WM_INITDIALOG){appearance::dialog(w);
  p=(Preview*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);
  if(!p->editing&&p->index>=0){
   if(!IsRectEmpty(&p->frame)&&MonitorFromRect(&p->frame,MONITOR_DEFAULTTONULL))
    SetWindowPos(w,nullptr,p->frame.left,p->frame.top,p->frame.right-p->frame.left,p->frame.bottom-p->frame.top,SWP_NOACTIVATE|SWP_NOZORDER);
   if(p->prevRow>=0||p->nextRow>=0)p->title+=tr(L"    ← → 切换文件");
   SetWindowSubclass(w,previewKeys::keys,1,DWORD_PTR(p));
   SetWindowSubclass(GetDlgItem(w,1001),previewKeys::keys,1,DWORD_PTR(p));
  }
  SetWindowTextW(w,p->title.c_str());
  if(p->image){ShowWindow(GetDlgItem(w,1001),SW_HIDE);SetWindowTextW(w,(p->title+tr(L"    滚轮缩放  ·  单击复位  ·  右键旋转")).c_str());}
  else{
   auto edit=GetDlgItem(w,1001);SendMessageW(edit,EM_SETLIMITTEXT,4194304,0);
   if(p->editing){SendMessageW(edit,EM_SETREADONLY,FALSE,0);SetWindowTextW(w,tr(L"编辑文本 · 关闭窗口时可保存更改"));}
   SetDlgItemTextW(w,1001,p->text.c_str());SendMessageW(edit,EM_SETMODIFY,p->unsaved,0);
  }
  return TRUE;
 }
 if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(a)==IDCANCEL)){
  if(p&&p->editing&&SendDlgItemMessageW(w,1001,EM_GETMODIFY,0,0)){
   int choice=MessageBoxW(w,tr(L"将更改写回压缩包？将保留原包的 .bak 备份。"),tr(L"保存编辑"),MB_YESNOCANCEL|MB_ICONQUESTION);
   if(choice==IDCANCEL)return TRUE;
   if(choice==IDYES){
    p->edited(field(GetDlgItem(w,1001)));EndDialog(w,1);return TRUE;
   }
  }
  EndDialog(w,0);return TRUE;
 }
 if(p&&p->image&&(m==WM_MOUSEWHEEL||m==WM_LBUTTONDOWN||m==WM_RBUTTONDOWN)){
  if(m==WM_MOUSEWHEEL)p->zoom=clamp(p->zoom*(GET_WHEEL_DELTA_WPARAM(a)>0?1.2:1/1.2),0.1,12.);
  else if(m==WM_RBUTTONDOWN)p->image->RotateFlip(Gdiplus::Rotate90FlipNone);else p->zoom=1;
  InvalidateRect(w,nullptr,FALSE);return TRUE;
 }
 if(m==WM_SIZE){MoveWindow(GetDlgItem(w,1001),0,0,LOWORD(b),HIWORD(b),TRUE);InvalidateRect(w,nullptr,TRUE);}
 if(m==WM_PAINT&&p&&p->image){
  PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT rc;GetClientRect(w,&rc);
  {Gdiplus::Graphics g(dc);g.Clear(appearance::dark?Gdiplus::Color(30,32,36):Gdiplus::Color(245,248,250));int x=p->image->GetWidth(),y=p->image->GetHeight();
  double z=p->zoom*min(double(rc.right)/x,double(rc.bottom)/y);int dx=int(x*z),dy=int(y*z);
  g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
  g.DrawImage(p->image.get(),(rc.right-dx)/2,(rc.bottom-dy)/2,dx,dy);}
  EndPaint(w,&ps);return TRUE;
 }
 return FALSE;
}
inline bool textFile(const S& ext){
 static const set<S> texts={L".txt",L".log",L".ini",L".md",L".csv",L".json",L".xml",L".java",L".cpp",L".py",L".yaml",L".yml",L".js",L".html",L".srt",L".css",L".sql",L".properties"};
 return texts.contains(ext);
}
inline void appendPreviewLines(S& dest,wstring_view text){
 for(auto c:text){if(c==L'\n'&&!dest.ends_with(L"\r"))dest+=L'\r';dest+=c;}
}
#include "docx_preview.hpp"
void preview(const Archive& ar,const Entry& e,Preview& p){
 ArchiveLock source(ar);
 S ext=lower(P(e.name).extension().wstring());
 bool pic=thumbnailPixels::picture(e.name);
 bool docx=ext==L".docx";
 check(!e.dir&&(!e.enc||ar.key)&&(pic||docx||textFile(ext)),tr(L"请选择图片、文本或 DOCX 文件。加密内容请先输入密码。"));
 if(docx)check(!p.editing,tr(L"仅可编辑文本。"));
 check(e.size<=(pic?32ull:2ull)*1024*1024,tr(L"文件过大，请解压后查看。"));
 // 加密内容只在内存中预览，正常关闭、取消及解码异常时释放明文缓冲。
 p.sensitive=e.enc||bool(ar.key);
 Reply r{};
 struct ClearBytes{string& bytes;bool active;~ClearBytes(){if(active)wipePreview(bytes);}} cleanup{r.data,p.sensitive};
 if(ar.fast||ar.tar||ar.seven||ar.rar||(zipSelection::candidate(ar)&&zipSelection::readable(ar,e))){
  decodeJob::run(ar,{&e},{},true,nullptr,nullptr,{decodeJob::Mode::Preview,&r.data});
 }else if(ar.native){
  ifstream in(ar.src(),ios::binary);r.data.resize(e.size);
  check(bool(in.seekg(streamoff(e.offset)).read(r.data.data(),e.size)),tr(L"预览读取失败。"));
 }else{
  zipSelection::checkNames(ar,{&e});
  auto args=memberArgs(ar.src(),e);
  if(ar.cp)args.insert(args.begin()+1,codePage(ar.cp));
  r=engine(args,false,{},e.size+1,ar.key);
 }
 check(!r.code&&r.data.size()==e.size,tr(L"预览读取失败。"));
 p.title=tr(L"预览 · ")+nameSafety::label(e.name,false,true);
 if(docx){
  docxPreview::read(r.data,p.text);
  p.title+=tr(L"    仅显示正文");return;
 }
 if(pic){
  check(!p.editing,tr(L"仅可编辑文本。"));p.stream=SHCreateMemStream((BYTE*)r.data.data(),(UINT)r.data.size());check(p.stream,tr(L"图像加载失败"));
  Gdiplus::GdiplusStartupInput input;
  check(Gdiplus::GdiplusStartup(&p.graphics,&input,nullptr)==Gdiplus::Ok,tr(L"无法初始化图像预览。"));
  p.image.reset(Gdiplus::Image::FromStream(p.stream));
  check(p.image!=nullptr,tr(L"图像加载失败。"));
  U pixels=U(p.image->GetWidth())*p.image->GetHeight();
  check(p.image->GetLastStatus()==Gdiplus::Ok&&pixels&&pixels<=64000000,tr(L"图像格式或尺寸不支持。"));
 }else{
  auto& data=r.data;p.entry=e.name;p.lf=data.find("\r\n")==string::npos;p.bom=data.starts_with("\xef\xbb\xbf");
  if(p.editing)check(data.empty()||(data.find('\0')==string::npos&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),nullptr,0)>0),tr(L"仅支持编辑 UTF-8 文本。"));
  auto text=decodeText(data);
  struct ClearText{S& text;bool active;~ClearText(){if(active)wipePreview(text);}} clear{text,p.sensitive};
  p.text.reserve(text.size()+count(text.begin(),text.end(),L'\n'));
  appendPreviewLines(p.text,text);
 }
}
void scan(P file){
 wchar_t pf[4096]{};auto n=GetEnvironmentVariableW(L"ProgramFiles",pf,4096);
 check(n&&n<std::size(pf),tr(L"无法定位 Microsoft Defender。"));
 P exe=P(pf)/L"Windows Defender"/L"MpCmdRun.exe";
 S cmd=quote(exe.wstring())+L" -Scan -ScanType 3 -DisableRemediation -File "+quote(file.wstring());
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 check(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi),tr(L"未找到可用的 Microsoft Defender。"));
 Handle proc(pi.hProcess),th(pi.hThread);
 while(WaitForSingleObject(proc,150)==WAIT_TIMEOUT){if(cancelTask){TerminateProcess(proc,255);checkpoint();}}
 DWORD rc=1;GetExitCodeProcess(proc,&rc);check(!rc,tr(L"扫描发现风险或未能完成，请在 Windows 安全中心核实。返回码 ")+to_wstring(rc));
}
