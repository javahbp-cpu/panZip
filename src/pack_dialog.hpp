#pragma once
#include "pack_comment.hpp"
#include "pack_volume.hpp"
namespace packing {
enum {Name=1400,Folder,Browse,Format,Level,Hint,Recommend,Separate,Remember,More,Summary,
      VolumeLabel,Volume,Encrypt=1414,VolumeHint,SavedLabel,Preview,DateTime,Comment,DateHint,Verify};
constexpr unsigned levels[]={0,1,3,5,7,9};
constexpr wchar_t prefName[]=L"Compression1";
struct Choice{
 S suffix=L".zip";unsigned level=3;
};
Choice preference(){
 wchar_t buf[40]{};DWORD bytes=sizeof(buf);
 if(RegGetValueW(HKEY_CURRENT_USER,menu::settings,prefName,RRF_RT_REG_SZ,nullptr,buf,&bytes)==ERROR_SUCCESS){
  S value=buf;
  for(auto& f:saveFormats(false))for(auto level:levels)
   if(value==S(f.suffix)+L"|"+to_wstring(level))return {f.suffix,level};
 }
 return {};
}
void remember(Choice choice,bool enabled){
 S value=enabled?choice.suffix+L"|"+to_wstring(choice.level):L"";
 // 只记录格式和等级，密码、分卷和上次目录都不写入偏好设置。
 if(choice.suffix==L".exe")value.clear();
 RegSetKeyValueW(HKEY_CURRENT_USER,menu::settings,prefName,REG_SZ,value.c_str(),DWORD((value.size()+1)*sizeof(wchar_t)));
}
struct Suggestion{Choice choice;S reason;};
Suggestion suggest(const vector<P>& files,bool secure){
 bool media=true,text=true,script=true;
 for(auto& p:files){
  S token=L"|"+lower(p.extension().wstring())+L"|";
  media&=wstring_view(L"|.jpg|.jpeg|.png|.webp|.heic|.mp3|.mp4|.mkv|.mov|.zip|.rar|.7z|.gz|").find(token)!=S::npos;
  text&=wstring_view(L"|.txt|.log|.csv|.sql|.xml|.json|.md|.java|.js|.cpp|.go|.py|").find(token)!=S::npos;
  script&=token==L"|.sh|";
 }
 if(media)return {{L".zip",0},tr(L"推荐 ZIP 仅打包，节省时间")};
 if(text)return {{L".7z",5},tr(L"推荐 7Z 标准压缩，文本更小")};
 if(script&&!secure)return {{L".tar.gz",3},tr(L"推荐 TAR.GZ，方便在 Linux 上使用")};
 return {{},tr(L"推荐 ZIP 快速压缩，方便分享")};
}
inline S stem(const P& path){
 S name=fs::is_directory(path)?path.filename().wstring():path.stem().wstring();
 return safePath(name)?name:L"Archive";
}
inline S dateSuffix(){
 SYSTEMTIME t{};GetLocalTime(&t);
 wchar_t stamp[24]{};
 swprintf(stamp,size(stamp),L"_%04u%02u%02u_%02u%02u%02u",t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond);
 return stamp;
}
inline P datedName(const P& path,const S& stamp,bool split=false){
 if(stamp.empty())return path;
 auto name=path.filename().wstring(),ext=archiveSuffix(path);
 name.resize(name.size()-ext.size());
 // 分卷需为 .001 等后缀留空间。极长文件重名时把编号放到日期前，保留完整的时间。
 auto leaf=fitName(name,stamp+ext+(split?L".001":L""));
 if(split)leaf.resize(leaf.size()-4);
 auto result=path.parent_path()/leaf;
 if(!split&&leaf.size()>248&&fs::exists(ioPath(result)))return availableName(path.parent_path(),name,stamp+ext,2);
 return result;
}
struct Plan{P dest;PackOptions options;Key key;bool separate=false;S stamp;};
struct Dialog{
 int px(int n)const{return appearance::scale(w,n);}
 const vector<P>& files;
 bool secure=false,separate=false,expanded=false;
 bool levelsReady=false,hadStore=false,hadLevel=false;
 HWND w=nullptr;
 Plan plan;
 CommentDialog comment;
 Suggestion suggestion;
 shared_ptr<VolumeEstimate> estimate;
 jthread scan;
 const vector<SaveFormat>& formats()const{return saveFormats(secure);}
 HWND control(int id){return GetDlgItem(w,id);}
 bool checked(int id){return IsDlgButtonChecked(w,id)==BST_CHECKED;}
 int selection(int id){return int(SendDlgItemMessageW(w,id,CB_GETCURSEL,0,0));}
 void select(int id,int n){SendDlgItemMessageW(w,id,CB_SETCURSEL,n,0);}
 S suffix(){return formats().at(selection(Format)).suffix;}
 bool canSplit(){return suffix()==L".zip"||suffix()==L".7z";}
 bool adjustable(){auto ext=suffix();return ext!=L".tar"&&ext!=L".iso"&&ext!=L".lzh";}
 bool singleOnly(const S& ext){return ext==L".gz"||ext==L".bz2"||ext==L".xz";}
 void layout(){
  // 使用资源里的对话框单位，收起时只移动底部按钮。
  RECT r{0,0,325,expanded?253L:192L};MapDialogRect(w,&r);
  RECT window,client;GetWindowRect(w,&window);GetClientRect(w,&client);
  int h=r.bottom+(window.bottom-window.top)-client.bottom;
  // 展开时尽量保留窗口位置，同时让底部按钮留在工作区内。
  MONITORINFO monitor{sizeof(monitor)};
  LONG y=window.top;
  if(expanded&&GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONULL),&monitor))
   y=max(monitor.rcWork.top,min(y,monitor.rcWork.bottom-h));
  SetWindowPos(w,nullptr,window.left,y,window.right-window.left,h,SWP_NOZORDER|SWP_NOACTIVATE);
  for(int id:{VolumeLabel,Volume,Encrypt,VolumeHint,SavedLabel})ShowWindow(control(id),expanded?SW_SHOW:SW_HIDE);
  for(int id=1100;id<=1104;id++)ShowWindow(control(id),expanded?SW_SHOW:SW_HIDE);
  for(int id:{int(Comment),int(DateHint),IDOK,IDCANCEL}){
   RECT area{id==Comment?12L:id==DateHint?83L:id==IDOK?193L:261L,(expanded?229L:168L)+(id==DateHint?4L:0L),0,0};
   MapDialogRect(w,&area);
   SetWindowPos(control(id),nullptr,area.left,area.top,0,0,SWP_NOZORDER|SWP_NOSIZE);
  }
  SetDlgItemTextW(w,More,expanded?tr(L"密码与分卷  ▴"):tr(L"密码与分卷  ▾"));
 }
 unsigned level(){
  int i=selection(Level);
  return i<0?3:unsigned(SendDlgItemMessageW(w,Level,CB_GETITEMDATA,i,0));
 }
 void setLevel(unsigned desired){
  int fallback=0;
  for(int i=0;i<SendDlgItemMessageW(w,Level,CB_GETCOUNT,0,0);i++){
   auto value=unsigned(SendDlgItemMessageW(w,Level,CB_GETITEMDATA,i,0));
   if(value==desired){select(Level,i);return;}
   if(value==3)fallback=i;
  }
  select(Level,fallback);
 }
 void loadLevels(){
  bool store=canSplit(),custom=adjustable();
  if(levelsReady&&hadStore==store&&hadLevel==custom)return;
  unsigned desired=level();
  SendDlgItemMessageW(w,Level,CB_RESETCONTENT,0,0);
  const wchar_t* labels[]={tr(L"仅打包"),tr(L"最快"),tr(L"快速"),tr(L"标准"),tr(L"高压缩"),tr(L"极限")};
  for(size_t i=0;i<size(levels);i++){
   if((!store&&!levels[i])||(!custom&&levels[i]!=3))continue;
   int n=int(SendDlgItemMessageW(w,Level,CB_ADDSTRING,0,(LPARAM)(custom?labels[i]:tr(L"格式默认"))));
   SendDlgItemMessageW(w,Level,CB_SETITEMDATA,n,levels[i]);
  }
  levelsReady=true;hadStore=store;hadLevel=custom;
  setLevel(desired);
 }
 S estimateHint(DWORD volume,bool each){
  if(!volume)return tr(L"可自填，纯数字按 MiB 算");
  if(volume==MAXDWORD)return tr(L"请填正整数，如 25 MB");
  if(!estimate){
   estimate=make_shared<VolumeEstimate>();
   // 同一批文件只统计一次。切换大小或分别压缩时直接按已有结果重新计算。
   try{
    scan=jthread([stats=estimate,paths=files,window=w](stop_token stop){
     bool ok=false;
     try{ok=stats->measure(paths,stop);}catch(...){}
     if(!ok)stats->sizes.clear();
     stats->ready=true;
     if(!stop.stop_requested())PostMessageW(window,estimateReady,0,0);
    });
   }catch(...){estimate->ready=true;}
  }
  if(!estimate->ready)return tr(L"正在估算卷数…");
  if(estimate->sizes.empty())return tr(L"暂时无法估算卷数");
  PackOptions options;options.setVolume(volume);
  auto n=estimate->count(options.volumeBytes(),each);
  return tr(L"按原始大小约 ")+to_wstring(n)+tr(L" 卷");
 }
 void refresh(){
  bool split=canSplit(),encrypt=checked(Encrypt);
  loadLevels();
  bool each=checked(Separate);
  ShowWindow(control(Name),each?SW_HIDE:SW_SHOW);
  ShowWindow(control(Preview),each?SW_SHOW:SW_HIDE);
  if(each){
   auto sample=stem(files.front());
   size_t limit=plan.stamp.empty()?22:10;
   if(sample.size()>limit)sample=sample.substr(0,limit-IS_HIGH_SURROGATE(sample[limit-1]))+L"…";
   auto msg=tr(L"生成 ")+to_wstring(files.size())+tr(L" 个包，例如 ")+sample+plan.stamp+suffix();
   SetDlgItemTextW(w,Preview,msg.c_str());
  }
  SetDlgItemTextW(w,DateHint,plan.stamp.c_str());
  auto volume=parseVolume(field(control(Volume)));
  bool volumeSet=volume!=0;
  bool conflict=!split&&(encrypt||volumeSet);
  bool canComment=(suffix()==L".zip"||suffix()==L".zipx")&&!encrypt&&!volumeSet;
  bool noteConflict=!comment.value.empty()&&!canComment;
  EnableWindow(control(Comment),canComment||noteConflict);
  SetDlgItemTextW(w,Comment,comment.value.empty()?tr(L"添加注释…"):tr(L"已加注释…"));
  EnableWindow(control(Level),adjustable());
  EnableWindow(control(Encrypt),!secure&&(split||encrypt));
  EnableWindow(control(Volume),split||volumeSet);
  SetDlgItemTextW(w,VolumeHint,split?estimateHint(volume,each).c_str():tr(L"仅 ZIP 和 7Z 可分卷"));
  EnableWindow(control(More),split||conflict||expanded);
  EnableWindow(control(IDOK),!conflict&&!noteConflict&&volume!=MAXDWORD);
  if(conflict&&!expanded){expanded=true;layout();}
  for(int id=1100;id<=1104;id++)EnableWindow(control(id),encrypt&&split);
  EnableWindow(control(Remember),suffix()!=L".exe");
  S summary=split?(encrypt?(suffix()==L".zip"?L"ZIP · AES-256":tr(L"7Z · 加密文件名")):tr(L"不加密")):tr(L"仅 ZIP 和 7Z 支持");
  if(split)summary+=!volume?tr(L"   ·   不分卷"):volume==MAXDWORD?tr(L"   ·   请检查分卷大小"):L"   ·   "+volumeLabel(volume)+tr(L" / 卷");
  if(conflict)summary=tr(L"请改用 ZIP 或 7Z，或清除加密和分卷");
  if(noteConflict)summary=tr(L"请选「本次不加」，或用未加密的单卷 ZIP / ZIPX");
  SetDlgItemTextW(w,Summary,summary.c_str());
  auto& choice=suggestion.choice;
  bool matched=choice.suffix==suffix()&&choice.level==level();
  SetDlgItemTextW(w,Recommend,matched?tr(L"已采用"):tr(L"采用推荐"));
  EnableWindow(control(Recommend),!matched);
 }
 void formatChanged(){
  auto name=field(control(Name));
  if(!name.empty()&&safePath(name)&&name.find(L'\\')==S::npos){
   auto fixed=saveName(name,formats(),selection(Format)+1,false);
   SetDlgItemTextW(w,Name,fixed.c_str());
  }
  refresh();
 }
 void chooseFormat(const Choice& choice){
  select(Format,0);
  for(size_t i=0;i<formats().size();++i)if(choice.suffix==formats()[i].suffix)select(Format,int(i));
  loadLevels();setLevel(choice.level);
  formatChanged();
 }
 void typedName(){
  if(checked(Separate))return;
  auto ext=lower(archiveSuffix(field(control(Name))));
  for(size_t i=0;i<formats().size();++i)if(ext==formats()[i].suffix){select(Format,int(i));refresh();break;}
 }
 void init(HWND window){
  w=window;auto& first=files.front();
  S title=tr(L"新建压缩包  -  ")+(files.size()==1?first.filename().wstring():to_wstring(files.size())+tr(L" 个项目"));
  SetWindowTextW(w,title.c_str());
  S base=files.size()>1?first.parent_path().filename().wstring():stem(first);
  if(!safePath(base))base=L"Archive";
  SetDlgItemTextW(w,Name,fitName(base,L".zip").c_str());SetDlgItemTextW(w,Folder,first.parent_path().c_str());
  for(auto& f:formats())SendDlgItemMessageW(w,Format,CB_ADDSTRING,0,(LPARAM)tr(f.label));
  for(int id:{int(Format),int(Level),int(Volume),1100})SendDlgItemMessageW(w,id,CB_SETITEMHEIGHT,WPARAM(-1),px(22));
  for(int id:{int(Name),int(Folder),1101,1103})
   SendDlgItemMessageW(w,id,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(5),px(5)));
  volumeChoices(control(Volume));
  for(int id:{1101,1103})SendDlgItemMessageW(w,id,EM_SETLIMITTEXT,512,0);
  CheckDlgButton(w,Encrypt,secure?BST_CHECKED:BST_UNCHECKED);
  CheckDlgButton(w,Separate,separate?BST_CHECKED:BST_UNCHECKED);
  ShowWindow(control(Separate),files.size()>1?SW_SHOW:SW_HIDE);
  suggestion=suggest(files,secure);
  SetDlgItemTextW(w,Hint,suggestion.reason.c_str());
  auto initial=preference();
  if(singleOnly(initial.suffix)&&(files.size()!=1||fs::is_directory(first)))initial={};
  wchar_t saved[40]{};DWORD bytes=sizeof(saved);
  if(RegGetValueW(HKEY_CURRENT_USER,menu::settings,prefName,RRF_RT_REG_SZ,nullptr,saved,&bytes)!=ERROR_SUCCESS||*saved)
   CheckDlgButton(w,Remember,BST_CHECKED);
  chooseFormat(initial);expanded=secure;
  if(expanded)fillCredentials(control(1100));
  layout();
  SetFocus(control(separate?Folder:Name));
  if(!separate)SendDlgItemMessageW(w,Name,EM_SETSEL,0,base.size());
 }
 void accept(){
  typedName();
  auto name=field(control(Name));
  bool each=checked(Separate);
  check(each||(safePath(name)&&name.find(L'\\')==S::npos),tr(L"请填写有效的压缩包文件名。"));
  P dir=field(control(Folder));
  check(dir.is_absolute()&&fs::is_directory(dir),tr(L"请选择已有的保存目录。"));
  auto ext=suffix();
  if(singleOnly(ext))check((each||files.size()==1)&&all_of(files.begin(),files.end(),[](auto& p){return fs::is_regular_file(p);}),
                         tr(L"这种格式只能压缩单个文件。压缩文件夹请选择 TAR.GZ、TAR.BZ2 或 TAR.XZ。"));
  auto volume=parseVolume(field(control(Volume)));
  check(volume!=MAXDWORD,tr(volumeError));
  bool encrypt=checked(Encrypt);
  check(canSplit()||(!encrypt&&!volume),tr(L"请改用 ZIP 或 7Z，或先取消加密并清空分卷大小。"));
  check(comment.value.empty()||((ext==L".zip"||ext==L".zipx")&&!encrypt&&!volume),
        tr(L"注释仅适用于未加密、不分卷的 ZIP 或 ZIPX。"));
  Key key;
  if(encrypt){
   key=make_shared<Secret>();key->value=field(control(1101));Secret again;again.value=field(control(1103));
   check(!key->value.empty()&&key->value==again.value,tr(L"请输入密码，并确认两次输入一致。"));
   if(ext==L".zip")check(all_of(key->value.begin(),key->value.end(),[](wchar_t c){return c>=32&&c<=126;}),tr(L"ZIP 密码仅支持可打印的 ASCII 字符。中文密码请改用 7Z。"));
  }
  if(ext==L".exe"&&MessageBoxW(w,tr(L"创建可执行的自解压文件？请仅打包可信内容。"),tr(L"自解压"),MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
  unsigned level=this->level();
  if(!level&&!canSplit())throw S(tr(L"仅打包适用于 ZIP 和 7Z，请选择其他压缩等级。"));
  P dest=dir/(each?P(L"Archive"+ext):saveName(name,formats(),selection(Format)+1,false));
  check(lower(archiveSuffix(dest))==ext,tr(L"文件名和压缩格式不一致，请更换文件名。"));
  plan={dest,{level,0,comment.value,checked(Verify)},key,each,plan.stamp};
  plan.options.setVolume(volume);
  if(ext!=L".exe")remember({ext,level},checked(Remember));
  EndDialog(w,IDOK);
 }
 void command(int id,int event){
  if(id==IDCANCEL){EndDialog(w,0);return;}
  if(id==IDOK){if(IsWindowEnabled(control(IDOK)))accept();return;}
  if(id==Browse){
   auto folder=pickFolder(tr(L"选择保存目录"),field(control(Folder)),w);
   if(!folder.empty())SetDlgItemTextW(w,Folder,folder.c_str());
  }else if(id==Name&&event==EN_KILLFOCUS)typedName();
  else if(id==Format&&event==CBN_SELCHANGE)formatChanged();
  else if(id==Recommend)chooseFormat(suggestion.choice);
  else if(id==DateTime){plan.stamp=checked(DateTime)?dateSuffix():S{};refresh();}
  else if(id==Comment){
   auto rc=DialogBoxParamW(appInst,MAKEINTRESOURCEW(138),w,CommentDialog::proc,(LPARAM)&comment);
   check(rc!=-1,tr(L"无法打开注释窗口。"));refresh();
  }
  else if(id==Encrypt){refresh();if(checked(Encrypt))SetFocus(control(1101));}
  else if(id==Volume&&(event==CBN_SELCHANGE||event==CBN_EDITCHANGE)){
   // CBN_SELCHANGE 发出时可编辑组合框的文本尚未切换。
   if(event==CBN_SELCHANGE)select(Volume,selection(Volume));
   refresh();
  }
  else if(id==Separate||(id==Level&&event==CBN_SELCHANGE))refresh();
  else if(id==More){
   expanded=!expanded;
   if(expanded&&SendDlgItemMessageW(w,1100,CB_GETCOUNT,0,0)==0)fillCredentials(control(1100));
   layout();
  }else if(id>=1100&&id<=1104)passwordControl(w,MAKEWPARAM(id,event),true);
 }
};
inline INT_PTR CALLBACK dialogProc(HWND w,UINT msg,WPARAM a,LPARAM b){
 auto d=(Dialog*)GetWindowLongPtrW(w,GWLP_USERDATA);
 try{
  if(msg==WM_INITDIALOG){appearance::dialog(w);d=(Dialog*)b;SetWindowLongPtrW(w,GWLP_USERDATA,b);d->init(w);return FALSE;}
  if(!d)return FALSE;
  if(msg==estimateReady){d->refresh();return TRUE;}
  if(msg==WM_DESTROY&&d->scan.joinable()){
   // 网络共享可能仍在等待文件属性，关闭窗口不等待 I/O。后台不引用对话框对象。
   d->scan.request_stop();d->scan.detach();
  }
  if(msg==WM_CTLCOLORSTATIC){
   int id=GetDlgCtrlID((HWND)b);
   if(id==Hint||id==VolumeHint||(id==Summary&&IsWindowEnabled(d->control(IDOK)))){
    auto bg=GetSysColor(COLOR_3DFACE);
    if(bg==RGB(240,240,240)&&GetSysColor(COLOR_WINDOWTEXT)==RGB(0,0,0)){
     SetBkColor((HDC)a,bg);SetTextColor((HDC)a,RGB(75,85,95));
     return (INT_PTR)GetSysColorBrush(COLOR_3DFACE);
    }
   }
  }
  if(msg==WM_CLOSE){EndDialog(w,0);return TRUE;}
  if(msg==WM_COMMAND){d->command(LOWORD(a),HIWORD(a));return TRUE;}
 }catch(...){warning(failure(),w);}
 return FALSE;
}
} // namespace packing
