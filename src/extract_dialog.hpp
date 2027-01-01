#pragma once
namespace extractionUI {
using namespace outputFiles;
constexpr UINT conflictMessage=WM_APP+63;
enum {Title=1600,Name,OldLabel,OldInfo,NewLabel,NewInfo,SkipButton,ReplaceButton};
inline S description(const WIN32_FILE_ATTRIBUTE_DATA& info){
 FILETIME local{};SYSTEMTIME time{};
 S text=sizeText(bytes(info));
 if(FileTimeToLocalFileTime(&info.ftLastWriteTime,&local)&&FileTimeToSystemTime(&local,&time)){
  wchar_t stamp[40];swprintf(stamp,40,L"     %04u-%02u-%02u  %02u:%02u:%02u",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond);
  text+=stamp;
 }
 return text;
}
inline INT_PTR CALLBACK conflictProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 if(msg==WM_INITDIALOG){appearance::dialog(w);
  auto& c=*(const Conflict*)b;
  SetDlgItemTextW(w,Name,nameSafety::label(c.path.native(),c.directory,true).c_str());
  if(c.canReplace){
   SetDlgItemTextW(w,Title,tr(L"如选替换，原件会留在同一目录，后缀为 .panZip.bak"));
   SetDlgItemTextW(w,OldInfo,description(c.existing).c_str());
   SetDlgItemTextW(w,NewInfo,description(c.incoming).c_str());
  }else{
   SetDlgItemTextW(w,Title,tr(L"已有同名项目"));
   for(int id:{OldLabel,NewLabel,NewInfo,ReplaceButton})ShowWindow(GetDlgItem(w,id),SW_HIDE);
   SetDlgItemTextW(w,OldInfo,tr(L"保留两份会给新项目自动编号。"));
  }
  return TRUE;
 }
 if(msg==WM_CLOSE){EndDialog(w,Cancel);return TRUE;}
 if(msg==WM_COMMAND){
  int id=LOWORD(a);
  if(id==IDOK||id==IDCANCEL||id==SkipButton||id==ReplaceButton){
   EndDialog(w,id==IDOK?Keep:id==SkipButton?Skip:id==ReplaceButton?Replace:Cancel);return TRUE;
  }
 }
 return FALSE;
}
inline Decision ask(const Conflict& conflict){
 checkpoint();
 return Decision(SendMessageW(win,conflictMessage,0,(LPARAM)&conflict));
}
// 盘符不同也可能是同一块盘。只推荐能确认磁盘编号的本地单盘卷。
inline DWORD diskNumber(wchar_t drive){
 wchar_t root[]=L"C:\\";root[0]=drive;
 return uiPath::disk(drive)&&GetDriveTypeW(root)==DRIVE_FIXED?diskTasks::diskNumber(root):MAXDWORD;
}
inline bool separateDisk(DWORD system,DWORD source,DWORD candidate){
 return system!=MAXDWORD&&candidate!=MAXDWORD&&candidate!=system&&candidate!=source;
}
inline P alternateDisk(const P& file,U total){
 if(total<bulkZipBytes||!uiPath::local(file))return {};
 wchar_t windows[MAX_PATH]{};
 auto length=GetWindowsDirectoryW(windows,MAX_PATH);
 if(!length||length>=MAX_PATH||windows[1]!=L':')return {};
 auto system=diskNumber(windows[0]);
 if(system==MAXDWORD)return {};
 wchar_t sourceRoot[MAX_PATH]{};
 auto source=volumeRoot(file,sourceRoot)&&wcslen(sourceRoot)==3
             ?diskNumber(sourceRoot[0]):MAXDWORD;
 static auto list=reinterpret_cast<decltype(&GetLogicalDrives)>(
  GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetLogicalDrives"));
 auto drives=list?list():0;
 for(unsigned i=0;i<26;++i){
  if(!(drives&(1u<<i)))continue;
  wchar_t root[]=L"C:\\";root[0]=wchar_t(L'A'+i);
  if(root[0]==windows[0]||root[0]==sourceRoot[0])continue;
  auto candidate=diskNumber(root[0]);
  if(!separateDisk(system,source,candidate))continue;
  DWORD flags=0;
  if(!GetVolumeInformationW(root,nullptr,0,nullptr,nullptr,&flags,nullptr,0)||(flags&FILE_READ_ONLY_VOLUME))continue;
  error_code ec;auto space=fs::space(root,ec);
  if(!ec&&fengzip::writableBytes(space.available)>=total)return root;
 }
 return {};
}
// 解压需要先建暂存目录。只查询本地目录权限，不写探测文件，也不为此提升权限。
inline bool writeDenied(const P& folder){
 if(!uiPath::local(folder))return false;
 Handle dir(CreateFileW(ioPath(folder).c_str(),FILE_ADD_SUBDIRECTORY,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,
                        nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 auto error=GetLastError();
 return dir.h==INVALID_HANDLE_VALUE&&(error==ERROR_ACCESS_DENIED||error==ERROR_WRITE_PROTECT);
}
inline P destination(HWND owner,LPCWSTR title,P initial,const S& text={},const P& alternate={},afterExtract::Options* options=nullptr){
 for(;;){
  auto path=pickFolder(title,initial,owner,text,alternate,options);
  if(path.empty()||!writeDenied(path))return path;
  if(chooseAction(owner,title,tr(L"无法写入这个文件夹"),nameSafety::visible(path.native()).c_str(),
     {{IDRETRY,tr(L"换个位置…")},{IDCANCEL,tr(L"取消")}},IDRETRY)!=IDRETRY)return {};
  initial=path;
 }
}
// 智能解压按整个顶层结果发布，不会合并同名文件夹。先检查真正会落到目标盘的那个名称。
struct Plan{S top;bool wrapped=false,folder=false;};
inline S summary(const Archive& a,const vector<int>& selected,P* alternate=nullptr,Plan* plan=nullptr){
 if(plan)*plan={};
 if(alternate)alternate->clear();
 if(a.locked)return tr(L"文件名已加密，输入密码后才能读取目录。");
 S top;bool many=false,folder=false;U total=0;size_t count=0;
 auto visit=[&](const Entry& e){
  if(!e.dir){++count;total+=e.size;}
  if(many)return;
  auto end=e.name.find(L'\\');
  auto name=e.name.substr(0,end);
  if(top.empty())top=name;
  else if(top!=name||(!folder&&!e.dir&&end==S::npos))many=true;
  folder|=e.dir||end!=S::npos;
 };
 if(selected.empty()){for(auto& e:a.files)visit(e);}
 else for(auto i:selected)visit(a.files.at(i));
 if(many)top=volumes::stem(a);
 if(plan&&safePath(top))*plan={top,many,many||folder};
 if(alternate)*alternate=alternateDisk(a.file,total);
 if(top.size()>40)top=top.substr(0,26)+L"…"+top.substr(top.size()-10);
 return tr(L"解压后   ")+nameSafety::visible(top)+((folder||many)?L"\\":L"")+L"       "+to_wstring(count)+tr(L" 个文件    ")+sizeText(total);
}

struct Review{
 const Archive& archive;const vector<int>& selected;const Plan& plan;
 P destination;bool conflict;
 // 只为预览构建有限个节点。大包不在界面线程展开全部文件。
 static constexpr size_t maxNodes=1500;
 bool fill(HWND tree)const{
  map<pair<HTREEITEM,S>,HTREEITEM> folders;
  size_t nodes=0;
  auto insert=[&](HTREEITEM parent,S label,bool folder){
   TVINSERTSTRUCTW item{};item.hParent=parent;item.hInsertAfter=TVI_LAST;
   item.item.mask=TVIF_TEXT|TVIF_STATE;
   item.item.stateMask=TVIS_BOLD|TVIS_EXPANDED;
   item.item.state=(folder?TVIS_BOLD:0)|(parent==TVI_ROOT?TVIS_EXPANDED:0);
   label=nameSafety::visible(label);if(folder)label+=L"\\";
   item.item.pszText=label.data();++nodes;
   return TreeView_InsertItem(tree,&item);
  };
  auto root=insert(TVI_ROOT,plan.top,plan.folder);
  if(!root||!plan.folder)return false;
  auto count=selected.empty()?archive.files.size():selected.size();
  auto at=[&](size_t n)->const Entry&{return archive.files.at(selected.empty()?n:size_t(selected.at(n)));};
  // 与 publishTree 的同名目录折叠规则一致。只在整包、无重名时折叠。
  size_t skip=plan.wrapped?0:plan.top.size()+1;
  if(skip&&selected.empty()&&!archive.folderClashes&&!archive.nameClashes){
   size_t common=S::npos;
   for(auto& e:archive.files){
    wstring_view name=e.name;
    size_t n=skip;
    while(n<name.size()&&n<common){
     auto part=name.substr(n,plan.top.size());
     if(part.size()!=plan.top.size()||_wcsnicmp(part.data(),plan.top.c_str(),part.size()))break;
     auto end=n+part.size();
     if(end==name.size()||name[end]!=L'\\')break;
     n=end+1;
    }
    if(!e.dir||(n<name.size()&&name.substr(n)!=plan.top))common=min(common,n);
    if(common==skip)break;
   }
   if(common!=S::npos)skip=common;
  }
  for(size_t i=0;i<count;i++){
   if(i>=maxNodes||nodes>=maxNodes)return true;
   auto& e=at(i);
   if(e.name.size()<=skip)continue;
   auto parent=root;
   wstring_view path=e.name;path.remove_prefix(skip);
   for(unsigned depth=0;!path.empty();depth++){
    if(depth>=64||nodes>=maxNodes)return true;
    auto end=path.find(L'\\');
    S leaf(path.substr(0,end));
    if(end==path.npos&&!e.dir){
     insert(parent,nameSafety::label(leaf,false)+L"     "+sizeText(e.size),false);break;
    }
    auto [it,added]=folders.try_emplace({parent,leaf},nullptr);
    if(added)it->second=insert(parent,leaf,true);
    parent=it->second;
    if(!parent||end==path.npos)break;
    path.remove_prefix(end+1);
   }
  }
  return false;
 }
};
inline INT_PTR CALLBACK reviewProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 if(msg==WM_INITDIALOG){
  try{
   auto& r=*reinterpret_cast<const Review*>(b);
   appearance::dialog(w);
   auto tree=GetDlgItem(w,2111);
   if(appearance::dark){
    TreeView_SetBkColor(tree,appearance::surface);TreeView_SetTextColor(tree,appearance::text);
    TreeView_SetLineColor(tree,appearance::muted);
   }
   TreeView_SetItemHeight(tree,appearance::scale(w,24));
   SetDlgItemTextW(w,2110,nameSafety::visible(r.destination.native()).c_str());
   if(r.conflict){
    auto label=r.plan.folder?tr(L"已有同名项目。保留两份会新建编号文件夹，不合并内容。"):
                               tr(L"已有同名项目。保留两份会给新文件编号。");
    SetDlgItemTextW(w,2112,label);
    SetDlgItemTextW(w,IDOK,tr(L"保留两份"));
    if(!r.plan.folder)ShowWindow(GetDlgItem(w,IDNO),SW_SHOW);
    SetWindowLongPtrW(w,GWLP_USERDATA,1);
   }
   else SetDlgItemTextW(w,2112,summary(r.archive,r.selected).c_str());
   if(r.fill(tree))SetDlgItemTextW(w,2113,tr(L"仅预览部分目录和文件。"));
  }catch(...){EndDialog(w,-1);}
  return TRUE;
 }
 if(msg==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
 if(msg==WM_COMMAND){
  int id=LOWORD(a);
  if(id==IDOK||id==IDNO||id==IDCANCEL||id==IDRETRY){
   EndDialog(w,id==IDOK&&GetWindowLongPtrW(w,GWLP_USERDATA)?IDYES:id);return TRUE;
  }
 }
 return FALSE;
}
inline int review(HWND owner,const Archive& a,const vector<int>& selected,const P& parent,const Plan& plan,bool preview){
 auto dest=parent/plan.top;
 // 不在界面线程探测共享盘。最终发布依旧重新判断，预览永远不授予覆盖权限。
 WIN32_FILE_ATTRIBUTE_DATA existing{};
 bool conflict=uiPath::local(parent)&&outputFiles::attributes(ioPath(dest),existing);
 if(!preview&&!conflict)return IDOK;
 Review r{a,selected,plan,dest,conflict};
 int answer=int(DialogBoxParamW(appInst,MAKEINTRESOURCEW(160),owner,reviewProc,(LPARAM)&r));
 check(answer!=-1,tr(L"无法打开重名处理窗口。"));
 return answer;
}
} // namespace extractionUI
