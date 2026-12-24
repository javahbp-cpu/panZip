#include <wincred.h>
#include <shlwapi.h>
HWND win,listBox,query,progress;
HINSTANCE appInst;
S field(HWND w){int n=GetWindowTextLengthW(w);S s(n+1,0);GetWindowTextW(w,s.data(),n+1);s.resize(n);return s;}
void warning(S s,HWND w=nullptr){MessageBoxW(w?w:win,s.c_str(),L"风帆压缩",MB_OK|MB_ICONWARNING);}
P pickFolder(S title,P initial={}){
 IFileOpenDialog* dialog=nullptr;P path;
 if(SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog)))){
  dialog->SetOptions(FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);dialog->SetTitle(title.c_str());
  IShellItem* item=nullptr;
  if(!initial.empty()&&SUCCEEDED(SHCreateItemFromParsingName(initial.c_str(),nullptr,IID_PPV_ARGS(&item)))){dialog->SetFolder(item);item->Release();}
  if(SUCCEEDED(dialog->Show(win))&&SUCCEEDED(dialog->GetResult(&item))){
   PWSTR p=nullptr;if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&p))){path=p;CoTaskMemFree(p);}item->Release();
  }
  dialog->Release();
 }
 return path;
}
vector<P> choose(bool archives,bool multi){
 vector<wchar_t> buf(65536);OPENFILENAMEW of{sizeof(of)};of.hwndOwner=win;of.lpstrFile=buf.data();of.nMaxFile=DWORD(buf.size());
 of.lpstrFilter=archives?L"压缩文件\0*.zip;*.7z;*.rar;*.tar;*.gz;*.tgz;*.bz2;*.xz;*.iso;*.jar;*.cab;*.wim;*.001;*.apk;*.zipx;*.zst;*.lzma;*.xpi;*.msi;*.deb;*.rpm;*.txz;*.tbz;*.tbz2;*.tlz;*.lzma;*.arj;*.lzh;*.lha;*.exe;*.dmg;*.cpio;*.vhd;*.vhdx;*.vmdk;*.img;*.udf;*.chm;*.z;*.xar;*.zstd;*.br;*.asar;*.lz4;*.uu;*.uue;*.xxe\0所有文件\0*.*\0":L"所有文件\0*.*\0";
 of.lpstrTitle=archives?L"打开压缩包":L"选择要压缩的文件";
 of.Flags=OFN_EXPLORER|OFN_FILEMUSTEXIST|OFN_NOCHANGEDIR|(multi?OFN_ALLOWMULTISELECT:0);
 vector<P> v;
 if(GetOpenFileNameW(&of)){
  P first=buf.data();auto p=buf.data()+wcslen(buf.data())+1;
  if(!multi||!*p)v.push_back(first);else for(;*p;p+=wcslen(p)+1)v.push_back(first/p);
 }
 return v;
}
P savePath(P suggested,bool secure=false){
 wchar_t buf[32768]={};wcsncpy(buf,suggested.c_str(),32767);
 OPENFILENAMEW of{sizeof(of)};of.hwndOwner=win;of.lpstrFile=buf;of.nMaxFile=32768;of.lpstrFilter=secure?L"ZIP · AES-256\0*.zip\0" L"7Z · 加密文件名\0*.7z\0":L"ZIP 文件\0*.zip\0" L"7Z 文件\0*.7z\0ZIPX (LZMA)\0*.zipx\0TAR 文件\0*.tar\0TGZ 文件\0*.tgz\0TBZ2 文件\0*.tbz2\0TXZ 文件\0*.txz\0GZip 单文件\0*.gz\0BZip2 单文件\0*.bz2\0XZ 单文件\0*.xz\0ISO 光盘镜像\0*.iso\0自解压程序\0*.exe\0LZH 文件 (LH7)\0*.lzh\0";
 of.lpstrDefExt=L"zip";of.lpstrTitle=L"保存新压缩包（重名自动编号）";of.Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST;
 if(!GetSaveFileNameW(&of))return {};
 P path=buf;vector<S> suffix={L".zip",L".7z",L".zipx",L".tar",L".tgz",L".tbz2",L".txz",L".gz",L".bz2",L".xz",L".iso",L".exe",L".lzh"};
 S chosen=suffix.at(of.nFilterIndex-1);
 if(of.nFilterIndex!=1)path.replace_extension(chosen);
 else if(find(suffix.begin(),suffix.end(),lower(path.extension().wstring()))==suffix.end())path+=chosen;
 if(lower(path.extension().wstring())==L".exe"&&MessageBoxW(win,L"创建可执行的自解压文件？请仅打包可信内容。",L"自解压",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return {};
 return path;
}
const S vaultPrefix=L"FengZip/v1/";
struct PasswordPrompt {bool creating;Key result;};
INT_PTR CALLBACK passwordDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 auto ctx=(PasswordPrompt*)GetWindowLongPtrW(w,GWLP_USERDATA);HWND box=GetDlgItem(w,1100);
 if(m==WM_INITDIALOG){
  ctx=(PasswordPrompt*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);
  if(ctx->creating)SetWindowTextW(w,L"加密压缩 · AES-256");
  else{ShowWindow(GetDlgItem(w,1102),SW_HIDE);ShowWindow(GetDlgItem(w,1103),SW_HIDE);}
  SendDlgItemMessageW(w,1101,EM_SETLIMITTEXT,512,0);SendDlgItemMessageW(w,1103,EM_SETLIMITTEXT,512,0);
  DWORD count=0;PCREDENTIALW* records=nullptr;
  if(CredEnumerateW((vaultPrefix+L"*").c_str(),0,&count,&records)){
   for(DWORD i=0;i<count;i++)SendMessageW(box,CB_ADDSTRING,0,(LPARAM)(records[i]->TargetName+vaultPrefix.size()));
   CredFree(records);
  }
  SetFocus(GetDlgItem(w,1101));return FALSE;
 }
 if(m==WM_CLOSE){EndDialog(w,0);return TRUE;}
 if(m!=WM_COMMAND||!ctx)return FALSE;
 int id=LOWORD(a);
 if(id==IDCANCEL){EndDialog(w,0);return TRUE;}
 if(id==1100&&HIWORD(a)==CBN_SELCHANGE){
  auto sel=SendMessageW(box,CB_GETCURSEL,0,0);wchar_t n[256]{};
  if(sel>=0&&SendMessageW(box,CB_GETLBTEXTLEN,sel,0)<256){
   SendMessageW(box,CB_GETLBTEXT,sel,(LPARAM)n);PCREDENTIALW rec=nullptr;
   if(CredReadW((vaultPrefix+n).c_str(),CRED_TYPE_GENERIC,0,&rec)){
    Secret value;value.value.assign((wchar_t*)rec->CredentialBlob,rec->CredentialBlobSize/2);
    SetDlgItemTextW(w,1101,value.value.c_str());if(ctx->creating)SetDlgItemTextW(w,1103,value.value.c_str());CredFree(rec);
   }
  }return TRUE;
 }
 if(id==1104){for(int i:{1101,1103}){SendDlgItemMessageW(w,i,EM_SETPASSWORDCHAR,IsDlgButtonChecked(w,id)?0:0x25cf,0);InvalidateRect(GetDlgItem(w,i),nullptr,TRUE);}return TRUE;}
 if(id==IDOK){
  auto value=make_shared<Secret>();value->value=field(GetDlgItem(w,1101));Secret repeat;repeat.value=field(GetDlgItem(w,1103));
  if(value->value.empty()||(ctx->creating&&value->value!=repeat.value)){warning(L"请输入密码，并确认两次输入一致。",w);return TRUE;}
  ctx->result=value;EndDialog(w,1);return TRUE;
 }
 return FALSE;
}
Key askKey(bool creating=false){
 PasswordPrompt ctx{creating,{}};DialogBoxParamW(appInst,MAKEINTRESOURCEW(103),win,passwordDlg,(LPARAM)&ctx);
 return ctx.result;
}
INT_PTR CALLBACK renameDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 if(m==WM_INITDIALOG){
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
 if(m==WM_INITDIALOG){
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
struct Preview{S title,text,entry;string data;double zoom=1.0;bool editing=false,lf=false,bom=false;IStream* stream=nullptr;unique_ptr<Gdiplus::Image> image;
 ~Preview(){image.reset();if(stream)stream->Release();}
};
INT_PTR CALLBACK viewDlg(HWND w,UINT m,WPARAM a,LPARAM b){
 auto p=(Preview*)GetWindowLongPtrW(w,GWLP_USERDATA);
 if(m==WM_INITDIALOG){
  p=(Preview*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);SetWindowTextW(w,p->title.c_str());
  if(p->image){ShowWindow(GetDlgItem(w,1001),SW_HIDE);SetWindowTextW(w,(p->title+L"    滚轮缩放  ·  单击复位  ·  右键旋转").c_str());}
  else{
   auto edit=GetDlgItem(w,1001);SendMessageW(edit,EM_SETLIMITTEXT,4194304,0);
   if(p->editing){SendMessageW(edit,EM_SETREADONLY,FALSE,0);SetWindowTextW(w,L"编辑文本 · 关闭窗口时可保存更改");}
   SetDlgItemTextW(w,1001,p->text.c_str());SendMessageW(edit,EM_SETMODIFY,FALSE,0);
  }
  return TRUE;
 }
 if(m==WM_CLOSE||(m==WM_COMMAND&&LOWORD(a)==IDCANCEL)){
  if(p&&p->editing&&SendDlgItemMessageW(w,1001,EM_GETMODIFY,0,0)){
   int choice=MessageBoxW(w,L"将更改写回压缩包？将保留原包的 .bak 备份。",L"保存编辑",MB_YESNOCANCEL|MB_ICONQUESTION);
   if(choice==IDCANCEL)return TRUE;
   if(choice==IDYES){
    S value=field(GetDlgItem(w,1001));if(p->lf)erase(value,L'\r');
    p->data=(p->bom?"\xEF\xBB\xBF":"")+utf8(value);EndDialog(w,1);return TRUE;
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
  {Gdiplus::Graphics g(dc);g.Clear(Gdiplus::Color(245,248,250));int x=p->image->GetWidth(),y=p->image->GetHeight();
  double z=p->zoom*min(double(rc.right)/x,double(rc.bottom)/y);int dx=int(x*z),dy=int(y*z);
  g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
  g.DrawImage(p->image.get(),(rc.right-dx)/2,(rc.bottom-dy)/2,dx,dy);}
  EndPaint(w,&ps);return TRUE;
 }
 return FALSE;
}
void preview(const Archive& ar,const Entry& e,Preview& p){
 S ext=lower(P(e.name).extension().wstring());
 static const set<S> images={L".jpg",L".jpeg",L".png",L".bmp",L".gif",L".tif",L".tiff"};
 static const set<S> texts={L".txt",L".log",L".ini",L".md",L".csv",L".json",L".xml",L".java",L".cpp",L".py",L".yaml",L".yml",L".js",L".html",L".srt",L".css",L".sql",L".properties"};
 bool pic=images.contains(ext);
 check(!e.dir&&(!e.enc||ar.key)&&(pic||texts.contains(ext)),L"请选择图片或文本。加密内容请先通过工具菜单输入密码。");
 check(e.size<=(pic?32ull:2ull)*1024*1024,L"文件过大，请解压后查看。");
 Reply r{};
 if(ar.native){
  ifstream in(ar.src(),ios::binary);r.data.resize(e.size);
  check(bool(in.seekg(streamoff(e.offset)).read(r.data.data(),e.size)),L"预览读取失败。");
 }else{
  vector<S> args={L"x",L"-so",L"-spd",L"-bse0",L"-bsp0"};
  if(ar.cp)args.push_back(codePage(ar.cp));
  args.insert(args.end(),{L"--",ar.src().wstring(),e.name});
  r=engine(args,false,{},e.size+1,ar.key);
 }
 check(!r.code&&r.data.size()==e.size,L"预览读取失败。");
 p.title=L"预览 · "+e.name;
 if(pic){
  check(!p.editing,L"仅可编辑文本。");p.stream=SHCreateMemStream((BYTE*)r.data.data(),(UINT)r.data.size());check(p.stream,L"图像加载失败");
  p.image.reset(Gdiplus::Image::FromStream(p.stream));
  U pixels=U(p.image->GetWidth())*p.image->GetHeight();
  check(p.image->GetLastStatus()==Gdiplus::Ok&&pixels&&pixels<=64000000,L"图像格式或尺寸不支持。");
 }else{
  auto& data=r.data;p.entry=e.name;p.lf=data.find("\r\n")==string::npos;p.bom=data.starts_with("\xef\xbb\xbf");
  if(p.editing)check(data.empty()||(data.find('\0')==string::npos&&MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),nullptr,0)>0),L"仅支持编辑 UTF-8 文本。");
  if(data.starts_with("\xff\xfe"))p.text.assign((wchar_t*)(data.data()+2),(data.size()-2)/2);
  else {if(data.starts_with("\xef\xbb\xbf"))data.erase(0,3);
   S text=decode(data,MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),nullptr,0)?CP_UTF8:936);
   for(wchar_t c:text){if(c=='\n'&&!p.text.ends_with(L"\r"))p.text+=L'\r';p.text+=c;}
  }
 }
}
// 仅在用户从工具菜单主动选择后，写入当前账户的传统右键菜单。
void shellIntegration(){
 const S root=L"Software\\Classes\\";
 const S app=quote(executable.wstring());
 const S icon=executable.wstring()+L",0";
 struct Verb{S path,title,cmd;};
 vector<Verb> verbs;
 for(S ext:{L".zip",L".7z",L".rar",L".gz",L".tar",L".xz",L".bz2",L".tgz",L".zipx",L".001"}){
  S base=root+L"SystemFileAssociations\\"+ext+L"\\shell\\";
  verbs.push_back({base+L"FengZip.View",L"用风帆压缩打开",app+L" \"%1\""});
  verbs.push_back({base+L"FengZip.Unpack",L"风帆压缩 · 智能解压",app+L" /unpack \"%1\""});
 }
 for(auto kind:{L"Directory",L"*"})verbs.push_back({root+kind+L"\\shell\\FengZip.Pack",L"风帆压缩 · 添加到压缩包…",app+L" /pack \"%1\""});
 auto get=[](S path){
  wchar_t value[4096]{};DWORD cb=sizeof(value);
  return RegGetValueW(HKEY_CURRENT_USER,path.c_str(),nullptr,RRF_RT_REG_SZ,nullptr,value,&cb)==ERROR_SUCCESS?S(value):S();
 };
 bool remove=get(verbs[0].path+L"\\command")==verbs[0].cmd;
 if(MessageBoxW(win,remove?L"移除风帆压缩添加的右键菜单？":L"为当前用户添加打开、智能解压和压缩菜单？\nWindows 11 请在“显示更多选项”中查看。不会更改默认应用。",L"资源管理器右键菜单",MB_YESNO|MB_ICONQUESTION)!=IDYES)return;
 for(auto& v:verbs){
  S old=get(v.path+L"\\command");
  if(remove){
   if(old==v.cmd){
    RegDeleteKeyW(HKEY_CURRENT_USER,(v.path+L"\\command").c_str());
    RegDeleteKeyW(HKEY_CURRENT_USER,v.path.c_str());
   }
  }else{
   check(old.empty()||old==v.cmd,L"已经存在其他位置的右键菜单，已停止。");
   auto put=[](const S& path,LPCWSTR key,const S& value){
    check(RegSetKeyValueW(HKEY_CURRENT_USER,path.c_str(),key,REG_SZ,value.c_str(),DWORD(2*(value.size()+1)))==ERROR_SUCCESS,L"无法写入当前用户右键菜单。");
   };
   put(v.path,nullptr,v.title);put(v.path,L"Icon",icon);put(v.path,L"MultiSelectModel",L"Single");put(v.path+L"\\command",nullptr,v.cmd);
  }
 }
 SHChangeNotify(SHCNE_ASSOCCHANGED,SHCNF_IDLIST,nullptr,nullptr);
 MessageBoxW(win,remove?L"已移除右键菜单。":L"已添加右键菜单。再次选择此功能可移除。",L"风帆压缩",MB_OK);
}
void scan(P file){
 wchar_t pf[4096];GetEnvironmentVariableW(L"ProgramFiles",pf,4096);
 P exe=P(pf)/L"Windows Defender"/L"MpCmdRun.exe";
 S cmd=quote(exe.wstring())+L" -Scan -ScanType 3 -DisableRemediation -File "+quote(file.wstring());
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 check(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi),L"未找到可用的 Microsoft Defender。");
 Handle proc(pi.hProcess),th(pi.hThread);
 while(WaitForSingleObject(proc,150)==WAIT_TIMEOUT){if(cancelTask){TerminateProcess(proc,255);checkpoint();}}
 DWORD rc=1;GetExitCodeProcess(proc,&rc);check(!rc,L"扫描发现风险或未能完成，请在 Windows 安全中心核实。返回码 "+to_wstring(rc));
}
