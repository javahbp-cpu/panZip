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

// 仅对预览中列出的路径执行批量选择。新冲突、变更过的替换目标仍交由用户确认。
struct Policy{
 menu::Action output=menu::Smart;
 Decision choice=Keep;
 map<P,fileIdentity::Stamp> conflicts;
 static fileIdentity::Stamp identity(const P& target){
  try{
   Handle file(fileIdentity::open(target));
   BY_HANDLE_FILE_INFORMATION info{};
   if(GetFileInformationByHandle(file,&info)&&info.nNumberOfLinks==1)
    return fileIdentity::info(file,false); // 界面线程不对大文件计算内容校验和
  }catch(const S&){}
  return {};
 }
 Decision resolve(const Conflict& c,const Ask& prompt)const{
  auto it=conflicts.find(c.path);
  if(it!=conflicts.end()){
   if(choice==Keep||choice==Skip)return choice;
   if(choice==Replace&&undo::current&&c.canReplace&&!c.directory&&it->second.file&&
      it->second.same(identity(c.path)))return Replace;
  }
  return prompt(c);
 }
};
struct Review{
 const Archive& archive;const vector<int>& selected;const Plan& plan;
 P destination;bool conflict;
 // 只为预览构建有限个节点。大包不在界面线程展开全部文件。
 static constexpr size_t maxNodes=1500;
 static constexpr size_t maxTargets=128;
 bool local=false,direct=false,replaceable=false;
 size_t targets=0;
 Policy batch;
 // 只有显式选择不套外层目录时，才会逐个发布顶层项目。目录仍视为整体，不向内合并。
 bool prepare(){
  if(!local||!plan.wrapped||archive.nameClashes||archive.folderClashes)return false;
  auto count=selected.empty()?archive.files.size():selected.size();
  if(count>maxNodes)return false;
  map<S,bool> names;
  size_t nodes=0;
  for(size_t i=0;i<count;++i){
   auto& e=archive.files.at(selected.empty()?i:size_t(selected[i]));
   if(!safePath(e.name))return false;
   auto depth=1+std::count(e.name.begin(),e.name.end(),L'\\');
   if(depth>64||(nodes+=depth)>maxNodes)return false;
   auto end=e.name.find(L'\\');
   auto name=e.name.substr(0,end);
   bool dir=e.dir||end!=S::npos;
   auto [it,added]=names.emplace(name,dir);
   if((!added&&(!dir||!it->second))||names.size()>maxTargets)return false;
  }
  if(names.size()<2)return false;
  Policy prepared;prepared.output=menu::Here;
  bool safe=true;
  for(auto& [name,folder]:names){
   P target=destination.parent_path()/name;
   WIN32_FILE_ATTRIBUTE_DATA info{};
   auto extended=ioPath(target);
   if(!outputFiles::attributes(extended,info)){
    if(GetLastError()!=ERROR_FILE_NOT_FOUND)return false;
    continue;
   }
   auto& stamp=prepared.conflicts[target];
   if(!folder&&ordinary(info)&&!menu::part(target).number&&
      _wcsicmp(target.c_str(),archive.file.c_str())!=0)stamp=Policy::identity(target);
   if(!stamp.file||stamp.directory())safe=false;
  }
  targets=names.size();
  batch=std::move(prepared);
  replaceable=safe&&!batch.conflicts.empty();
  return true;
 }
 bool fill(HWND tree)const{
  map<pair<HTREEITEM,S>,HTREEITEM> folders;
  size_t nodes=0;
  auto insert=[&](HTREEITEM parent,S label,bool folder,bool clash=false){
   TVINSERTSTRUCTW item{};item.hParent=parent;item.hInsertAfter=TVI_LAST;
   item.item.mask=TVIF_TEXT|TVIF_STATE;
   item.item.stateMask=TVIS_BOLD|TVIS_EXPANDED;
   item.item.state=(folder||clash?TVIS_BOLD:0)|(parent==TVI_ROOT?TVIS_EXPANDED:0);
   label=nameSafety::visible(label);if(folder)label+=L"\\";
   if(clash)label=L"[!]  "+label;
   item.item.pszText=label.data();++nodes;
   return TreeView_InsertItem(tree,&item);
  };
  auto root=direct?TVI_ROOT:insert(TVI_ROOT,nameSafety::label(plan.top,plan.folder),plan.folder,conflict);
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
    bool clash=direct&&!depth&&batch.conflicts.contains(destination.parent_path()/leaf);
    if(end==path.npos&&!e.dir){
     insert(parent,nameSafety::label(leaf,false)+L"     "+sizeText(e.size),false,clash);break;
    }
    auto [it,added]=folders.try_emplace({parent,leaf},nullptr);
    if(added)it->second=insert(parent,leaf,true,clash);
    parent=it->second;
    if(!parent||end==path.npos)break;
    path.remove_prefix(end+1);
   }
  }
  return false;
 }
 void selectPolicy(HWND w){
  auto n=SendDlgItemMessageW(w,2116,CB_GETCURSEL,0,0);
  batch.choice=n==2&&replaceable?Replace:n==1?Skip:Keep;
  SetDlgItemTextW(w,2112,batch.choice==Replace?tr(L"如选替换，原件会留在同一目录，后缀为 .panZip.bak"):
    batch.choice==Skip?tr(L"跳过同名文件和整个同名文件夹，保留原压缩包。"):tr(L"保留两份会给新项目自动编号。"));
  SetDlgItemTextW(w,IDOK,batch.choice==Replace?tr(L"替换并备份"):tr(L"解压"));
 }
 void refresh(HWND w){
  auto tree=GetDlgItem(w,2111);
  TreeView_DeleteAllItems(tree);
  SetDlgItemTextW(w,2110,nameSafety::visible((direct?destination.parent_path():destination).native()).c_str());
  auto clashes=direct?batch.conflicts.size():size_t(conflict);
  S counts;
  if(local)counts=tr(L"新建 ")+to_wstring((direct?targets:1)-clashes)+L"     [!] "+tr(L"同名 ")+to_wstring(clashes);
  SetDlgItemTextW(w,2115,counts.c_str());
  bool batchChoice=direct&&clashes;
  ShowWindow(GetDlgItem(w,2116),batchChoice?SW_SHOW:SW_HIDE);
  ShowWindow(GetDlgItem(w,IDNO),!direct&&conflict&&!plan.folder?SW_SHOW:SW_HIDE);
  SetDlgItemTextW(w,IDOK,!direct&&conflict?tr(L"保留两份"):tr(L"解压"));
  if(batchChoice){
   SendDlgItemMessageW(w,2116,CB_SETCURSEL,0,0);
   selectPolicy(w);
  }else if(!direct&&conflict)
   SetDlgItemTextW(w,2112,plan.folder?tr(L"已有同名项目。保留两份会新建编号文件夹，不合并内容。"):
                               tr(L"已有同名项目。保留两份会给新文件编号。"));
  else SetDlgItemTextW(w,2112,direct?tr(L"直接解压到所选位置，不另建外层文件夹。"):summary(archive,selected).c_str());
  SetDlgItemTextW(w,2113,fill(tree)?tr(L"仅预览部分目录和文件。"):L"");
 }
};
inline INT_PTR CALLBACK reviewProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 try{
  if(msg==WM_INITDIALOG){
   auto& r=*reinterpret_cast<Review*>(b);
   SetWindowLongPtrW(w,GWLP_USERDATA,b);
   appearance::dialog(w);
   auto tree=GetDlgItem(w,2111);
   if(appearance::dark){
    TreeView_SetBkColor(tree,appearance::surface);TreeView_SetTextColor(tree,appearance::text);
    TreeView_SetLineColor(tree,appearance::muted);
   }
   TreeView_SetItemHeight(tree,appearance::scale(w,24));
   if(r.prepare()){
    ShowWindow(GetDlgItem(w,2114),SW_SHOW);
    for(auto label:{tr(L"保留两份"),tr(L"跳过")})
     SendDlgItemMessageW(w,2116,CB_ADDSTRING,0,(LPARAM)label);
    if(r.replaceable)SendDlgItemMessageW(w,2116,CB_ADDSTRING,0,(LPARAM)tr(L"替换并备份"));
   }
   r.refresh(w);
   return TRUE;
  }
  if(msg==WM_CLOSE){EndDialog(w,IDCANCEL);return TRUE;}
  if(msg==WM_COMMAND){
   auto r=reinterpret_cast<Review*>(GetWindowLongPtrW(w,GWLP_USERDATA));
   if(!r)return FALSE;
   int id=LOWORD(a);
   if(id==2114&&HIWORD(a)==BN_CLICKED&&r->targets){
    r->direct=IsDlgButtonChecked(w,id)==BST_CHECKED;
    r->refresh(w);return TRUE;
   }
   if(id==2116&&HIWORD(a)==CBN_SELCHANGE&&r->direct){r->selectPolicy(w);return TRUE;}
   if(id==IDOK||id==IDNO||id==IDCANCEL||id==IDRETRY){
    EndDialog(w,id==IDOK&&r->conflict&&!r->direct?IDYES:id);return TRUE;
   }
  }
 }catch(...){EndDialog(w,-1);return TRUE;}
 return FALSE;
}
inline int review(HWND owner,const Archive& a,const vector<int>& selected,const P& parent,const Plan& plan,bool preview,Policy* policy=nullptr){
 auto dest=parent/plan.top;
 bool local=uiPath::local(parent);
 WIN32_FILE_ATTRIBUTE_DATA existing{};
 if(policy)*policy={};
 auto extended=ioPath(dest);
 bool conflict=local&&outputFiles::attributes(extended,existing);
 bool known=local&&(conflict||GetLastError()==ERROR_FILE_NOT_FOUND);
 if(!preview&&!conflict)return IDOK;
 Review r{a,selected,plan,dest,conflict};
 r.local=known&&policy;
 int answer=int(DialogBoxParamW(appInst,MAKEINTRESOURCEW(160),owner,reviewProc,(LPARAM)&r));
 check(answer!=-1,tr(L"无法打开重名处理窗口。"));
 if(policy){
  if(answer==IDYES)policy->conflicts[dest]={};
  else if(answer==IDOK&&r.direct)*policy=std::move(r.batch);
 }
 return answer;
}
} // namespace extractionUI
