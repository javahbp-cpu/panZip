#pragma once
#include "appearance.hpp"
#include "name_safety.hpp"
#include <wincred.h>
#include <shlwapi.h>
HWND win,listBox,query,progress;
HINSTANCE appInst;
S field(HWND w){int n=GetWindowTextLengthW(w);S s(n+1,0);GetWindowTextW(w,s.data(),n+1);s.resize(n);return s;}
void warning(S s,HWND w=nullptr){MessageBoxW(w?w:win,s.c_str(),L"panZip",MB_OK|MB_ICONWARNING);}
P pickFolder(S title,P initial={},HWND owner=win,const S& summary={},const P& alternate={}){
 IFileOpenDialog* dialog=nullptr;P path;
 if(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))){
  dialog->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);dialog->SetTitle(title.c_str());
  IFileDialogCustomize* custom=nullptr;
  if(!summary.empty()&&SUCCEEDED(dialog->QueryInterface(IID_PPV_ARGS(&custom)))){
   custom->AddText(1700,summary.c_str());
   if(!alternate.empty())custom->AddText(1701,(L"选 "+alternate.root_name().wstring().substr(0,1)+L" 盘上的文件夹，可减少系统盘写入。").c_str());
   custom->Release();
  }
  IShellItem* item=nullptr;
  if(!alternate.empty()&&SUCCEEDED(SHCreateItemFromParsingName(alternate.c_str(),nullptr,IID_PPV_ARGS(&item)))){
   dialog->AddPlace(item,FDAP_TOP);item->Release();
  }
  if(!initial.empty()&&SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(),nullptr,IID_PPV_ARGS(&item)))){dialog->SetFolder(item);item->Release();}
  if(SUCCEEDED(dialog->Show(owner))&&SUCCEEDED(dialog->GetResult(&item))){
   PWSTR p=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&p))){path=p;CoTaskMemFree(p);}item->Release();
  }
  dialog->Release();
 }
 return path;
}
vector<P> choose(bool archives,bool multi,HWND owner=win){
 vector<wchar_t> buf(65536);OPENFILENAMEW of{sizeof(of)};of.hwndOwner=owner;of.lpstrFile=buf.data();of.nMaxFile=DWORD(buf.size());
 of.lpstrFilter=archives?L"压缩文件\0*.zip;*.7z;*.rar;*.tar;*.gz;*.tgz;*.bz2;*.xz;*.iso;*.jar;*.cab;*.wim;*.001;*.zip.???;*.7z.???;*.apk;*.zipx;*.zst;*.lzma;*.xpi;*.msi;*.deb;*.rpm;*.txz;*.tbz;*.tbz2;*.tlz;*.lzma;*.arj;*.lzh;*.lha;*.exe;*.dmg;*.cpio;*.vhd;*.vhdx;*.vmdk;*.img;*.udf;*.chm;*.z;*.xar;*.zstd;*.br;*.asar;*.lz4;*.uu;*.uue;*.xxe\0所有文件\0*.*\0":L"所有文件\0*.*\0";
 of.lpstrTitle=archives?L"打开压缩包":L"选择要压缩的文件";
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
const S vaultPrefix=L"FengZip/v1/";
void fillCredentials(HWND box){
  DWORD count=0;PCREDENTIALW* records=nullptr;
  if(CredEnumerateW((vaultPrefix+L"*").c_str(),0,&count,&records)){
   for(DWORD i=0;i<count;i++)SendMessageW(box,CB_ADDSTRING,0,(LPARAM)(records[i]->TargetName+vaultPrefix.size()));
   CredFree(records);
  }
}
bool passwordControl(HWND w,WPARAM a,bool creating){
 int id=LOWORD(a);auto box=GetDlgItem(w,1100);
 if(id==1100&&HIWORD(a)==CBN_SELCHANGE){
  auto sel=SendMessageW(box,CB_GETCURSEL,0,0);wchar_t n[256]{};
  if(sel>=0&&SendMessageW(box,CB_GETLBTEXTLEN,sel,0)<256){
   SendMessageW(box,CB_GETLBTEXT,sel,(LPARAM)n);PCREDENTIALW rec=nullptr;
   if(CredReadW((vaultPrefix+n).c_str(),CRED_TYPE_GENERIC,0,&rec)){
    Secret value;value.value.assign((wchar_t*)rec->CredentialBlob,rec->CredentialBlobSize/2);
    SetDlgItemTextW(w,1101,value.value.c_str());if(creating)SetDlgItemTextW(w,1103,value.value.c_str());CredFree(rec);
   }
  }return TRUE;
 }
 if(id==1104){for(int i:{1101,1103}){SendDlgItemMessageW(w,i,EM_SETPASSWORDCHAR,IsDlgButtonChecked(w,id)?0:0x25cf,0);InvalidateRect(GetDlgItem(w,i),nullptr,TRUE);}return TRUE;}
 return false;
}
struct PasswordPrompt {bool creating;Key result;};
INT_PTR CALLBACK passwordDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 auto ctx=(PasswordPrompt*)GetWindowLongPtrW(w,GWLP_USERDATA);HWND box=GetDlgItem(w,1100);
 if(m==WM_INITDIALOG){appearance::dialog(w);
  ctx=(PasswordPrompt*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);
  if(ctx->creating)SetWindowTextW(w,L"加密压缩 · AES-256");
  else{ShowWindow(GetDlgItem(w,1102),SW_HIDE);ShowWindow(GetDlgItem(w,1103),SW_HIDE);}
  SendDlgItemMessageW(w,1101,EM_SETLIMITTEXT,512,0);SendDlgItemMessageW(w,1103,EM_SETLIMITTEXT,512,0);
  fillCredentials(box);
  SetFocus(GetDlgItem(w,1101));return FALSE;
 }
 if(m==WM_CLOSE){EndDialog(w,0);return TRUE;}
 if(m!=WM_COMMAND||!ctx)return FALSE;
 int id=LOWORD(a);
 if(id==IDCANCEL){EndDialog(w,0);return TRUE;}
 if(passwordControl(w,a,ctx->creating))return TRUE;
 if(id==IDOK){
  auto value=make_shared<Secret>();value->value=field(GetDlgItem(w,1101));Secret repeat;repeat.value=field(GetDlgItem(w,1103));
  if(value->value.empty()||(ctx->creating&&value->value!=repeat.value)){warning(L"请输入密码，并确认两次输入一致。",w);return TRUE;}
  ctx->result=value;EndDialog(w,1);return TRUE;
 }
 return FALSE;
}
Key askKey(bool creating=false){
 PasswordPrompt ctx{creating,{}};DialogBoxParamW(appInst,MAKEINTRESOURCEW(103),GetLastActivePopup(win),passwordDlg,(LPARAM)&ctx);
 return ctx.result;
}
INT_PTR CALLBACK renameDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 if(m==WM_INITDIALOG){appearance::dialog(w);
  SetWindowLongPtrW(w,GWLP_USERDATA,b);SetDlgItemTextW(w,1105,((S*)b)->c_str());
  SendDlgItemMessageW(w,1105,EM_SETLIMITTEXT,255,0);return TRUE;
 }
 if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(a)==IDCANCEL)){EndDialog(w,0);return TRUE;}
 if(m==WM_COMMAND&&LOWORD(a)==IDOK){
  S name=field(GetDlgItem(w,1105));if(!safePath(name)||name.find(L'\\')!=S::npos){warning(L"请输入有效的文件名。",w);return TRUE;}
  *(S*)GetWindowLongPtrW(w,GWLP_USERDATA)=name;EndDialog(w,1);return TRUE;
 }
 return FALSE;
}
INT_PTR CALLBACK vaultDlg(HWND w,UINT m,WPARAM a,LPARAM){
 auto combo=GetDlgItem(w,1002),pass=GetDlgItem(w,1003);
 if(m==WM_INITDIALOG){appearance::dialog(w);
  SendMessageW(pass,EM_SETLIMITTEXT,512,0);SendMessageW(combo,CB_LIMITTEXT,100,0);
  DWORD count=0;PCREDENTIALW* records=nullptr;
  if(CredEnumerateW((vaultPrefix+L"*").c_str(),0,&count,&records)){
   for(DWORD i=0;i<count;i++)SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)(records[i]->TargetName+vaultPrefix.size()));
   CredFree(records);
  }
  return TRUE;
 }
 if(m==WM_CLOSE){EndDialog(w,0);return TRUE;}
 if(m!=WM_COMMAND)return FALSE;
 int id=LOWORD(a);
 if(id==IDCANCEL){EndDialog(w,0);return TRUE;}
 if(id==1004){SendMessageW(pass,EM_SETPASSWORDCHAR,IsDlgButtonChecked(w,id)?0:0x25cf,0);InvalidateRect(pass,nullptr,TRUE);return TRUE;}
 if(id==1002&&HIWORD(a)==CBN_EDITCHANGE){SetWindowTextW(pass,L"");return FALSE;}
 if(id==1002&&HIWORD(a)==CBN_SELCHANGE){
  int k=(int)SendMessageW(combo,CB_GETCURSEL,0,0);wchar_t n[256]={};
  if(k>=0&&SendMessageW(combo,CB_GETLBTEXTLEN,k,0)<256){
   SendMessageW(combo,CB_GETLBTEXT,k,(LPARAM)n);
   PCREDENTIALW c=nullptr;SetWindowTextW(pass,L"");
   if(CredReadW((vaultPrefix+n).c_str(),CRED_TYPE_GENERIC,0,&c)){
    S p((wchar_t*)c->CredentialBlob,c->CredentialBlobSize/2);SetWindowTextW(pass,p.c_str());SecureZeroMemory(p.data(),p.size()*2);CredFree(c);
   }
  }
  return TRUE;
 }
 if(id<1005||id>1007)return FALSE;
 S name=field(combo),key=vaultPrefix+name;
 if(id!=1007&&name.empty()){warning(L"请输入名称。",w);return TRUE;}
 auto found=SendMessageW(combo,CB_FINDSTRINGEXACT,-1,(LPARAM)name.c_str());
 if(id==1005){
  if(found!=CB_ERR&&MessageBoxW(w,L"从本机删除这条密码？",L"密码管理",MB_YESNO|MB_DEFBUTTON2)==IDYES){
   if(CredDeleteW(key.c_str(),CRED_TYPE_GENERIC,0)){SendMessageW(combo,CB_DELETESTRING,found,0);SetWindowTextW(combo,L"");SetWindowTextW(pass,L"");}else warning(L"删除失败。",w);
  }
  return TRUE;
 }
 S pwd=field(pass);if(pwd.empty()){warning(L"请先输入密码。",w);return TRUE;}
 if(id==1006&&(found==CB_ERR||MessageBoxW(w,L"更新同名密码？",L"密码管理",MB_YESNO|MB_DEFBUTTON2)==IDYES)){
  CREDENTIALW c{};c.Type=CRED_TYPE_GENERIC;c.TargetName=key.data();c.CredentialBlobSize=DWORD(pwd.size()*2);c.CredentialBlob=(LPBYTE)pwd.data();c.Persist=CRED_PERSIST_LOCAL_MACHINE;
  if(CredWriteW(&c,0)){if(found==CB_ERR)SendMessageW(combo,CB_ADDSTRING,0,(LPARAM)name.c_str());SetWindowTextW(w,L"密码管理 · 已保存");}
  else warning(L"无法保存凭据。",w);
 }
 if(id==1007&&OpenClipboard(w)){
  size_t len=(pwd.size()+1)*2;HGLOBAL h=GlobalAlloc(GMEM_MOVEABLE,len);void* dst=h?GlobalLock(h):nullptr;
  if(dst){memcpy(dst,pwd.c_str(),len);GlobalUnlock(h);EmptyClipboard();
   auto block=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DWORD));if(block&&!SetClipboardData(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"),block))GlobalFree(block);
   if(SetClipboardData(CF_UNICODETEXT,h))SetWindowTextW(w,L"密码管理 · 已复制到剪贴板");else GlobalFree(h);
  }else if(h)GlobalFree(h);
  CloseClipboard();
 }
 SecureZeroMemory(pwd.data(),pwd.size()*2);return TRUE;
}
template<class T> void wipePreview(T& data){
 if(!data.empty())SecureZeroMemory(data.data(),data.size()*sizeof(typename T::value_type));
}
struct Preview{bool sensitive=false;S title,text,entry;string data;double zoom=1.0;bool editing=false,lf=false,bom=false;IStream* stream=nullptr;unique_ptr<Gdiplus::Image> image;
 ULONG_PTR graphics=0;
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
INT_PTR CALLBACK viewDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 auto p=(Preview*)GetWindowLongPtrW(w,GWLP_USERDATA);
 if(m==WM_INITDIALOG){appearance::dialog(w);
  p=(Preview*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);SetWindowTextW(w,p->title.c_str());
  if(p->image){ShowWindow(GetDlgItem(w,1001),SW_HIDE);SetWindowTextW(w,(p->title+L"    滚轮缩放  ·  单击复位  ·  右键旋转").c_str());}
  else{
   auto edit=GetDlgItem(w,1001);SendMessageW(edit,EM_SETLIMITTEXT,4194304,0);
   if(p->editing){SendMessageW(edit,EM_SETREADONLY,FALSE,0);SetWindowTextW(w,L"编辑文本 · 关闭窗口时可保存更改");}
   SetDlgItemTextW(w,1001,p->text.c_str());SendMessageW(edit,EM_SETMODIFY,p->unsaved,0);
  }
  return TRUE;
 }
 if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(a)==IDCANCEL)){
  if(p&&p->editing&&SendDlgItemMessageW(w,1001,EM_GETMODIFY,0,0)){
   int choice=MessageBoxW(w,L"将更改写回压缩包？将保留原包的 .bak 备份。",L"保存编辑",MB_YESNOCANCEL|MB_ICONQUESTION);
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
inline S decodeText(const string& data){
 if(data.starts_with("\xff\xfe")){
  S text((data.size()-2)/2,0);memcpy(text.data(),data.data()+2,text.size()*2);return text;
 }
 auto text=decode(data,MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),nullptr,0)?CP_UTF8:936);
 if(!text.empty()&&text.front()==0xfeff)text.erase(0,1);
 return text;
}
inline void appendPreviewLines(S& dest,wstring_view text){
 for(auto c:text){if(c==L'\n'&&!dest.ends_with(L"\r"))dest+=L'\r';dest+=c;}
}
void preview(const Archive& ar,const Entry& e,Preview& p){
 ArchiveLock source(ar);
 S ext=lower(P(e.name).extension().wstring());
 static const set<S> images={L".jpg",L".jpeg",L".png",L".bmp",L".gif",L".tif",L".tiff"};

 bool pic=images.contains(ext);
 check(!e.dir&&(!e.enc||ar.key)&&(pic||textFile(ext)),L"请选择图片或文本。加密内容请先通过工具菜单输入密码。");
 check(e.size<=(pic?32ull:2ull)*1024*1024,L"文件过大，请解压后查看。");
 // 加密内容只在内存中预览，正常关闭、取消及解码异常时释放明文缓冲。
 p.sensitive=e.enc||bool(ar.key);
 Reply r{};
 struct ClearBytes{string& bytes;bool active;~ClearBytes(){if(active)wipePreview(bytes);}} cleanup{r.data,p.sensitive};
 if(ar.fast||(zipSelection::candidate(ar)&&zipSelection::readable(ar,e))){
  ZipReader reader(ar.file);r.data=reader.value(e);
 }else if(ar.tar){
  tarStream::extract(ar,{&e},{},true,&r.data);
 }else if(ar.native){
  ifstream in(ar.src(),ios::binary);r.data.resize(e.size);
  check(bool(in.seekg(streamoff(e.offset)).read(r.data.data(),e.size)),L"预览读取失败。");
 }else{
  if(ar.seven||ar.rar)streamExtract(ar,{&e},{},true,&r.data);
  else{
    zipSelection::checkNames(ar,{&e});
    vector<S> args={L"x",L"-so",L"-spd",L"-ssc",L"-bse0",L"-bsp0"};
   excludeChildFolder(args,e);
   if(ar.cp)args.push_back(codePage(ar.cp));
   args.insert(args.end(),{L"--",ar.src().wstring(),e.name});
   r=engine(args,false,{},e.size+1,ar.key);
  }
 }
 check(!r.code&&r.data.size()==e.size,L"预览读取失败。");
 p.title=L"预览 · "+nameSafety::label(e.name,false,true);
 if(pic){
  check(!p.editing,L"仅可编辑文本。");p.stream=SHCreateMemStream((BYTE*)r.data.data(),(UINT)r.data.size());check(p.stream,L"图像加载失败");
  Gdiplus::GdiplusStartupInput input;
  check(Gdiplus::GdiplusStartup(&p.graphics,&input,nullptr)==Gdiplus::Ok,L"无法初始化图像预览。");
  p.image.reset(Gdiplus::Image::FromStream(p.stream));
  check(p.image!=nullptr,L"图像加载失败。");
  U pixels=U(p.image->GetWidth())*p.image->GetHeight();
  check(p.image->GetLastStatus()==Gdiplus::Ok&&pixels&&pixels<=64000000,L"图像格式或尺寸不支持。");
 }else{
  auto& data=r.data;p.entry=e.name;p.lf=data.find("\r\n")==string::npos;p.bom=data.starts_with("\xef\xbb\xbf");
  if(p.editing)check(data.empty()||(data.find('\0')==string::npos&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),nullptr,0)>0),L"仅支持编辑 UTF-8 文本。");
  auto text=decodeText(data);
  struct ClearText{S& text;bool active;~ClearText(){if(active)wipePreview(text);}} clear{text,p.sensitive};
  p.text.reserve(text.size()+count(text.begin(),text.end(),L'\n'));
  appendPreviewLines(p.text,text);
 }
}
void scan(P file){
 wchar_t pf[4096]{};auto n=GetEnvironmentVariableW(L"ProgramFiles",pf,4096);
 check(n&&n<std::size(pf),L"无法定位 Microsoft Defender。");
 P exe=P(pf)/L"Windows Defender"/L"MpCmdRun.exe";
 S cmd=quote(exe.wstring())+L" -Scan -ScanType 3 -DisableRemediation -File "+quote(file.wstring());
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 check(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi),L"未找到可用的 Microsoft Defender。");
 Handle proc(pi.hProcess),th(pi.hThread);
 while(WaitForSingleObject(proc,150)==WAIT_TIMEOUT){if(cancelTask){TerminateProcess(proc,255);checkpoint();}}
 DWORD rc=1;GetExitCodeProcess(proc,&rc);check(!rc,L"扫描发现风险或未能完成，请在 Windows 安全中心核实。返回码 "+to_wstring(rc));
}
