#include "extras.hpp"
#include <windowsx.h>
#include "associations.hpp"
#include "help_dialog.hpp"
enum {OPEN=10,EXTRACT,NEWZIP,ADD_DIR,TEST,VIEW,SCAN,MORE,CHOSEN,COMPAT,VAULT,ADV,ADV_DIR,BATCH,BTEST,REVEAL,CLEAR,HOME,FINDITEM,CANCELJOB,CLOSEAPP,ABOUT,CPAUTO,CPGB,CPUTF,CPJP,CP18030,CPPREVIEW,QUICK,HELPDOC,LICENSES,SHELLMENU,RECOVER,ARCHIVE_ADD,ARCHIVE_RENAME,ARCHIVE_DELETE,ARCHIVE_EDIT,COMMENT,SECURE_FILES,SECURE_DIR,UNLOCK,SCANNED,ARCHIVE_MENU,OFFICE_EDIT,ZIP_THREADS,AUTO_UPDATE,CHECK_UPDATE,CROSS_SEARCH,TASK_CENTER=120,CUSTOM_MENU,ASSOCIATIONS,MENU_CHECK,UNDO_EXTRACT,COMPARE,THUMBNAILS=126,CHECKSUM,COPYFILES=700,COPYPATHS,PASTEFILES,ANALYZE,DUPLICATES,RECENTS,TOOLBAR,EXTRACTION_TOOLS,NESTED};
constexpr int THREAD_BASE=600,LANG_MENU=770,LANG_BASE=771;
inline constexpr LPCWSTR languageLabels[]={L"",L"语言 / Language",L"語言 / Language",L"Language",L"言語 / Language",
 L"언어 / Language",L"Sprache / Language",L"Langue / Language",L"Idioma / Language",L"Idioma / Language",L"Язык / Language"};
static_assert(size(languageLabels)==size(i18n::names));
constexpr UINT FINISHED=WM_APP+42, FirstPage=WM_APP+44, RarPassword=WM_APP+93;
struct KeyRequest{const P& path;Key result;BatchPasswords* batch=BatchPasswords::active;};
atomic<KeyRequest*> pendingRarKey=nullptr;
int dpi=96;
// PMv2 系统按窗口获取 DPI，旧 Windows 沿用系统缩放。
int screenDpi(){
 auto dc=GetDC(nullptr);if(!dc)return 96;
 int value=GetDeviceCaps(dc,LOGPIXELSX);ReleaseDC(nullptr,dc);return value>0?value:96;
}
int px(int n){return MulDiv(n,dpi,96);}
HFONT body,small,big;
map<S,int> iconCache;
void rebuildFonts(HWND w){
 auto font=[](int n,int weight=400){return CreateFontW(-px(n),0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");};
 auto oldBody=body,oldSmall=small,oldBig=big;
 body=font(14);small=font(13);big=font(21,600);
 for(auto child=GetWindow(w,GW_CHILD);child;child=GetWindow(child,GW_HWNDNEXT))
  SendMessageW(child,WM_SETFONT,(WPARAM)(GetDlgCtrlID(child)==61?small:body),FALSE);
 for(auto old:{oldBody,oldSmall,oldBig})if(old)DeleteObject(old);
}
constexpr int listIconWidth=26,listRowHeight=30;
void resetIcons(){
 if(!listBox)return;
 auto images=ImageList_Create(px(listIconWidth),px(listRowHeight),ILC_COLOR32|ILC_MASK,8,8);
 if(!images)return;
 iconCache.clear();
 auto old=ListView_SetImageList(listBox,images,LVSIL_SMALL);
 if(old)ImageList_Destroy(old);
}
// 同一扩展名只绘制一次。常见文档用不同的轮廓和符号区分，其余仍用系统图标。
int archiveIcon(HIMAGELIST icons,const S& ext,bool folder){
 bool table=ext==L".csv"||ext==L".xls"||ext==L".xlsx";
 bool image=ext==L".png"||ext==L".jpg"||ext==L".jpeg"||ext==L".webp"||ext==L".bmp";
 bool pdf=ext==L".pdf",doc=ext==L".doc"||ext==L".docx",plain=ext==L".txt"||ext==L".md";
 SHFILEINFOW fi{};
 if(!table&&!image&&!pdf&&!doc&&!plain&&
    !SHGetFileInfoW(folder?L"folder":(L"file"+ext).c_str(),folder?FILE_ATTRIBUTE_DIRECTORY:FILE_ATTRIBUTE_NORMAL,
                    &fi,sizeof(fi),SHGFI_ICON|SHGFI_SMALLICON|SHGFI_USEFILEATTRIBUTES))return -1;
 auto screen=GetDC(nullptr),dc=CreateCompatibleDC(screen);
 auto bitmap=CreateCompatibleBitmap(screen,px(listIconWidth),px(listRowHeight));
 int index=-1;
 if(dc&&bitmap){
  auto old=SelectObject(dc,bitmap);
  RECT r{0,0,px(listIconWidth),px(listRowHeight)};
  constexpr auto mask=RGB(255,0,255);
  FillRect(dc,&r,appearance::brush(dc,mask));
  if(fi.hIcon)DrawIconEx(dc,px(6),px(7),fi.hIcon,px(16),px(16),0,nullptr,DI_NORMAL);
  else{
   auto box=[&](int x,int y,int w,int h,COLORREF color){
    RECT rect{px(x+6),px(y+7),px(x+w+6),px(y+h+7)};
    FillRect(dc,&rect,appearance::brush(dc,color));
   };
   auto ink=table?RGB(22,134,103):pdf?RGB(206,68,61):image?RGB(85,117,183):doc?RGB(42,112,184):RGB(104,131,151);
   constexpr auto white=RGB(255,255,255);
   if(image){
    box(0,1,16,14,ink);box(1,2,14,11,RGB(215,234,249));box(3,4,3,3,white);
    for(int x=1;x<15;x++){
     int height=max(5-abs(x-5),8-abs(x-11));
     box(x,14-height,1,height,ink);
    }
   }else{
    box(2,0,9,16,ink);box(11,1,1,15,ink);box(12,2,1,14,ink);box(13,3,1,13,ink);
    box(3,1,7,3,white);box(3,4,10,11,white);
    if(table){
     for(int y:{5,9,13})box(4,y,8,1,ink);
     for(int x:{4,7,11})box(x,5,1,9,ink);
    }else if(pdf){
     box(0,6,13,8,ink);box(4,7,2,6,white);box(6,7,3,1,white);box(6,10,3,1,white);box(8,8,1,2,white);
    }else{
     box(5,6,6,1,ink);box(5,9,6,1,ink);box(5,12,4,1,ink);
    }
   }
  }
  SelectObject(dc,old);index=ImageList_AddMasked(icons,bitmap,mask);
 }
 if(bitmap)DeleteObject(bitmap);
 if(dc)DeleteDC(dc);
 ReleaseDC(nullptr,screen);if(fi.hIcon)DestroyIcon(fi.hIcon);
 return index;
}
HICON logo;
HICON loadLogo(int size){
 // 直接使用等像素的 DIB，首屏不必加载系统 PNG 解码器。
 auto dib=decodeResource(212);
 auto icon=CreateIconFromResourceEx(reinterpret_cast<BYTE*>(dib.data()),DWORD(dib.size()),TRUE,0x30000,size,size,0);
 return icon?icon:(HICON)LoadImageW(appInst,MAKEINTRESOURCEW(1),IMAGE_ICON,size,size,0);
}
HWND pathBar,statusLine,welcomeOpen,welcomeNew,welcomeSearch,welcomeTasks;
vector<HWND> buttons;
shared_ptr<Archive> current;
#include "archive_list.hpp"
ArchiveList archiveList;
FolderSizes* incomingSizes=nullptr;
auto& visible=archiveList.rows;
S folderPrefix;
bool busy=false,ascending=true,shellTask=false,closeAfterJob=false;
int sortKey=-1;
S status,action,updateNotice;
P lastResult;
#include "search_dialog.hpp"
#include "compare_dialog.hpp"
#include "task_dialog.hpp"
#include "pack_dialog.hpp"
#include "menu_dialog.hpp"
#include "extract_dialog.hpp"
#include "checksums.hpp"
#include "space_report.hpp"
ULONGLONG started;
// 总用时仍从任务开始计算。写入速度单独计时，排队或校验已有文件后重新取样。
struct TransferSpeed{
 U since=0,baseline=0;
 U sample(U now,U done,bool waiting){
  if(waiting){since=0;return 0;}
  if(!since||done<baseline){since=now;baseline=done;}
  return now>since?U((done-baseline)*1000./(now-since)):0;
 }
} transferSpeed;
struct DocumentEdit{
 shared_ptr<Stage> stage;
 P path;S name;
 fileIdentity::Stamp initial;
 P save(const Archive& archive,HANDLE opened)const{
  auto now=fileIdentity::info(opened);
  check(!now.directory(),tr(L"文档已被替换，不能写回。"));
  if(initial.same(now))return {};
  return modify(archive,Edit::Replace,{name},stage->path);
 }
};
struct Result{FolderSizes sizes;shared_ptr<archiveSpace::Report> report;shared_ptr<DocumentEdit> document;S msg,error,added,dragError;P path;shared_ptr<Archive> opened;shared_ptr<Preview> view;optional<checksums::Info> sums;afterExtract::Action after=afterExtract::Stay;};
void saveText(const Archive& a,const shared_ptr<Preview>& p,Result& out){
 // 只有写回本身失败才恢复草稿。原包已更新后，刷新目录失败不能再次提交。
 out.view=p;
 out.path=replaceText(a,p->entry,p->data);
 out.view.reset();out.msg=tr(L"已更新，原包备份");
 out.opened=make_shared<Archive>(inspect(a.file));
}
jthread task;
struct BrowseLocation{
 S filter;
 bool folder;
 int entry,top;
};
struct DirectoryRead{
 // 消息队列里只放序号。即使切换文件时消息迟到，首屏也随对应任务释放。
 WPARAM id=0;
 mutex guard;
 shared_ptr<Archive> pending,previous;
 vector<BrowseLocation> history,future;
 bool shown=false;
 S filter;
 bool folder=false;
 int order=-1;
 bool goHome=false;
 P next;
};
shared_ptr<DirectoryRead> reading;
bool browsing(){return reading&&reading->shown;}
S browseStatus(){return tr(L"正在读取其余目录，可先浏览和搜索前 ")+to_wstring(current->files.size())+tr(L" 项");}
resumeZip::Progress savedProgress;
atomic_bool resumable=false;
HWND child(LPCWSTR cls,LPCWSTR text,DWORD style,int id,DWORD ex=0){
   HWND c=CreateWindowExW(ex,cls,text,WS_CHILD|WS_VISIBLE|style,0,0,1,1,win,(HMENU)(INT_PTR)id,appInst,nullptr);
   SendMessageW(c,WM_SETFONT,(WPARAM)body,TRUE);return c;
}
void refresh(bool keepRows=false);
#include "archive_navigation.hpp"
#include "browse_options.hpp"
#include "thumbnails.hpp"
// 首页只创建可见控件，第一次打开压缩包时再准备列表和搜索框。
auto columnLabels(){
 return array<LPCWSTR,6>{tr(L"名称"),tr(L"原始大小"),tr(L"压缩后"),tr(L"修改时间"),tr(L"压缩方式"),tr(L"所在路径")};
}
// 系统提示文字在深色编辑框里对比度过低。输入和选区仍交给原生编辑框。
LRESULT CALLBACK searchHint(HWND w,UINT msg,WPARAM a,LPARAM b,UINT_PTR,DWORD_PTR){
 auto result=DefSubclassProc(w,msg,a,b);
 if((msg==WM_PAINT||msg==WM_PRINTCLIENT)&&appearance::dark&&GetFocus()!=w&&!GetWindowTextLengthW(w)){
  auto dc=msg==WM_PRINTCLIENT?(HDC)a:GetDC(w);
  if(!dc)return result;
  int saved=SaveDC(dc);
  RECT r{};GetClientRect(w,&r);
  FillRect(dc,&r,appearance::brush(dc,appearance::canvas));
  SelectObject(dc,body);SetTextColor(dc,appearance::muted);SetBkMode(dc,TRANSPARENT);
  r.left+=px(7);r.right-=px(3);
  DrawTextW(dc,tr(L"搜索包内文件  Ctrl+F"),-1,&r,DT_LEFT|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
  RestoreDC(dc,saved);if(msg!=WM_PRINTCLIENT)ReleaseDC(w,dc);
 }
 return result;
}
void archiveControls(){
  navigation::create();
  pathBar=child(L"EDIT",L"",ES_AUTOHSCROLL|ES_READONLY,58);
  query=child(L"EDIT",L"",ES_AUTOHSCROLL|WS_TABSTOP,59);
  SetWindowSubclass(query,searchHint,1,0);
  for(auto c:{query,pathBar}){
   SendMessageW(c,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(7),px(4)));
   if(appearance::dark)appearance::styleChild(c,0);
  }
  SendMessageW(query,EM_SETCUEBANNER,FALSE,(LPARAM)tr(L"搜索包内文件  Ctrl+F"));
  SendMessageW(pathBar,EM_SETCUEBANNER,TRUE,(LPARAM)tr(L"压缩包路径"));
  listBox=child(WC_LISTVIEWW,L"",LVS_REPORT|LVS_OWNERDATA|LVS_AUTOARRANGE|LVS_SHOWSELALWAYS|WS_TABSTOP,60);
  appearance::listColors(listBox,true);ListView_SetExtendedListViewStyle(listBox,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
  int col=0;for(auto name:columnLabels()){
   LVCOLUMNW c={};c.mask=LVCF_TEXT|LVCF_WIDTH|LVCF_FMT;c.pszText=(LPWSTR)name;c.cx=px(100);c.fmt=(col==1||col==2)?LVCFMT_RIGHT:col==3?LVCFMT_CENTER:LVCFMT_LEFT;ListView_InsertColumn(listBox,col,&c);col++;
  }
  resetIcons();
}
// 首页只保留一组操作。高度紧张时先让出图标的位置，提示仍能换行。
struct HomeLayout{
 int title,top;
 bool icon;
 static int step(){return DWORD(i18n::current())>=DWORD(i18n::Language::English)?212:160;}
 explicit HomeLayout(int height){
  int room=height-px(76);
  icon=room>=px(280);
  int lead=icon?px(84):0;
  int gap=clamp(room-px(85),px(72),px(85));
  title=px(42)+max(0,(room-lead-gap-px(82))/2)+lead;
  top=title+gap;
 }
};
// 翻译后的标题长短差异较大，每次布局只测量一遍可见的按钮。
auto translatedWidths(int width){
 array<int,CANCELJOB+1> widths{};
 auto dc=GetDC(win);auto old=SelectObject(dc,body);
 int total=0,room=max(0,width-px(36));
 for(auto button:buttons){
  int id=GetDlgCtrlID(button);
  if(!browseOptions::shown(id)||(id==CANCELJOB&&!busy))continue;
  auto text=field(button);SIZE size{};
  GetTextExtentPoint32W(dc,text.c_str(),int(text.size()),&size);
  widths[id]=max(px(52),int(size.cx)+px(12));total+=widths[id];
 }
 SelectObject(dc,old);ReleaseDC(win,dc);
 if(total>room)for(auto& n:widths)n=int(1LL*n*room/total);
 return widths;
}
int toolWidth(int width,int id){
 // 简繁中文的短标题采用等宽布局。
 int integrity=px(80),scanWidth=px(68);
 int room=width-px(5)-3*px(6)-px(8)-px(2)-integrity-scanWidth;
 int cancel=clamp(room-6*px(46),px(40),px(80));
 if(id==CANCELJOB)return cancel;
 if(id==TEST)return integrity;
 if(id==SCAN)return scanWidth;
 return clamp((room-(busy?cancel:0))/6,px(44),px(72));
}
SIZE arranged{};
void layout(){
 RECT rc;GetClientRect(win,&rc);int width=rc.right,height=rc.bottom;
 arranged={width,height};
 bool empty=!current;
 int x=px(5);
 bool translated=DWORD(i18n::current())>=DWORD(i18n::Language::English);
 auto widths=translated&&!empty?translatedWidths(width):array<int,CANCELJOB+1>{};
 for(auto b:buttons){int id=GetDlgCtrlID(b);int w=translated?widths[id]:toolWidth(width,id);
  if(empty){
   if(id!=MORE&&id!=CANCELJOB){ShowWindow(b,SW_HIDE);continue;}
   w=translated?px(136):px(82);
   MoveWindow(b,width-w-px(12)-(id==MORE&&busy?w+px(6):0),
              px(8),w,px(32),TRUE);
   ShowWindow(b,(id==MORE||busy)?SW_SHOW:SW_HIDE);continue;
  }
  if(!browseOptions::shown(id)){ShowWindow(b,SW_HIDE);continue;}
  if(id==NEWZIP||id==TEST||id==MORE)x+=px(6);
  MoveWindow(b,id==CANCELJOB?width-w-px(8):x,px(3),w,px(62),TRUE);
  if(id!=CANCELJOB)x+=w;
  ShowWindow(b,id==CANCELJOB?(busy?SW_SHOW:SW_HIDE):SW_SHOW);
 }
 for(auto c:{query,listBox})if(c)ShowWindow(c,empty?SW_HIDE:SW_SHOW);
 if(pathBar)navigation::arrange(width);
 for(auto c:{welcomeOpen,welcomeNew,welcomeSearch,welcomeTasks}){ShowWindow(c,empty?SW_SHOW:SW_HIDE);EnableWindow(c,!busy);}
 HomeLayout homeLayout(height);
 int i=0,step=px(homeLayout.step());
 for(auto c:{welcomeOpen,welcomeNew,welcomeSearch,welcomeTasks}){
  MoveWindow(c,width/2-step+px(6)+step*(i%2),homeLayout.top+(i<2?0:px(49)),step-px(12),px(i<2?39:33),TRUE);
  ++i;
 }
 if(listBox&&!empty){
  MoveWindow(query,width-px(185),px(80),px(171),px(20),TRUE);
  MoveWindow(listBox,0,px(109),width,height-px(141),TRUE);
  int widths[]={max(px(194),width*33/100),px(103),px(103),px(170),px(94),0};
  widths[5]=max(px(135),width-widths[0]-widths[1]-widths[2]-widths[3]-widths[4]-appearance::scrollWidth(dpi)-px(4));
  for(int i=0;i<6;i++)ListView_SetColumnWidth(listBox,i,widths[i]);
 }
 bool showBar=busy||updates::checker.downloading();
 thumbnails::arrange(width,height,showBar);
 MoveWindow(statusLine,px(12),height-px(25),width-px(showBar?240:thumbnails::available()?98:24),px(22),TRUE);
 if(showBar&&!progress){
  progress=child(PROGRESS_CLASSW,L"",PBS_SMOOTH,62);
  if(appearance::dark&&progress)appearance::styleChild(progress,0);
 }
 if(progress){
  if(showBar)MoveWindow(progress,width-px(214),height-px(21),px(200),px(10),TRUE);
  ShowWindow(progress,showBar?SW_SHOW:SW_HIDE);
 }
 InvalidateRect(win,nullptr,TRUE);
}
void setStatus(S s){status=s;SetWindowTextW(statusLine,s.c_str());}
vector<int> selection();
vector<int> expanded(vector<int> ids);
void listStatus(){
 if(busy)return;
 int count=current&&listBox?ListView_GetSelectedCount(listBox):0;
 if(count){
  auto ids=selection();if(ids.empty())return;
  FolderSizes::Count total;
  if(ids.size()==1)total=archiveList.stats(current->files.at(ids[0]),ids[0]);
  else for(int i:expanded(std::move(ids))){
   auto& e=current->files.at(i);if(!e.dir){total.bytes+=e.size;total.files++;}
  }
  setStatus(tr(L"选中 ")+to_wstring(count)+tr(L" 项    ")+to_wstring(total.files)+tr(L" 个文件    ")+sizeText(total.bytes));
 }
 else setStatus(!current?tr(L"就绪"):current->locked?tr(L"文件名已加密，点击解压后输入密码"):to_wstring(visible.size())+tr(L" 项     原始大小 ")+sizeText(current->bytes)+(current->seven?tr(L"     panZip 7Z 解码"):current->rar?tr(L"     panZip RAR 读取"):current->fast?tr(L"     ZIP 并行解压"):current->tar?tr(L"     流式解压"):current->native?tr(L"     直接读取"):tr(L"     兼容模式")));
}
// 虚拟列表按行号维护选择。排序只改变显示顺序，焦点和 Shift 选择起点也要跟随原条目。
bool sortingList=false;
void sortIndicator(){
 if(!listBox)return;
 auto header=ListView_GetHeader(listBox);
 for(int i=0;i<Header_GetItemCount(header);i++){
  HDITEMW item{};item.mask=HDI_FORMAT;
  if(!Header_GetItem(header,i,&item))continue;
  int fmt=(item.fmt&~(HDF_SORTUP|HDF_SORTDOWN))|(i==sortKey?(ascending?HDF_SORTUP:HDF_SORTDOWN):0);
  if(fmt!=item.fmt){item.fmt=fmt;Header_SetItem(header,i,&item);}
 }
}
void sortColumn(int key){
 if(!current)return;
 auto id=[](int row){return row>=0&&size_t(row)<visible.size()?visible[row]:-1;};
 int focus=id(ListView_GetNextItem(listBox,-1,LVNI_FOCUSED)),anchor=id(ListView_GetSelectionMark(listBox));
 size_t count=ListView_GetSelectedCount(listBox);
 vector<bool> chosen;
 if(count&&count<visible.size()){
  chosen.resize(current->files.size());
  for(int row=-1;(row=ListView_GetNextItem(listBox,row,LVNI_SELECTED))>=0;)chosen[visible[row]]=true;
 }
 ascending=sortKey!=key||!ascending;sortKey=key;sortIndicator();
 archiveList.update(current,field(query),!folderPrefix.empty(),sortKey,ascending);
 thumbnails::changed();
 sortingList=true;
 int active=-1,mark=-1;
 // 接近全选时先全选再取消少量例外，避免逐项重设数万行。
 bool majority=count>visible.size()/2;
 if(!chosen.empty())ListView_SetItemState(listBox,-1,majority?LVIS_SELECTED:0,LVIS_SELECTED);
 for(int i=0;i<int(visible.size());++i){
  int index=visible[i];
  if(!chosen.empty()&&chosen[index]!=majority)ListView_SetItemState(listBox,i,majority?0:LVIS_SELECTED,LVIS_SELECTED);
  if(index==focus)active=i;
  if(index==anchor)mark=i;
 }
 if(active>=0){
  ListView_SetItemState(listBox,active,LVIS_FOCUSED,LVIS_FOCUSED);
  ListView_EnsureVisible(listBox,active,FALSE);
 }
 ListView_SetSelectionMark(listBox,mark);sortingList=false;
 InvalidateRect(listBox,nullptr,FALSE);listStatus();
}
void refresh(bool keepRows){
 if(!listBox){if(!current){setStatus(tr(L"就绪"));return;}archiveControls();}
 S key=field(query);
 if(!current||key!=folderPrefix){
  if(current&&!busy&&!folderPrefix.empty()&&!navigation::restoring)navigation::remember(folderPrefix);
  folderPrefix.clear();
 }
 archiveList.update(current,std::move(key),!folderPrefix.empty(),sortKey,ascending,incomingSizes);
 thumbnails::changed();
 if(!keepRows){
  if(ListView_GetSelectedCount(listBox)){
   ListView_SetItemState(listBox,-1,0,LVIS_SELECTED|LVIS_FOCUSED);
  }else{
   int focus=ListView_GetNextItem(listBox,-1,LVNI_FOCUSED);
   if(focus>=0)ListView_SetItemState(listBox,focus,0,LVIS_FOCUSED);
  }
 }
 ListView_SetItemCountEx(listBox,(int)visible.size(),keepRows?LVSICF_NOSCROLL:0);InvalidateRect(listBox,nullptr,TRUE);
 SetWindowTextW(pathBar,current?current->file.c_str():L"");
 navigation::arrange(arranged.cx);
 listStatus();
}
void controls(){
 for(auto b:buttons){
  int i=GetDlgCtrlID(b);bool needs=i==EXTRACT||i==TEST||i==SCAN||i==VIEW||i==ARCHIVE_MENU;
  bool active=i==CANCELJOB?busy:!busy&&(!needs||current!=nullptr);
  if(i==OPEN&&reading)active=!cancelTask;
  EnableWindow(b,active);
 }
 if(listBox){EnableWindow(query,(!busy||browsing())&&current);EnableWindow(listBox,!busy||browsing());}
 if(!busy&&thumbnails::grid)InvalidateRect(listBox,nullptr,FALSE);
 layout();
}
S decoderTitle(const S& title){
 return decodeSandbox::legacy()?tr(L"【兼容模式 · 解码无沙箱保护】")+title:title;
}
void displayArchive(shared_ptr<Archive> a,int order=-1,const S& filter={},bool folder=false){
 navigation::history.clear();navigation::future.clear();
 current=std::move(a);sortKey=order;
 folderPrefix=folder?filter:S{};
 SetWindowTextW(win,decoderTitle(current?current->file.filename().wstring()+L"  -  panZip":L"panZip").c_str());
 if(query&&field(query)!=filter)SetWindowTextW(query,filter.c_str());else refresh();
 sortIndicator();
}
void showFirstPage(WPARAM id){
 if(!busy||!reading||reading->id!=id||cancelTask||reading->shown)return;
 shared_ptr<Archive> page;
 {lock_guard hold(reading->guard);page=std::move(reading->pending);}
 if(!page)return;
 reading->previous=current;reading->order=sortKey;
 reading->history=std::move(navigation::history);reading->future=std::move(navigation::future);
 if(query)reading->filter=field(query);
 reading->folder=!folderPrefix.empty();
 reading->shown=true;
 displayArchive(std::move(page));controls();
 setStatus(browseStatus());
}
void begin(S name,function<void(Result&)> fn){
 if(busy)return;
 cancelTask=false;doneBytes=0;totalBytes=0;workers=0;resumable=false;
 action=name;started=GetTickCount64();transferSpeed={started,0};
 // 启动前预留结果和错误消息。任务线程内存不足时仍能通知主窗口收尾。
 auto result=make_unique<Result>();result->error.reserve(64);
 task=jthread([fn=std::move(fn),background=thumbnails::suspend(),result=std::move(result)]()mutable{
  if(background.joinable())background.join();
  try{
   try{fn(*result);if(result->opened)result->sizes.build(result->opened->files);}
   catch(const bad_alloc&){throw;}
   catch(...){result->error=failure();}
  }catch(const bad_alloc&){result->error=tr(L"可用内存不足，请关闭一些程序后重试。");}
  if(PostMessageW(win,FINISHED,0,(LPARAM)result.get()))result.release();
 });
 busy=true;setStatus(name+L"…");
 if(!shellTask)controls();
 SendMessageW(progress,PBM_SETPOS,0,0);SetTimer(win,1,130,nullptr);
}
void command(int id);
void extractEntries(int id,vector<int> selected);
void load(P p,int cp=0);
vector<int> selection();
vector<int> expanded(vector<int> ids);
void copyArchiveFiles(shared_ptr<Archive>,vector<int>,vector<int>);
#include "drag_out.hpp"
#include "space_dialog.hpp"
void checksumFile(P file={}){
 if(file.empty()){
  auto files=choose(false,false,win,tr(L"选择要计算校验值的文件"));
  if(files.empty())return;
  file=files.front();
 }
 begin(tr(L"计算文件校验值"),[file](Result& r){r.sums=checksums::calculate(file);r.msg=tr(L"已计算文件校验值");});
}
void readPreview(shared_ptr<Archive> a,int i,bool editing,RECT frame={}){
 begin(tr(L"读取预览"),[a,i,editing,frame](Result& r){
  auto p=make_shared<Preview>();p->editing=editing;p->frame=frame;
  if(!editing)p->index=i;
  preview(*a,a->files[i],*p);
  r.view=std::move(p);
 });
}
void finish(Result* item){
 dragOut::state=dragOut::State::Idle;
 unique_ptr<Result> r(item);task.join();KillTimer(win,1);SendMessageW(progress,PBM_SETMARQUEE,FALSE,0);
 SetWindowLongPtrW(progress,GWL_STYLE,GetWindowLongPtrW(progress,GWL_STYLE)&~PBS_MARQUEE);busy=false;
 if(!cancelTask&&r->error.empty()&&r->dragError.empty()&&progress)SendMessageW(progress,PBM_SETPOS,100,0);
 if(shellTask){
  ShowWindow(win,SW_HIDE);
  if(!r->error.empty()&&!cancelTask&&r->error!=L"操作已取消")warning(r->error);
  DestroyWindow(win);return;
 }
 auto scan=std::move(reading);
 bool cancelled=cancelTask.exchange(false);
 bool closing=exchange(closeAfterJob,false);
 if(scan&&(cancelled||!r->opened||!r->error.empty())){
  // 首屏仅供浏览，取消或后续校验失败必须撤回；先回收旧任务，再打开新的文件。
  if(scan->shown){
   displayArchive(std::move(scan->previous),scan->order,scan->filter,scan->folder);
   navigation::history=std::move(scan->history);navigation::future=std::move(scan->future);
  }
  controls();
  if(closing){PostMessageW(win,WM_CLOSE,0,0);return;}
  if(scan->goHome){command(CLEAR);return;}
  if(!scan->next.empty()){load(std::move(scan->next));return;}
  if(cancelled){setStatus(tr(L"已取消读取"));return;}
 }else if(r->opened&&r->error.empty()){
  incomingSizes=&r->sizes;
  struct ResetSizes{~ResetSizes(){incomingSizes=nullptr;}} reset;
  if(scan)try{browseOptions::remember(r->opened->file);}catch(...){setStatus(tr(L"已打开，但没能保存最近记录"));}
  if(scan&&scan->shown){
   // 兼容引擎可能返回不同的顺序或文件名，只有首屏完全对应才沿用选中项。
   auto& all=r->opened->files;
   bool same=current->files.size()<=all.size()&&equal(current->files.begin(),current->files.end(),
      all.begin(),[](auto& a,auto& b){return a.name==b.name&&a.dir==b.dir&&a.size==b.size;});
   current=r->opened;refresh(same);
  }else if(!r->added.empty()){
   auto& files=r->opened->files;
   auto found=find_if(files.begin(),files.end(),[&](auto& e){return e.name==r->added;});
   // 写回后目录条目可能重排。按名字定位新项目，旧的行号不能复用。
   current=r->opened;
   for(auto& location:navigation::history)location.entry=-1;
   navigation::future.clear();
   navigation::show({folderPrefix,!folderPrefix.empty(),found==files.end()?-1:int(found-files.begin()),0});
  }else displayArchive(r->opened);
 }
 controls();
 // 结果已排队时仍可取消预览或外部编辑。写回失败的草稿必须交还用户。
 bool draft=r->view&&r->view->unsaved;
 if(closing&&!draft){PostMessageW(win,WM_CLOSE,0,0);return;}
 if(cancelled&&!draft&&(r->view||r->document)){setStatus(tr(L"已取消"));return;}
 if(!cancelled&&!r->dragError.empty()){
  listStatus();
  if(chooseAction(win,tr(L"拖出文件"),tr(L"没能拖到这个位置"),r->dragError.c_str(),
                  {{IDYES,tr(L"选择目录解压…")},{IDCANCEL,tr(L"取消")}})==IDYES)command(CHOSEN);
  return;
 }
 if(!r->error.empty()){
  setStatus(r->msg.empty()?action+tr(L"未完成"):r->msg);
  if(!draft){if(!cancelled&&r->error!=L"操作已取消")warning(r->error);return;}
  warning(r->error+tr(L"\n\n文本尚未写回。关闭提示后可复制编辑内容，或在关闭编辑窗口时重试保存。"));
 }
 if(r->report){listStatus();if(!cancelled)archiveSpace::show(*r->report);return;}
 if(!r->path.empty())lastResult=r->path;
 if(!r->msg.empty()){
  wchar_t t[60];swprintf(t,60,tr(L"   %.2f 秒   "),(GetTickCount64()-started)/1000.0);
  setStatus(r->msg+t+r->path.wstring());
 }
 if(!cancelled&&r->after!=afterExtract::Stay&&current&&!r->path.empty()){
  if(r->after==afterExtract::Open&&!uiPath::local(r->path)){
   begin(tr(L"打开解压位置"),[p=r->path](Result& done){afterExtract::openRemote(p);done.msg=tr(L"解压完成");done.path=p;});return;
  }
  auto a=current;
  bool recycled=afterExtract::apply(win,r->after,*a,r->path);
  if(recycled){command(CLEAR);setStatus(tr(L"解压完成，原包已移到回收站"));}
  if(afterExtract::shouldExit(r->after,recycled))PostMessageW(win,WM_CLOSE,0,0);
  return;
 }
 if(r->sums&&!cancelled){
  auto rc=DialogBoxParamW(appInst,MAKEINTRESOURCEW(114),win,checksums::dialog,(LPARAM)&*r->sums);
  check(rc!=-1,tr(L"无法打开文件校验窗口。"));
  if(rc==checksums::Another)checksumFile();
  return;
 }
 if(r->document){
  auto doc=r->document;auto a=current;
  check((INT_PTR)ShellExecuteW(win,L"open",doc->path.c_str(),nullptr,doc->path.parent_path().c_str(),SW_SHOWNORMAL)>32,tr(L"没有找到可以编辑该文档的应用。"));
  for(;;){
   auto answer=MessageBoxW(win,tr(L"保存并关闭文档后，点“确定”将文件写回压缩包，并保留原包备份。\n取消将保留临时副本，方便稍后继续编辑。"),tr(L"等待文档编辑"),MB_OKCANCEL|MB_ICONINFORMATION);
   if(answer==IDCANCEL){
    auto kept=doc->stage->path;doc->stage->path.clear();lastResult=kept;setStatus(tr(L"原包未变，文档副本保留在 ")+kept.wstring());return;
   }
   auto lock=make_shared<Handle>(fileIdentity::open(doc->path));
   if(lock->h==INVALID_HANDLE_VALUE){warning(tr(L"文档仍在使用或已被移走。请确认文件已保存并关闭。"));continue;}
   // 临时文档在核对、打包期间保持只读。无修订号时的内容核对也放到工作线程。
   begin(tr(L"写回文档"),[doc,a,lock](Result& out){
    try{
     out.path=doc->save(*a,*lock);lock->close();
     if(out.path.empty()){out.msg=tr(L"文档未变动，已保留原包。");return;}
     out.msg=tr(L"文档已写回，原包备份");out.opened=make_shared<Archive>(inspect(a->file));
    }catch(...){auto dir=doc->stage->path;doc->stage->path.clear();throw failure()+tr(L"\n文档副本保留在 ")+dir.wstring();}
   });return;
  }
 }
 if(r->view){
  listStatus();auto p=r->view;
  if(p->index>=0&&current){
   int row=ListView_GetNextItem(listBox,-1,LVNI_SELECTED);
   if(row>=0&&row<int(visible.size())&&visible[row]==p->index){
    p->prevRow=previewKeys::neighbor(*current,visible,row,-1);
    p->nextRow=previewKeys::neighbor(*current,visible,row,1);
   }
  }
  auto result=DialogBoxParamW(appInst,MAKEINTRESOURCEW(101),win,viewDlg,(LPARAM)p.get());
  if((result==2||result==3)&&!p->editing&&current&&!busy){
   int row=result==2?p->prevRow:p->nextRow;
   if(row>=0&&row<int(visible.size())){
    ListView_SetItemState(listBox,-1,0,LVIS_SELECTED|LVIS_FOCUSED);
    ListView_SetItemState(listBox,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
    ListView_SetSelectionMark(listBox,row);ListView_EnsureVisible(listBox,row,FALSE);
    readPreview(current,visible[row],false,p->frame);
   }
  }else if(result==1&&p->editing){
   auto a=current;
   begin(tr(L"保存文本"),[a,p](Result& out){saveText(*a,p,out);});
  }
 }
}
void load(P p,int cp){
 if(busy){
  if(reading&&!reading->goHome&&!closeAfterJob){reading->next=std::move(p);command(CANCELJOB);}
  return;
 }
 static WPARAM serial=0;
 auto scan=make_shared<DirectoryRead>();scan->id=++serial;reading=scan;
 try{
  begin(tr(L"读取目录"),[p,cp,scan](Result& r){
   BrowsePage first{[&](shared_ptr<Archive> page){
    {lock_guard hold(scan->guard);scan->pending=std::move(page);}
    PostMessageW(win,FirstPage,scan->id,0);
   }};
   r.opened=make_shared<Archive>(inspect(p,cp,{},&first));
  });
 }catch(...){reading.reset();throw;}
}
void packPlan(const vector<P>& src,const packing::Plan& plan,Result& r,bool openAfter=true){
 if(!plan.separate){
  auto file=packing::datedName(plan.dest,plan.stamp,plan.options.volumeBytes()!=0);
  r.path=pack(src,file,false,plan.key,plan.options);r.msg=tr(L"压缩完成");
  if(openAfter&&!plan.options.volumeBytes())r.opened=make_shared<Archive>(inspect(r.path,0,plan.key));
  return;
 }
 auto ext=archiveSuffix(plan.dest);
 size_t count=0;S failures;
 r.path=plan.dest.parent_path();
 for(auto& p:src){
  checkpoint();
  try{
   auto file=packing::datedName(r.path/(packing::stem(p)+ext),plan.stamp,plan.options.volumeBytes()!=0);
   pack({p},file,false,plan.key,plan.options);++count;
  }catch(...){checkpoint();if(failures.size()<1800)failures+=L"\n"+p.filename().wstring()+L" · "+failure().substr(0,160);}
 }
 r.msg=tr(L"已分别压缩 ")+to_wstring(count)+tr(L" 个项目");
 if(count<src.size())r.error=r.msg+tr(L"\n失败 ")+to_wstring(src.size()-count)+tr(L" 个")+failures;
}
void compressFiles(vector<P> src,bool adv,bool secure=false,bool separate=false){
 if(src.empty())return;
 if(adv){
  P first=src.front();S base=src.size()>1?first.parent_path().filename().wstring():packing::stem(first);
  auto dest=first.parent_path()/((base.empty()?S(L"Archive"):base)+L".zip");
  begin(tr(L"高级压缩"),[=](Result& r){r.path=pack(src,dest,true);r.msg=tr(L"高级压缩已结束");});return;
 }
 packing::Dialog dialog{src,secure,separate};
 auto rc=DialogBoxParamW(appInst,MAKEINTRESOURCEW(107),win,packing::dialogProc,(LPARAM)&dialog);
 check(rc!=-1,tr(L"无法打开压缩设置。"));
 if(rc==IDOK)begin(tr(L"压缩"),[src=std::move(src),plan=dialog.plan,openAfter=!shellTask](Result& r){packPlan(src,plan,r,openAfter);});
}
P extractWhole(const Archive& a,const P& parent,menu::Action output,const outputFiles::Ask& ask){
 resumable=resumeZip::automatic(a,parent);
 if(resumable)return resumeZip::run(a,parent,savedProgress,output,ask);
 return unpack(a,parent,false,{},false,true,{},output,ask);
}
void batch(vector<P> files,bool test,bool quick=false,menu::Action output=menu::Smart,P parent={},int cp=0){
 if(files.empty())return;
 files=volumes::group(files);
 if(!test&&!quick){parent=extractionUI::destination(win,tr(L"解压到此文件夹（自动整理，重名保留两份）"),files[0].parent_path());if(parent.empty())return;}
 begin(test?tr(L"批量检查完整性"):files.size()==1?tr(L"解压"):tr(L"批量解压"),[=](Result& r){
  BatchPasswords passwords;BatchPasswords::Scope scope(!test&&files.size()>1?&passwords:nullptr);
  undo::Session session(files.size()==1?files[0].filename().native():to_wstring(files.size())+tr(L" 个压缩包"),!test);
  size_t count=0;S failures;
  for(auto& p:files){
   checkpoint();
   try{
    resumable=false;auto a=inspect(p,cp);
    // 单包由用户决定重名处理，批量任务不等待弹窗。
    if(!test&&!nameSafety::confirm(win,a)){cancelTask=true;checkpoint();}
    if(test)unpack(a,{},true);
    else r.path=extractWhole(a,parent.empty()?p.parent_path():parent,output,files.size()==1?outputFiles::Ask(extractionUI::ask):outputFiles::Ask{});
    if(!test&&r.path.empty()){r.msg=tr(L"已跳过");return;}
    count++;
   }
   catch(...){checkpoint();if(failures.size()<1800)failures+=L"\n"+p.filename().wstring()+L" · "+failure().substr(0,180);}
  }
  if(files.size()>1&&!test&&!quick)r.path=parent;
  r.msg=(test?S(tr(L"完整性检查通过  ")):S(tr(L"解压完成  ")))+to_wstring(count)+tr(L" 个压缩包");
  if(count<files.size())r.error=r.msg+tr(L"\n未完成 ")+to_wstring(files.size()-count)+tr(L" 个")+failures;
  if(session.finish())r.msg+=S(L"    ")+tr(L"撤销解压")+L" (Ctrl+Z)";
 });
}
P presetTarget(const menu::Preset& preset){
 if(preset.location==menu::Beside)return {};
 P dir=preset.folder;
 if(preset.location==menu::Desktop){
  PWSTR path=nullptr;
  check(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_Desktop,0,nullptr,&path)),tr(L"无法找到桌面文件夹。"));
  unique_ptr<wchar_t,decltype(&CoTaskMemFree)> guard(path,CoTaskMemFree);
  dir=path;
 }
 check(dir.is_absolute()&&fs::is_directory(ioPath(dir)),tr(L"快捷操作的保存目录不可用，请在「自定义右键菜单」中修改。"));
 return dir;
}
packing::Plan presetPlan(const vector<P>& files,const menu::Preset& preset){
 auto dir=presetTarget(preset);
 auto& first=files.front();
 if(dir.empty())dir=first.parent_path();
 S base=files.size()>1?first.parent_path().filename().native():packing::stem(first);
 packing::Plan plan;
 plan.dest=dir/fitName(safePath(base)?base:S(L"Archive"),menu::suffixes[preset.format]);
 plan.options.level=preset.level;plan.options.setVolume(preset.volume);
 plan.options.verify=preset.verify;
 plan.separate=preset.action==menu::Separate;
 if(preset.date)plan.stamp=packing::dateSuffix();
 return plan;
}
void runPreset(const S& arg,const vector<P>& files){
 menu::Presets presets;menu::readPresets(presets);
 auto item=presets.lookup(arg);
 check(item,tr(L"快捷操作已更改，请重新打开右键菜单。"));
 if(item->extract()){
  check(all_of(files.begin(),files.end(),menu::archive),tr(L"请选择压缩包。"));
  batch(files,false,true,menu::Action(item->action),presetTarget(*item),item->cp);
 }else begin(tr(L"快速压缩"),[files,preset=*item](Result& r){
  packPlan(files,presetPlan(files,preset),r,false);
 });
}
vector<int> selection(){
 if(!listBox)return {};
 auto count=ListView_GetSelectedCount(listBox);
 if(!count)return {};
 if(count==visible.size())return visible;
 vector<int> ids;ids.reserve(count);
 for(int i=-1;(i=ListView_GetNextItem(listBox,i,LVNI_SELECTED))>=0;)ids.push_back(visible.at(i));
 return ids;
}
// 先合并已选目录的子目录。只需找每一项之前最近的目录前缀，保留原始条目顺序。
vector<int> expanded(vector<int> ids){
 if(!is_sorted(ids.begin(),ids.end()))sort(ids.begin(),ids.end());
 ids.erase(unique(ids.begin(),ids.end()),ids.end());
 if(ids.empty()||ids.size()==current->files.size())return ids;
 vector<S> dirs;
 for(int i:ids)if(current->files[i].dir)dirs.push_back(current->files[i].name+L"\\");
 if(dirs.empty())return ids;
 sort(dirs.begin(),dirs.end());
 size_t roots=0;
 for(size_t i=0;i<dirs.size();++i){
  if(roots&&dirs[i].starts_with(dirs[roots-1]))continue;
  if(roots!=i)dirs[roots]=std::move(dirs[i]);
  ++roots;
 }
 dirs.resize(roots);
 vector<int> result;result.reserve(ids.size());
 auto chosen=ids.begin();auto root=dirs.begin();
 for(int i=0;i<(int)current->files.size();++i){
  if(chosen!=ids.end()&&*chosen==i){result.push_back(i);++chosen;continue;}
  const auto& name=current->files[i].name;
  if(!name.starts_with(*root)){
   if(dirs.size()==1)continue;
   auto next=upper_bound(dirs.begin(),dirs.end(),name);
   if(next==dirs.begin())continue;
   root=prev(next);
   if(!name.starts_with(*root))continue;
  }
  result.push_back(i);
 }
 return result;
}
void recoverDialog(){
 auto v=choose(true,false);if(v.empty())return;P p=v[0];check(lower(p.extension().wstring())==L".zip",tr(L"仅支持 ZIP。"));
 P parent=pickFolder(tr(L"将可恢复的内容另存为新 ZIP"),p.parent_path());if(parent.empty())return;
 begin(tr(L"恢复可读取文件"),[=](Result& r){
  auto result=repairZip(p,parent);r.path=result.path;r.msg=tr(L"已恢复 ")+to_wstring(result.good)+tr(L" 个，跳过 ")+to_wstring(result.failed)+tr(L" 个");
 });
}
#include "encoding_preview.hpp"
HMENU buildMenu(const vector<pair<int,S>>& items,const P& shellDir={}){
 HMENU menu=CreatePopupMenu();
 for(auto& [i,name]:items){
  if(!current&&(i==ANALYZE||i==DUPLICATES||i==CPAUTO||i==CHOSEN||i==QUICK||i==SCANNED||i==NESTED||i==COMPAT||i==UNLOCK||i==CLEAR))continue;
  if(i==REVEAL&&!current&&lastResult.empty())continue;
  if(i==LANG_MENU){
   auto choices=CreatePopupMenu();
   auto pref=i18n::preference();
   S automatic=S(tr(L"跟随系统"))+L" ("+i18n::names[DWORD(i18n::resolve(i18n::Language::Auto))]+L")";
   for(unsigned n=0;n<size(i18n::names);++n){
    if(n==1)AppendMenuW(choices,MF_SEPARATOR,0,nullptr);
    AppendMenuW(choices,MF_STRING|(n==DWORD(pref)?MF_CHECKED:0),LANG_BASE+n,n?i18n::names[n]:automatic.c_str());
   }
   AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(choices),languageLabels[DWORD(i18n::current())]);
  }else if(i==EXTRACTION_TOOLS){
   auto choices=buildMenu({{CHOSEN,tr(L"解压选中项…")},{QUICK,tr(L"智能解压到当前目录")},{NESTED,tr(L"逐层解压…")},{SCANNED,tr(L"扫描后解压…")},{COMPAT,tr(L"兼容模式解压…")},
                           {BATCH,tr(L"批量解压…")},{BTEST,tr(L"批量检查完整性…")},{ZIP_THREADS,tr(L"ZIP 解压线程")}});
   AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(choices),name.c_str());
  }else if(i==TOOLBAR||i==RECENTS){
   auto choices=CreatePopupMenu();
   if(i==TOOLBAR)browseOptions::fillToolbar(choices);else browseOptions::fillRecent(choices);
   AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(choices),name.c_str());
  }else if(i==CPAUTO){
   HMENU choices=CreatePopupMenu();
   auto& labels=encodingPreview::labels;
   for(int n=0;n<int(size(encodings));n++)
    AppendMenuW(choices,MF_STRING|(current->cp==encodings[n]?MF_CHECKED:0),CPAUTO+n,tr(labels[n]));
   AppendMenuW(choices,MF_SEPARATOR,0,nullptr);AppendMenuW(choices,MF_STRING,CPPREVIEW,tr(L"对照预览…"));
   AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(choices),name.c_str());
  }else if(i==SHELLMENU){
   using integration::MenuState;
   S label=name;bool checked=false;
   try{
    auto state=integration::menuState(shellDir.empty()?integration::folder():shellDir);
    checked=state==MenuState::On||state==MenuState::Single;
    if(state==MenuState::Repair)label=tr(L"资源管理器右键菜单（需修复）…");
    if(state==MenuState::Upgrade)label=tr(L"资源管理器右键菜单（待升级）…");
    if(state==MenuState::Single)label=tr(L"资源管理器右键菜单（兼容）…");
   }catch(...){label=tr(L"资源管理器右键菜单（请检查）…");}
   AppendMenuW(menu,MF_STRING|(checked?MF_CHECKED:0),i,label.c_str());
  }else if(i==AUTO_UPDATE){
   AppendMenuW(menu,MF_STRING|(updates::enabled()?MF_CHECKED:0),i,name.c_str());
  }else if(i==ZIP_THREADS){
   HMENU choices=CreatePopupMenu();
   for(unsigned n:{0u,1u,2u,4u,8u,16u,24u,32u,48u,64u}){
    S label=n?to_wstring(n)+tr(L" 线程"):tr(L"自动");
    AppendMenuW(choices,MF_STRING|(n==requestedThreads?MF_CHECKED:0),THREAD_BASE+n,label.c_str());
   }
   AppendMenuW(menu,MF_POPUP,reinterpret_cast<UINT_PTR>(choices),name.c_str());
  }else AppendMenuW(menu,i?MF_STRING:MF_SEPARATOR,i,name.c_str());
 }
 return menu;
}
void popup(vector<pair<int,S>> items,POINT pt){
 HMENU menu=buildMenu(items);
 int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,win,nullptr);DestroyMenu(menu);if(id)command(id);
}
void dropped(vector<P> files){
 if(files.empty())return;
 if(busy){if(reading&&files.size()==1&&menu::archive(files[0])&&!fs::is_directory(files[0]))load(files[0]);return;}
 bool archives=all_of(files.begin(),files.end(),[](auto& p){return menu::archive(p)&&!fs::is_directory(p);});
 if(archives)files=volumes::group(files);
 if(archives&&files.size()==1)load(files[0]);else if(archives)batch(files,false);else compressFiles(files,false);
}
#include "drop_in.hpp"
#include "shell_zip_job.hpp"
#include "clipboard_files.hpp"
void editArchive(int id){
 auto a=current;editable(*a);
 if(id==ARCHIVE_ADD){
  dropIn::addFiles(choose(false,true,win,tr(L"选择要添加到当前压缩包的文件")));return;
 }
 auto ids=selection();Edit op;vector<S> paths;
 if(id==ARCHIVE_RENAME){
  check(ids.size()==1,tr(L"请选择一个文件或目录。"));op=Edit::Rename;
  P old=a->files[ids.front()].name;S name=old.filename().wstring();
  if(DialogBoxParamW(appInst,MAKEINTRESOURCEW(104),win,renameDlg,(LPARAM)&name)!=1||name==old.filename().wstring())return;
  paths={old.wstring(),(old.parent_path()/name).wstring()};
 }else{
  check(!ids.empty(),tr(L"请先选中要移除的项目。"));op=Edit::Delete;
  for(int i:ids)paths.push_back(a->files[i].name);
 }
 S msg=op==Edit::Delete?tr(L"从压缩包移除 ")+to_wstring(ids.size())+tr(L" 个选中项（含子目录）？"):S(tr(L"应用新名称？"));
 if(MessageBoxW(win,(msg+tr(L"\n修改前的原包将保留为 .bak 备份。")).c_str(),tr(L"修改压缩包"),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
 begin(tr(L"修改并校验"),[=](Result& r){r.path=modify(*a,op,paths);r.msg=tr(L"已更新，原包备份");r.opened=make_shared<Archive>(inspect(a->file));});
}
// 本版说明来自程序内置资源。旧版升级后无需联网，也能在“关于”里回看。
const vector<S>& currentNotes(){
 static const auto notes=[]{
  auto text=resource(211);
  auto end=text.find('\n');
  check(end!=string_view::npos&&text.substr(0,end)==updates::version,tr(L"内置更新说明版本不匹配。"));
  text.remove_prefix(end+1);
  if(text.ends_with('\n'))text.remove_suffix(1);
  return updates::readNotes(text);
 }();
 return notes;
}
S updateSuccess(){
 return tr(L"已成功更新到 panZip ")+decode(updates::version)+L"    "+tr(currentNotes().front().c_str());
}
S aboutText(){
 return L"panZip   "+decode(updates::version)+tr(L"   x64\n\n本版更新\n")+updates::bulletList(currentNotes())+
        tr(L"\n\nRAR 和常用 7Z 使用 panZip 解码器\nZIP 并行压缩和解压使用 libdeflate 1.27\n通用压缩引擎为 7-Zip 26.06\n\n许可信息见「工具 → 第三方许可」。");
}
void showUpdateProgress(){
 auto& checker=updates::checker;
 if(busy||!checker.downloading())return;
 int percent=0;
 setStatus(checker.progress.describe(checker.offer.size,GetTickCount64(),percent));
 SendMessageW(progress,PBM_SETPOS,percent,0);
}
#include "nested_extract.hpp"
void extractEntries(int id,vector<int> selected){
  auto a=current;
  if(!a||busy||(id==CHOSEN&&selected.empty()))return;
  P parent=a->file.parent_path();
  if(id!=TEST&&!nameSafety::confirm(win,*a,selected))return;
  afterExtract::Options after;
  extractionUI::Policy policy;
  if(id==NESTED){
   parent=extractionUI::destination(win,tr(L"逐层解压…"),parent,tr(L"每层只有一个 ZIP、7Z 或 RAR 时继续解压，遇到其他内容就停在这一层。原压缩包会保留。"));
  }else if(id!=TEST&&id!=QUICK){
   P alternate;
   extractionUI::Plan plan;
   auto summary=extractionUI::summary(*a,selected,&alternate,&plan);
   after.canPreview=!plan.top.empty();
   after.canRecycle=id==EXTRACT&&afterExtract::allowed(*a);
   for(;;){
    parent=extractionUI::destination(win,tr(L"选择解压位置"),parent,summary,alternate,&after);
    if(parent.empty()||!after.canPreview)break;
    auto choice=extractionUI::review(win,*a,selected,parent,plan,after.preview,&policy);
    if(choice==IDCANCEL)return;
    if(choice==IDRETRY)continue;
    break;
   }
  }
  if(parent.empty())return;
  begin(id==TEST?tr(L"检查完整性"):tr(L"解压"),[=](Result& r){
   undo::Session session(a->file.filename().native(),id!=TEST);
   if(id==SCANNED){outputFiles::PhaseGuard scanning;outputFiles::phase=tr(L"正在扫描压缩包…");scan(a->file);}
   size_t skipped=0;
   auto conflict=[&](const outputFiles::Conflict& c){
    auto decision=policy.resolve(c,extractionUI::ask);
    if(decision==outputFiles::Skip)++skipped;
    return decision;
   };
   if(id==NESTED)r.path=nestedExtract::run(*a,parent,conflict);
   else if(id==EXTRACT||id==QUICK)r.path=extractWhole(*a,parent,policy.output,conflict);
   else r.path=unpack(*a,parent,id==TEST,selected,id==COMPAT,true,id==SCANNED?scan:std::function<void(P)>{},policy.output,conflict);
   if(!r.path.empty()&&!(skipped&&afterExtract::recycle(after.choice)))r.after=after.choice;
   r.msg=id==TEST?tr(L"完整性检查通过"):r.path.empty()?tr(L"已跳过"):tr(L"解压完成");
   if(skipped&&!r.path.empty())r.msg+=tr(L"，跳过 ")+to_wstring(skipped);
   if(session.finish())r.msg+=S(L"    ")+tr(L"撤销解压")+L" (Ctrl+Z)";
  });
}
vector<pair<int,S>> mainLabels(){
 return {{OPEN,tr(L"打开")},{EXTRACT,tr(L"解压到")},{NEWZIP,tr(L"新建 ▾")},{ARCHIVE_MENU,tr(L"编辑 ▾")},{VIEW,tr(L"预览")},{TEST,tr(L"检查完整性")},{SCAN,tr(L"病毒扫描")},{MORE,tr(L"工具 ▾")},{CANCELJOB,tr(L"取消")},
         {110,tr(L"打开压缩包…")},{111,tr(L"新建压缩包 ▾")},{TASK_CENTER,tr(L"解压任务…")},{CROSS_SEARCH,tr(L"跨压缩包搜索…")}};
}
void changeLanguage(i18n::Language pref){
 i18n::selectLanguage(pref,true);
 for(auto& [id,text]:mainLabels())SetDlgItemTextW(win,id,text.c_str());
 if(listBox){
  int col=0;
  for(auto label:columnLabels()){
   LVCOLUMNW c{};c.mask=LVCF_TEXT;c.pszText=(LPWSTR)label;
   ListView_SetColumn(listBox,col++,&c);
  }
  SendMessageW(query,EM_SETCUEBANNER,FALSE,(LPARAM)tr(L"搜索包内文件  Ctrl+F"));
  SendMessageW(pathBar,EM_SETCUEBANNER,TRUE,(LPARAM)tr(L"压缩包路径"));
  SetWindowTextW(navigation::up,tr(L"↑ 上一级"));
  if(thumbnails::button)SetWindowTextW(thumbnails::button,thumbnails::grid?tr(L"列表"):tr(L"缩略图"));
 }
 // 不重新打开压缩包，避免丢失密码、浏览位置和选择。
 SetWindowTextW(win,decoderTitle(current?current->file.filename().wstring()+L"  -  panZip":L"panZip").c_str());
 layout();listStatus();
 if(updates::checker.ready)setStatus(tr(L"新版已就绪，关闭所有 panZip 窗口后自动更新"));
 else if(updates::checker.downloading())showUpdateProgress();
 associations::refreshLabels();
}
void command(int id){
 if(id==CANCELJOB&&busy){
  cancelTask=true;
  setStatus(tr(L"正在取消…"));return;
 }
 if(busy){
  if(reading&&id==CLEAR&&!closeAfterJob){reading->goHome=true;command(CANCELJOB);}
  if(!(reading&&id==OPEN&&!cancelTask)&&!(browsing()&&id==FINDITEM))return;
 }
 if(navigation::handles(id)){navigation::go(id);return;}
 if(id>=LANG_BASE&&id<LANG_BASE+int(size(i18n::names))){changeLanguage(i18n::Language(id-LANG_BASE));return;}
 if(id==THUMBNAILS){thumbnails::toggle();return;}
 if(id>=THREAD_BASE&&id<=THREAD_BASE+int(fengzip::maxThreads)){
  requestedThreads=id-THREAD_BASE;
  setStatus(requestedThreads?tr(L"ZIP 解压和测试最多使用 ")+to_wstring(requestedThreads)+tr(L" 个工作线程"):tr(L"ZIP 解压线程已设为自动"));
  return;
 }
 if(id==AUTO_UPDATE){
  bool on=!updates::enabled();updates::enable(on);
  if(on)updates::checker.start(win,false);else{updates::checker.cancel();KillTimer(win,updates::progressTimer);layout();}
  setStatus(on?tr(L"自动检查更新已开启"):tr(L"自动检查更新已关闭"));return;
 }
 if(id==CHECK_UPDATE){
  if(updates::checker.ready)setStatus(tr(L"新版已就绪，关闭所有 panZip 窗口后自动更新"));
  else if(updates::checker.downloading())showUpdateProgress();
  else{updates::checker.start(win,true);setStatus(tr(L"正在检查更新…"));}
  return;
 }
 if(id==browseOptions::Restore||(id>=browseOptions::HideBase&&id<browseOptions::HideBase+int(size(browseOptions::optionalTools)))){
  DWORD value=id==browseOptions::Restore?0:browseOptions::hidden^(1u<<(id-browseOptions::HideBase));
  browseOptions::write(browseOptions::hiddenKey,value);browseOptions::hidden=value;layout();return;
 }
 if(id==browseOptions::Record||id==browseOptions::Clear){
  bool toggle=id==browseOptions::Record;
  bool enable=toggle&&!browseOptions::read(browseOptions::recordKey);
  if(!enable)browseOptions::clear();
  if(toggle)browseOptions::write(browseOptions::recordKey,enable);
  setStatus(!toggle?tr(L"已清空最近记录"):enable?tr(L"将在本机记住最近打开的 10 个压缩包"):tr(L"已关闭并清空最近记录"));return;
 }
 if(id>=browseOptions::RecentBase&&id<browseOptions::RecentBase+int(browseOptions::recent.size())){
  load(browseOptions::recent.at(id-browseOptions::RecentBase));return;
 }
 if(id==CHECKSUM){checksumFile(current?current->file:P{});return;}
 if(id==COMPARE){
  archiveDiff::Dialog dialog;
  check(DialogBoxParamW(appInst,MAKEINTRESOURCEW(112),win,archiveDiff::dialogProc,(LPARAM)&dialog)!=-1,tr(L"无法打开对比窗口。"));
  return;
 }
 if(id==UNDO_EXTRACT){
  auto approved=localData::load(undo::journal());
  if(approved.empty()){setStatus(tr(L"暂无可撤销的解压记录"));return;}
  auto record=undo::Record::decode(approved);
  size_t files=0,backups=0;
  for(auto& item:record.items){
   if(!item.stamp.directory())++files;
   if(!item.backup.empty())++backups;
  }
  auto first=record.items.front().dest;
  S detail=record.archive+tr(L"\n首项位置    ")+first.native()+tr(L"\n\n将永久删除这次解压的 ")+to_wstring(files)+tr(L" 个文件，跳过已改动或正在使用的项目。");
  if(backups)detail+=tr(L"\n将从备份还原 ")+to_wstring(backups)+tr(L" 个原件。");
  detail+=tr(L"\n仅清除记录会保留所有文件和备份。");
  int answer=chooseAction(win,tr(L"撤销解压"),tr(L"要撤销上次记录的解压吗？"),detail.c_str(),
                          {{IDYES,tr(L"撤销解压")},{IDNO,tr(L"仅清除记录")},{IDCANCEL,tr(L"取消")}});
  if(answer==IDYES||answer==IDNO)begin(tr(L"处理解压记录"),[approved=std::move(approved),answer](Result& r){
   auto result=undo::apply(approved,answer==IDNO);
   r.msg=answer==IDNO?tr(L"已清除解压记录，文件保留"):tr(L"已移除 ")+to_wstring(result.removed)+tr(L" 个新文件，已还原 ")+to_wstring(result.restored)+tr(L" 个原件");
   if(result.kept)r.msg+=tr(L"，跳过 ")+to_wstring(result.kept)+tr(L" 项");
  });
  return;
 }
 if(id==TASK_CENTER){
  extraction::Dialog d;
  check(DialogBoxParamW(appInst,MAKEINTRESOURCEW(106),win,extraction::dialogProc,(LPARAM)&d)!=-1,tr(L"无法打开解压任务窗口。"));
  if(d.undoSaved)setStatus(S(tr(L"撤销解压"))+L" (Ctrl+Z)");
  return;
 }
 if(id==CROSS_SEARCH){
  archiveSearch::Dialog d;
  auto rc=DialogBoxParamW(appInst,MAKEINTRESOURCEW(105),win,archiveSearch::dialogProc,(LPARAM)&d);
  check(rc!=-1,tr(L"无法打开搜索窗口。"));
  if(rc==IDOK&&d.opened){
   displayArchive(d.opened);controls();
   ListView_SetItemState(listBox,d.target,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
   ListView_EnsureVisible(listBox,d.target,FALSE);SetFocus(listBox);
  }
  return;
 }
 if(id==110)id=OPEN; if(id==111)id=NEWZIP;
 if(id==OPEN){auto v=choose(true,false);if(!v.empty())load(v[0]);return;}
 if(id==NEWZIP||id==MORE||id==ARCHIVE_MENU){
  RECT rc;GetWindowRect(GetDlgItem(win,id==NEWZIP&&(!current||GetFocus()==welcomeNew)?111:browseOptions::shown(id)?id:int(MORE)),&rc);POINT pos={rc.left,rc.bottom};
  if(id==ARCHIVE_MENU)popup({{ARCHIVE_ADD,tr(L"添加文件…")},{ARCHIVE_RENAME,tr(L"重命名…\tF2")},{ARCHIVE_DELETE,tr(L"从包中删除…\tDel")},{OFFICE_EDIT,tr(L"编辑 Office 文档…")},{ARCHIVE_EDIT,tr(L"编辑 UTF-8 文本…\tCtrl+Enter")},{0,L""},{COMMENT,tr(L"查看注释")}},pos);
  else if(id==NEWZIP)popup({{ADD_DIR,tr(L"压缩文件夹…")},{100,tr(L"压缩文件…\tCtrl+N")},{0,L""},{SECURE_FILES,tr(L"加密压缩文件…")},{SECURE_DIR,tr(L"加密压缩文件夹…")},{0,L""},{ADV_DIR,tr(L"高级压缩文件夹…")},{ADV,tr(L"高级压缩文件…")}},pos);
  else {
   vector<pair<int,S>> items={
   {RECENTS,tr(L"最近打开")},{TASK_CENTER,tr(L"解压任务…\tCtrl+J")},{CROSS_SEARCH,tr(L"跨压缩包搜索…\tCtrl+Shift+F")},
   {ANALYZE,tr(L"空间分析…")},{DUPLICATES,tr(L"查找重复文件…")},{COMPARE,tr(L"对比压缩包…")},{UNDO_EXTRACT,tr(L"撤销上次解压…\tCtrl+Z")},{REVEAL,tr(L"打开上次结果所在目录")},{CLEAR,tr(L"关闭当前压缩包\tCtrl+W")},{0,L""},
   {EXTRACTION_TOOLS,tr(L"更多解压方式")},{CHECKSUM,tr(L"文件校验值…")},{CPAUTO,tr(L"文件名编码")},{0,L""},
   {UNLOCK,tr(L"使用密码打开…")},{VAULT,tr(L"密码管理…")},{RECOVER,tr(L"修复 ZIP…")},{0,L""},
   {LANG_MENU,L""},{TOOLBAR,tr(L"自定义工具栏")},{ASSOCIATIONS,tr(L"文件关联…")},{SHELLMENU,tr(L"资源管理器右键菜单…")},{CUSTOM_MENU,tr(L"自定义右键菜单…")},{MENU_CHECK,tr(L"右键菜单诊断…")},{AUTO_UPDATE,tr(L"自动检查更新")},{CHECK_UPDATE,tr(L"检查更新")},{0,L""},
   {HELPDOC,tr(L"使用说明")},{LICENSES,tr(L"第三方许可")},{ABOUT,tr(L"关于 panZip")}};
   for(int tool:browseOptions::optionalTools)if(!browseOptions::shown(tool)&&(current||tool==NEWZIP))
    items.insert(items.begin(),{tool,field(GetDlgItem(win,tool))});
   popup(std::move(items),pos);
  }
  return;
 }
 if(id==SECURE_FILES){compressFiles(choose(false,true),false,true);return;}
 if(id==SECURE_DIR){auto p=pickFolder(tr(L"选择要加密的文件夹"));if(!p.empty())compressFiles({p},false,true);return;}
 if(id==100||id==ADV){compressFiles(choose(false,true),id==ADV);return;}
 if(id==ADD_DIR||id==ADV_DIR){auto p=pickFolder(tr(L"选择要压缩的文件夹"));if(!p.empty())compressFiles({p},id==ADV_DIR);return;}
 if(id==BATCH||id==BTEST){batch(choose(true,true),id==BTEST);return;}
 if(id==VAULT){if(!vaultConsent::enabled()||vaultConsent::verify(win))DialogBoxW(appInst,MAKEINTRESOURCEW(102),win,vaultDlg);return;}
 if(id==ABOUT){MessageBoxW(win,aboutText().c_str(),tr(L"关于 panZip"),MB_OK);return;}
 if(id==ASSOCIATIONS){associations::show(win);return;}
 if(id==CUSTOM_MENU){
  if(integration::compatible()){setStatus(tr(L"兼容菜单使用固定命令。切回标准菜单后可自定义。"));return;}
  menuEditor::show();return;
 }
 if(id==MENU_CHECK){check(DialogBoxW(appInst,MAKEINTRESOURCEW(111),win,menuCheck::dialog)!=-1,tr(L"无法打开右键菜单诊断。"));return;}
 if(id==SHELLMENU){shellIntegration(win);return;}
 if(id==HELPDOC){helpBook::show(win);return;}
 if(id==LICENSES){
  Preview p;p.title=tr(L"第三方许可");
  auto text=decode(string(resource(209)));
  appendPreviewLines(p.text,text);
  DialogBoxParamW(appInst,MAKEINTRESOURCEW(101),win,viewDlg,(LPARAM)&p);return;
 }
 if(id==REVEAL){
  P p=lastResult;if(p.empty()&&current)p=current->file;if(p.empty()){warning(tr(L"还没有生成文件。"));return;}
  if(!uiPath::local(p)){
   begin(tr(L"打开所在目录"),[p](Result& r){afterExtract::openRemote(p);r.msg=tr(L"已打开所在目录");});return;
  }
  if(!fs::is_directory(p))p=p.parent_path();
  if(fs::is_directory(p))ShellExecuteW(win,L"open",p.c_str(),nullptr,nullptr,SW_SHOW);return;
 }
 if(id==CLEAR){displayArchive(nullptr);if(!iconCache.empty())resetIcons();controls();return;}
 if(id==RECOVER){recoverDialog();return;}
 if(!current){if(id)command(OPEN);return;}
 auto a=current;
 if(id==ANALYZE||id==DUPLICATES){
  check(!a->locked,tr(L"请先在工具菜单里使用密码打开。"));
  begin(id==ANALYZE?tr(L"统计空间占用"):tr(L"核对文件内容"),[a,id,folder=folderPrefix](Result& r){
   auto report=make_shared<archiveSpace::Report>(a);
   if(id==ANALYZE)report->analyze(folder);else report->compare();
   r.report=std::move(report);
  });return;
 }
 if(id==COPYFILES){dragSelection(true);return;}
 if(id==COPYPATHS){clipFiles::copyPaths();return;}
 if(id==PASTEFILES){clipFiles::paste();return;}
 if(id==ARCHIVE_ADD||id==ARCHIVE_RENAME||id==ARCHIVE_DELETE){editArchive(id);return;}
 if(id==UNLOCK){
  auto key=askKey(false,a->file);if(!key)return;
  begin(tr(L"验证密码"),[a,key](Result& r){
   auto arch=make_shared<Archive>(inspect(a->file,a->cp,key));
   check((arch->rar&&arch->rar->headerEncrypted)||arch->locked||any_of(arch->files.begin(),arch->files.end(),[](auto& e){return e.enc;}),tr(L"压缩包没有加密项目。"));
   auto it=find_if(arch->files.begin(),arch->files.end(),[](auto& e){return e.enc&&!e.dir;});
   if(it!=arch->files.end()&&arch->rar)unpack(*arch,{},true,{int(it-arch->files.begin())},false,false);
   else if(it!=arch->files.end())success(engine({L"t",L"-spd",L"-ssc",L"-bso0",L"--",arch->file.wstring(),it->name},false,{},4096,key));
   r.opened=arch;r.msg=tr(L"已使用密码打开");
  });return;
 }
 if(id==COMMENT){
  auto sel=selection();
  begin(tr(L"读取注释"),[a,sel](Result& r){
   auto p=make_shared<Preview>();p->title=tr(L"压缩包注释");appendPreviewLines(p->text,archiveComment(*a));
   for(int i:sel){
    checkpoint();auto& e=a->files[i];if(e.comment.empty())continue;
    if(!p->text.empty())p->text+=L"\r\n";
    p->text+=nameSafety::rowLabel(e.name,e.dir,i,e.nameClash,true)+L"\r\n";
    appendPreviewLines(p->text,e.comment);
   }
   if(p->text.empty())p->text=tr(L"没有找到可读的注释。");r.view=p;
  });return;
 }
 if(id==FINDITEM){SetFocus(query);SendMessageW(query,EM_SETSEL,0,-1);return;}
 if(id==CPPREVIEW){encodingPreview::show(a);return;}
 if(id>=CPAUTO&&id<=CP18030){encodingPreview::apply(a,encodings[id-CPAUTO]);return;}
 if(id==SCAN){begin(tr(L"病毒扫描"),[a](Result& r){scan(a->file);r.msg=tr(L"病毒扫描完成，Microsoft Defender 未报告威胁");});return;}
 if(id==OFFICE_EDIT){
  editable(*a);auto v=selection();check(v.size()==1,tr(L"请选择一个 DOCX、XLSX 或 PPTX 文件。"));
  int i=v.front();auto& e=a->files[i];auto ext=lower(P(e.name).extension().wstring());
  check(!e.dir&&(ext==L".docx"||ext==L".xlsx"||ext==L".pptx"),tr(L"仅支持 DOCX、XLSX 和 PPTX。"));
  auto notice=nameSafety::label(e.name)+tr(L"\n\n将在系统关联的应用中打开文档副本。请确认来源可信，保存并关闭文档后再写回。");
  if(MessageBoxW(win,notice.c_str(),tr(L"编辑 Office 文档"),MB_OKCANCEL|MB_DEFBUTTON2|MB_ICONWARNING)!=IDOK)return;
  begin(tr(L"提取文档"),[a,i](Result& r){
   auto d=make_shared<DocumentEdit>();d->stage=make_shared<Stage>(fs::temp_directory_path(),0,true);d->name=a->files[i].name;
   unpack(*a,d->stage->path,false,{i},false,false);d->path=d->stage->path/d->name;
   check(fs::is_regular_file(d->path)&&fs::file_size(d->path)==a->files[i].size,tr(L"未能提取文档。"));
   d->initial=fileIdentity::snapshot(d->path);r.document=d;
  });return;
 }
 if(id==VIEW||id==ARCHIVE_EDIT){
  if(id==ARCHIVE_EDIT)editable(*a);
  auto v=selection();if(v.size()!=1){warning(tr(L"请选中一个文件。"));return;}
  int i=v[0];if(a->files[i].dir){navigation::enter(a->files[i].name+L"\\",i);return;}
  readPreview(a,i,id==ARCHIVE_EDIT);return;
 }
 if(id==TEST||id==EXTRACT||id==QUICK||id==CHOSEN||id==COMPAT||id==NESTED||id==SCANNED){
  vector<int> selected;if(id==CHOSEN){selected=expanded(selection());if(selected.empty()){warning(tr(L"请先选中要提取的项目。"));return;}}
  extractEntries(id,std::move(selected));
 }
}
// 工具栏图标统一线宽。先在小位图上以三倍分辨率作画，再平滑缩小，避免依赖系统图标字体。
void drawClassicIcon(HDC target,int id,const RECT& area,COLORREF bg,int size=26){
 int side=px(size),extent=side*3;
 auto dc=CreateCompatibleDC(target);
 if(!dc)return;
 auto bitmap=CreateCompatibleBitmap(target,extent,extent);
 if(!bitmap){DeleteDC(dc);return;}
 auto oldBitmap=SelectObject(dc,bitmap);
 RECT box{0,0,extent,extent};FillRect(dc,&box,appearance::brush(dc,bg));
 auto color=GetTextColor(target);
 auto pen=CreatePen(PS_SOLID,max(2,MulDiv(extent,17,260)),color);
 auto oldPen=SelectObject(dc,pen),oldBrush=SelectObject(dc,GetStockObject(NULL_BRUSH));
 auto unit=[&](int n){return MulDiv(n+1,extent,26);};
 auto line=[&](initializer_list<POINT> points){
  bool first=true;
  for(auto p:points){
   if(first)MoveToEx(dc,unit(p.x),unit(p.y),nullptr);else LineTo(dc,unit(p.x),unit(p.y));
   first=false;
  }
 };
 switch(id){
  case OPEN:
   line({{2,19},{2,5},{9,5},{11,7},{20,7},{20,10}});
   line({{2,19},{5,10},{22,10},{19,19},{2,19}});break;
  case EXTRACT:
   line({{12,2},{12,15}});line({{7,10},{12,15},{17,10}});line({{3,14},{3,20},{21,20},{21,14}});break;
  case NEWZIP:
   RoundRect(dc,unit(3),unit(3),unit(21),unit(21),unit(4),unit(4));
   line({{7,12},{17,12}});line({{12,7},{12,17}});break;
  case ARCHIVE_MENU:
   line({{4,20},{5,15},{17,3},{21,7},{9,19},{4,20}});line({{14,6},{18,10}});break;
  case VIEW:{
   POINT eye[]={{2,12},{7,2},{17,2},{22,12},{17,22},{7,22},{2,12}};
   for(auto& p:eye)p={unit(p.x),unit(p.y)};
   PolyBezier(dc,eye,7);Ellipse(dc,unit(9),unit(9),unit(15),unit(15));break;
  }
  case TEST:
   Ellipse(dc,unit(3),unit(3),unit(21),unit(21));line({{7,12},{11,16},{17,9}});break;
  case SCAN:
   line({{12,2},{20,5},{20,11},{18,16},{12,21},{6,16},{4,11},{4,5},{12,2}});
   line({{12,7},{12,12}});line({{12,15},{12,16}});break;
  case MORE:
   SelectObject(dc,GetStockObject(DC_BRUSH));SetDCBrushColor(dc,color);
   for(int x:{5,12,19})Ellipse(dc,unit(x-1),unit(11),unit(x+1),unit(13));
   break;
  case CROSS_SEARCH:
   Ellipse(dc,unit(3),unit(3),unit(17),unit(17));line({{15,15},{21,21}});break;
  case TASK_CENTER:
   for(int y:{5,12,19}){line({{3,y},{5,y}});line({{9,y},{21,y}});}break;
  case CANCELJOB:line({{5,5},{19,19}});line({{5,19},{19,5}});break;
 }
 int oldMode=SetStretchBltMode(target,HALFTONE);
 POINT origin{};SetBrushOrgEx(target,0,0,&origin);
 StretchBlt(target,(area.left+area.right-side)/2,(area.top+area.bottom-side)/2,side,side,dc,0,0,extent,extent,SRCCOPY);
 SetStretchBltMode(target,oldMode);SetBrushOrgEx(target,origin.x,origin.y,nullptr);
 SelectObject(dc,oldBrush);SelectObject(dc,oldPen);DeleteObject(pen);
 SelectObject(dc,oldBitmap);DeleteObject(bitmap);DeleteDC(dc);
}
// 复用原生按钮的命令、键盘焦点和可访问名称，仅改变绘制。
void roundedFace(HDC dc,RECT r,COLORREF fill,COLORREF edge,int radius=6){
 auto pen=SelectObject(dc,GetStockObject(DC_PEN)),brush=SelectObject(dc,GetStockObject(DC_BRUSH));
 SetDCPenColor(dc,edge);SetDCBrushColor(dc,fill);
 RoundRect(dc,r.left,r.top,r.right,r.bottom,px(radius*2),px(radius*2));
 SelectObject(dc,pen);SelectObject(dc,brush);
}
void homeAction(DRAWITEMSTRUCT* info,bool disabled,bool hot,bool down){
 using namespace appearance;
 auto dc=info->hDC;auto rc=info->rcItem;int id=info->CtlID;
 bool primary=id==110,secondary=id==111;
 auto paper=color(RGB(249,251,252),canvas);
 auto ink=color(RGB(30,48,63),text);
 auto fill=down?color(RGB(219,231,235),RGB(56,69,78)):hot?color(RGB(230,239,242),surface):paper;
 auto outline=fill;
 if(!disabled&&primary){
  fill=outline=color(down?RGB(0,84,78):hot?RGB(0,102,93):RGB(0,117,105),
                     down?RGB(88,184,165):hot?RGB(121,225,201):RGB(94,211,186));
  ink=color(RGB(255,255,255),RGB(13,39,36));
 }else if(secondary){
  if(!hot&&!down)fill=color(RGB(255,255,255),surface);
  outline=color(hot?RGB(145,167,178):RGB(199,210,219),edge);
 }else if(id==CANCELJOB)ink=color(RGB(173,52,37),RGB(255,144,122));
 else ink=color(RGB(56,81,99),muted);
 if(disabled){ink=color(RGB(126,137,147),muted);fill=paper;outline=primary||secondary?color(RGB(210,218,225),edge):paper;}
 FillRect(dc,&rc,brush(dc,paper));roundedFace(dc,rc,fill,outline);
 SetBkMode(dc,TRANSPARENT);SetTextColor(dc,ink);
 auto old=SelectObject(dc,body);auto label=field(info->hwndItem);
 if(label.ends_with(L"…"))label.pop_back();
 SIZE sz{};GetTextExtentPoint32W(dc,label.c_str(),int(label.size()),&sz);
 int pad=px(7),side=px(19);
 if(id!=MORE&&sz.cx+side+pad+px(12)<=rc.right){
  int left=(rc.right-sz.cx-side-pad)/2;
  RECT icon{left,0,left+side,rc.bottom};
  drawClassicIcon(dc,primary?OPEN:secondary?NEWZIP:id,icon,fill,19);
  rc.left=icon.right+pad;
 }else rc.left=max(0L,(rc.right-sz.cx)/2);
 DrawTextW(dc,label.c_str(),-1,&rc,DT_LEFT|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
 SelectObject(dc,old);
}
void paintButton(DRAWITEMSTRUCT* info){
 int id=info->CtlID;bool disabled=info->itemState&ODS_DISABLED,hot=info->itemState&ODS_HOTLIGHT,down=info->itemState&ODS_SELECTED;
 HDC dc=info->hDC;RECT rc=info->rcItem;
 POINT pt{};if(GetCursorPos(&pt)){ScreenToClient(info->hwndItem,&pt);hot=hot||PtInRect(&rc,pt);}
 if(disabled)hot=down=false;
 struct Focus{
  DRAWITEMSTRUCT* info;
  ~Focus(){
   if((info->itemState&ODS_FOCUS)&&!(info->itemState&ODS_NOFOCUSRECT)){
    auto focus=info->rcItem;InflateRect(&focus,-px(3),-px(3));DrawFocusRect(info->hDC,&focus);
   }
  }
 } focus{info};
 if(id==110||id==111||id==CROSS_SEARCH||id==TASK_CENTER||(!current&&(id==MORE||id==CANCELJOB))){
  homeAction(info,disabled,hot,down);return;
 }
 using namespace appearance;
 auto bg=!disabled&&down?color(RGB(213,231,243),RGB(51,78,100)):!disabled&&hot?color(RGB(235,243,248),surface):color(RGB(255,255,255),canvas);
 auto paper=color(RGB(255,255,255),canvas);
 FillRect(dc,&rc,brush(dc,paper));SetBkMode(dc,TRANSPARENT);
 if(bg!=paper){
  auto box=rc;InflateRect(&box,-px(1),-px(1));roundedFace(dc,box,bg,bg);
 }
 auto old=SelectObject(dc,body);
 if(navigation::handles(id)||id==THUMBNAILS){
  SetTextColor(dc,disabled?color(RGB(155,162,169),muted):color(RGB(37,91,139),accent));
  auto label=field(info->hwndItem);
  if(id>navigation::First)label=L"›  "+label;
  if(navigation::isCurrent(id))SetTextColor(dc,color(RGB(30,42,54),text));
  DrawTextW(dc,label.c_str(),-1,&rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
  SelectObject(dc,old);return;
 }
 SetTextColor(dc,disabled?color(RGB(166,175,184),RGB(113,123,132)):id==EXTRACT?color(RGB(0,128,111),RGB(85,207,182)):id==CANCELJOB?color(RGB(187,61,41),RGB(255,144,122)):color(RGB(48,85,120),accent));
 RECT top=rc;top.top+=px(2);top.bottom=px(37);
 drawClassicIcon(dc,id,top,bg);
 SetTextColor(dc,disabled?color(RGB(150,157,165),RGB(140,149,158)):color(RGB(30,42,54),text));
 rc.top+=px(34);rc.bottom-=px(3);auto name=field(info->hwndItem);DrawTextW(dc,name.c_str(),-1,&rc,DT_CENTER|DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|DT_NOPREFIX);
 SelectObject(dc,old);
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
 try{
 switch(m){
 case RarPassword:{
  if(auto out=pendingRarKey.exchange(nullptr);out&&!cancelTask)out->result=askKey(false,out->path,out->batch);
  return 0;
 }
 case extractionUI::conflictMessage:{
  if(cancelTask)return outputFiles::Cancel;
  auto result=DialogBoxParamW(appInst,MAKEINTRESOURCEW(109),w,extractionUI::conflictProc,b);
  check(result!=-1,tr(L"无法打开重名处理窗口。"));return result;
 }
 case WM_CREATE:{
  win=w;browseOptions::hidden=browseOptions::read(browseOptions::hiddenKey);dpi=appearance::dpiFor(w,dpi);rebuildFonts(w);
  if(appearance::dark)appearance::caption(w);
  for(auto [id,name]:mainLabels()){
   bool tool=id!=110&&id!=111&&id!=TASK_CENTER&&id!=CROSS_SEARCH;
   HWND c=child(L"BUTTON",name.c_str(),BS_OWNERDRAW|WS_TABSTOP,id);
   if(tool)buttons.push_back(c);
  }
  welcomeOpen=GetDlgItem(w,110);welcomeNew=GetDlgItem(w,111);
  welcomeTasks=GetDlgItem(w,TASK_CENTER);welcomeSearch=GetDlgItem(w,CROSS_SEARCH);
  status=tr(L"就绪");statusLine=child(L"STATIC",status.c_str(),SS_PATHELLIPSIS|SS_NOTIFY|SS_NOPREFIX,61);SendMessageW(statusLine,WM_SETFONT,(WPARAM)small,TRUE);
  progress=nullptr;dropIn::install(w);
  controls();
  return 0;
 }
 case WM_DPICHANGED:{
  int next=HIWORD(a);if(!next||!b)break;
  dpi=next;rebuildFonts(w);resetIcons();
  if(thumbnails::grid)thumbnails::switchView(true,true);
  for(auto c:{query,pathBar})if(c)SendMessageW(c,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(7),px(4)));
  auto r=(RECT*)b;
  SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
  layout();return 0;
 }
 case WM_ACTIVATE:
  if(associations::returned(a)&&!busy&&!shellTask)setStatus(associations::report(executable,associations::defaultApp));
  break;
 case WM_SETTINGCHANGE:case WM_THEMECHANGED:{
  appearance::dark=appearance::preference();appearance::apply(w);
  break;
 }
 case WM_ERASEBKGND:{
  RECT r;GetClientRect(w,&r);auto dc=(HDC)a;
  FillRect(dc,&r,appearance::brush(dc,appearance::color(current?RGB(255,255,255):RGB(249,251,252),appearance::canvas)));return TRUE;
 }
 case WM_GETMINMAXINFO:((MINMAXINFO*)b)->ptMinTrackSize={px(520),px(310)};return 0;
 case WM_SIZE:
  if(statusLine&&a!=SIZE_MINIMIZED&&(arranged.cx!=LOWORD(b)||arranged.cy!=HIWORD(b)))layout();
  return 0;
 case WM_CTLCOLOREDIT:case WM_CTLCOLORSTATIC:{
  auto dc=(HDC)a;auto bg=appearance::color(current?RGB(255,255,255):RGB(249,251,252),appearance::canvas);
  SetBkColor(dc,bg);SetTextColor(dc,appearance::color(RGB(54,67,80),appearance::text));return (LRESULT)appearance::brush(dc,bg);
 }
 case WM_PAINT:{
  PAINTSTRUCT ps;auto dc=BeginPaint(w,&ps);RECT rc;GetClientRect(w,&rc);
  HBRUSH brush=CreateSolidBrush(appearance::color(RGB(224,229,233),appearance::edge));
  auto rule=[&](int y){RECT r{0,y,rc.right,y+1};FillRect(dc,&r,brush);};
  rule(rc.bottom-px(32));if(current)rule(px(68));
  if(current)for(int id:{NEWZIP,TEST,MORE}){
   if(!browseOptions::shown(id))continue;
   RECT button{};GetWindowRect(GetDlgItem(w,id),&button);
   POINT pt{button.left,button.top};ScreenToClient(w,&pt);
   int x=pt.x-px(3);RECT r{x,px(14),x+1,px(55)};FillRect(dc,&r,brush);
  }
  if(!current){
   HomeLayout homeLayout(rc.bottom);
   int cx=rc.right/2,top=homeLayout.title;
   if(homeLayout.icon)DrawIconEx(dc,cx-px(32),top-px(84),logo,px(64),px(64),0,nullptr,DI_NORMAL);
   SetBkMode(dc,TRANSPARENT);SetTextColor(dc,appearance::color(RGB(26,44,60),appearance::text));auto old=SelectObject(dc,big);
   RECT row{px(12),top,rc.right-px(12),top+px(32)};
   DrawTextW(dc,tr(L"将文件拖到这里"),-1,&row,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
   SelectObject(dc,body);SetTextColor(dc,appearance::color(RGB(81,100,116),appearance::muted));
   row.top=top+px(33);row.bottom=homeLayout.top-px(2);
   DrawTextW(dc,tr(L"拖入压缩包查看内容，拖入文件或文件夹创建压缩包"),-1,&row,DT_CENTER|DT_WORDBREAK|DT_NOPREFIX);
   SelectObject(dc,old);
  }else{
   auto paper=appearance::color(RGB(255,255,255),appearance::canvas);
   auto border=appearance::color(RGB(205,216,224),appearance::edge);
   RECT box{px(navigation::Left),px(74),rc.right-px(217),px(103)};
   roundedFace(dc,box,paper,border,5);
   RECT search{rc.right-px(210),px(74),rc.right-px(10),px(103)};
   roundedFace(dc,search,paper,GetFocus()==query?appearance::color(RGB(0,117,105),appearance::accent):border,5);
   RECT glyph{search.left+px(6),search.top,search.left+px(25),search.bottom};
   SetTextColor(dc,appearance::color(RGB(85,107,122),appearance::muted));
   drawClassicIcon(dc,CROSS_SEARCH,glyph,paper,18);
   RECT line{0,px(108),rc.right,px(108)+1};FillRect(dc,&line,brush);
  }
  DeleteObject(brush);EndPaint(w,&ps);return 0;
 }
 case WM_DRAWITEM:paintButton((DRAWITEMSTRUCT*)b);return TRUE;
 case WM_CONTEXTMENU:{
  POINT point{GET_X_LPARAM(b),GET_Y_LPARAM(b)};auto client=point;ScreenToClient(w,&client);
  if(!busy&&client.y>=0&&client.y<px(68)){
   auto menu=CreatePopupMenu();browseOptions::fillToolbar(menu);
   int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,point.x,point.y,0,w,nullptr);
   DestroyMenu(menu);if(id)command(id);return 0;
  }
  break;
 }
 case WM_APPCOMMAND:
  if(GET_APPCOMMAND_LPARAM(b)==APPCOMMAND_BROWSER_FORWARD&&current){command(navigation::Forward);return TRUE;}
  if(GET_APPCOMMAND_LPARAM(b)==APPCOMMAND_BROWSER_BACKWARD&&current){command(navigation::Back);return TRUE;}
  break;
 case WM_COMMAND:
  if(LOWORD(a)==59&&(HIWORD(a)==EN_SETFOCUS||HIWORD(a)==EN_KILLFOCUS)){
   if(appearance::dark)InvalidateRect(query,nullptr,TRUE);
   RECT frame{arranged.cx-px(210),px(74),arranged.cx-px(10),px(103)};
   InvalidateRect(w,&frame,FALSE);return 0;
  }
  if(LOWORD(a)==59&&HIWORD(a)==EN_CHANGE){
   if(!navigation::restoring)navigation::future.clear();
   if(appearance::dark)InvalidateRect(query,nullptr,TRUE);
   if(listBox)refresh();return 0;
  }
  if(LOWORD(a)==61){if(!lastResult.empty())command(REVEAL);return 0;}
  if(HIWORD(a)==BN_CLICKED)command(LOWORD(a));return 0;
 case WM_NOTIFY:{
  auto h=(NMHDR*)b;
  if(appearance::dark&&h->code==NM_CUSTOMDRAW&&appearance::is(h->hwndFrom,L"Button")){
   auto cd=(NMCUSTOMDRAW*)b;
   if(cd->dwDrawStage==CDDS_PREPAINT){
    appearance::face(cd->hdc,cd->rc,h->hwndFrom,cd->uItemState&CDIS_HOT,cd->uItemState&CDIS_SELECTED,cd->uItemState&CDIS_FOCUS);
    return CDRF_SKIPDEFAULT;
   }
  }
  if(h->hwndFrom!=listBox)break;
  if(h->code==LVN_GETDISPINFOW&&current){
   auto& item=((NMLVDISPINFOW*)b)->item;
   if(item.iItem<0||item.iItem>=(int)visible.size()||size_t(visible[item.iItem])>=current->files.size())return 0;
   auto& e=current->files[visible[item.iItem]];S s;
   switch(item.iSubItem){
    case 0:if(e.enc)s=L"◆  ";s+=nameSafety::rowLabel(e.name,e.dir,visible[item.iItem],e.nameClash);break;
    case 1:if(!e.dir||!browsing())s=sizeText(archiveList.stats(e,visible[item.iItem]).bytes);break;
    case 2:if(!browsing()){
     auto value=archiveList.stats(e,visible[item.iItem]);s=value.solid?tr(L"整组压缩"):sizeText(value.packed);
    }break;
    case 3:s=e.stamp;break;case 4:s=e.dir?tr(L"文件夹"):e.method;break;
    case 5:s=nameSafety::visible(P(e.name).parent_path().wstring());break;
   }
   if((item.mask&LVIF_IMAGE)&&thumbnails::grid)item.iImage=thumbnails::icon(item.iItem,e);
   else if(item.mask&LVIF_IMAGE){
    auto& cache=iconCache;
    S ext=e.dir?L"#folder":lower(P(e.name).extension().wstring());if(ext.size()>16||cache.size()>200)ext=L"";
    if(!cache.contains(ext))cache[ext]=archiveIcon(ListView_GetImageList(listBox,LVSIL_SMALL),ext,e.dir);
    item.iImage=cache[ext];
   }
   if((item.mask&LVIF_TEXT)&&item.pszText&&item.cchTextMax>0)lstrcpynW(item.pszText,s.c_str(),item.cchTextMax);return 0;
  }
  if((h->code==LVN_ITEMCHANGED||h->code==LVN_ODSTATECHANGED)&&current&&!sortingList){
   KillTimer(w,97);
   if(ListView_GetSelectedCount(listBox)>1)SetTimer(w,97,90,nullptr);else listStatus();
  }
  if(h->code==NM_CUSTOMDRAW){
   auto cd=(NMLVCUSTOMDRAW*)b;
   if(cd->nmcd.dwDrawStage==CDDS_PREPAINT)return CDRF_NOTIFYPOSTPAINT|(thumbnails::grid?0:CDRF_NOTIFYITEMDRAW);
   if(cd->nmcd.dwDrawStage==CDDS_ITEMPREPAINT)return CDRF_NOTIFYSUBITEMDRAW;
   if(cd->nmcd.dwDrawStage==(CDDS_ITEMPREPAINT|CDDS_SUBITEM)&&!(cd->nmcd.uItemState&CDIS_SELECTED)){
    cd->clrText=cd->iSubItem>=3?appearance::color(RGB(78,98,113),appearance::muted):
                                appearance::color(RGB(29,47,61),appearance::text);
    return CDRF_DODEFAULT;
   }
   if(cd->nmcd.dwDrawStage==CDDS_POSTPAINT&&visible.empty()){
    RECT rc;GetClientRect(listBox,&rc);int cx=rc.right/2,cy=(rc.bottom+px(28))/2;auto dc=cd->nmcd.hdc;
    SetBkMode(dc,TRANSPARENT);SetTextColor(dc,appearance::color(RGB(61,76,89),appearance::text));auto old=SelectObject(dc,big);
    if(!current)DrawIconEx(dc,cx-px(26),cy-px(70),logo,px(52),px(52),0,nullptr,DI_NORMAL);
    RECT row{0,cy-px(6),rc.right,cy+px(24)};
    auto label=!current?tr(L"将文件拖到这里"):browsing()?tr(L"继续搜索其余目录…"):current->locked?tr(L"压缩包的目录已加密"):current->files.empty()?tr(L"空压缩包"):tr(L"没有匹配的文件");
    DrawTextW(dc,label,-1,&row,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
    SelectObject(dc,body);SetTextColor(dc,appearance::color(RGB(104,116,128),appearance::muted));OffsetRect(&row,0,px(32));
    DrawTextW(dc,!current?tr(L"拖入压缩包查看内容，拖入文件或文件夹创建压缩包"):current->locked?tr(L"点击“解压到”并输入密码"):L"",-1,&row,DT_CENTER|DT_SINGLELINE|DT_VCENTER);
    SelectObject(dc,old);
   }
   return CDRF_DODEFAULT;
  }
  if(busy)return 0;
  if(h->code==LVN_COLUMNCLICK)sortColumn(((NMLISTVIEW*)b)->iSubItem);
  if(h->code==LVN_BEGINDRAG){dragSelection();return 0;}
  if(h->code==NM_DBLCLK){if(!current)command(OPEN);else if(!selection().empty())command(VIEW);}
  if(h->code==NM_RCLICK&&current){POINT p;GetCursorPos(&p);popup({{COPYFILES,tr(L"复制\tCtrl+C")},{COPYPATHS,tr(L"复制包内路径\tCtrl+Shift+C")},{PASTEFILES,tr(L"粘贴到包内…\tCtrl+V")},{0,L""},{VIEW,tr(L"预览")},{OFFICE_EDIT,tr(L"编辑 Office 文档…")},{ARCHIVE_EDIT,tr(L"编辑文本…")},{ARCHIVE_RENAME,tr(L"重命名…")},{ARCHIVE_DELETE,tr(L"从包中删除…")},{COMMENT,tr(L"查看注释")},{0,L""},{CHOSEN,tr(L"解压选中项…")},{EXTRACT,tr(L"全部解压到…")},{TEST,tr(L"检查完整性")}},p);}
  return 0;
 }
 case WM_DROPFILES:{
  struct Drop{HDROP files;~Drop(){DragFinish(files);}} drop{(HDROP)a};
  dropped(dropIn::paths(drop.files));return 0;
 }
 case updates::resultMessage:{
  // 解压过程中或窗口最小化时，不打断当前操作。
  if(!updates::checker.approved&&(busy||IsIconic(w)||!IsWindowEnabled(w))){
   SetTimer(w,updates::retryTimer,1500,nullptr);return 0;
  }
  auto result=updates::checker.finish(w);
  if(updates::checker.downloading()){
   SetTimer(w,updates::progressTimer,250,nullptr);layout();showUpdateProgress();
  }else{
   KillTimer(w,updates::progressTimer);
   if(!busy&&!result.empty()){layout();setStatus(result);}
   else if(busy&&updates::checker.approved&&!result.empty())updateNotice=result;
  }
  return 0;
 }
 case thumbnails::Ready:thumbnails::finish(a);return 0;
 case thumbnails::Consider:thumbnails::consider();return 0;
 case WM_TIMER:
  if(a==97){KillTimer(w,97);listStatus();return 0;}
 if(a==thumbnails::Timer){thumbnails::start();return 0;}
 if(a==updates::progressTimer){showUpdateProgress();return 0;}
 if(a==updates::retryTimer){
  KillTimer(w,updates::retryTimer);PostMessageW(w,updates::resultMessage,0,0);return 0;
 }
 if(a==updates::timer){
  SetTimer(w,updates::timer,30*60*1000,nullptr);
  updates::checker.start(w,false);return 0;
 }
 if(busy){
  U n=doneBytes,t=totalBytes,now=GetTickCount64();double sec=(now-started)/1000.;int pc=extraction::runningPercent(n,t);
  bool queued=diskTasks::waiting,canResume=resumable,checking=canResume&&savedProgress.checking;
  U written=n-(canResume?min(n,savedProgress.reusedBytes.load()):0);
  auto speed=transferSpeed.sample(now,written,queued||checking||!workers||!t);
  wchar_t buf[96];swprintf(buf,96,tr(L"   %.1f 秒"),sec);
  S msg=action+L"…"+buf;
  if(workers&&t){
   if(shellTask)msg+=L"    "+to_wstring(pc)+L"%    "+sizeText(n)+L" / "+sizeText(t);
   else{
    msg+=L"    "+to_wstring(workers.load())+tr(L" 线程    ")+to_wstring(pc)+L"%    "+sizeText(n)+L" / "+sizeText(t);
    if(speed)msg+=L"     "+sizeText(speed)+L"/s";
   }
  }
  if(canResume){
   if(checking)msg=tr(L"正在校验已有文件    已复用 ")+to_wstring(savedProgress.reused.load())+tr(L" 个");
   else msg+=tr(L"    可续解");
  }
  auto phase=outputFiles::phase.load();
  if(!phase&&workers&&t&&n>=t&&!checking)phase=L"正在收尾…";
  if(dragOut::state==dragOut::State::Dragging)phase=L"拖到文件夹后松开鼠标，按 Esc 取消";
  if(dragOut::state==dragOut::State::Copying)phase=tr(L"正在复制文件…");
  if(dragOut::state==dragOut::State::Cleaning)phase=tr(L"正在清理临时文件…");
  if(phase)msg=S(tr(phase))+buf;
  if(dragOut::state==dragOut::State::Dragging){
   auto path=dragOut::hoverPath();
   if(!path.empty()){msg=tr(L"松开解压到 ")+nameSafety::visible(path);dragOut::tip.show(w,msg);}
   else dragOut::tip.hide();
  }
  if(browsing())msg=browseStatus();
  if(queued)msg=tr(diskTasks::message);
  setStatus(cancelTask?tr(L"正在取消…"):msg);
  bool rolling=phase||!workers||!t;
  extraction::marquee(progress,rolling);
  if(!rolling)SendMessageW(progress,PBM_SETPOS,pc,0);
  if(shellTask&&!cancelTask&&sec>=0.5&&IsWindowEnabled(w)&&!IsWindowVisible(w))ShowWindow(w,SW_SHOWNOACTIVATE);
 }return 0;
 case FirstPage:showFirstPage(a);return 0;
 case FINISHED:
  finish((Result*)b);
  if(!busy&&!shellTask&&!updateNotice.empty()){
   setStatus(status+L"    "+updateNotice);updateNotice.clear();
  }
  return 0;
 case WM_CLOSE:
  if(busy){closeAfterJob=true;command(CANCELJOB);return 0;}
  if(updates::checker.downloading()){
   int answer=chooseAction(w,tr(L"panZip 更新"),tr(L"更新还在下载"),tr(L"现在退出会取消这次更新。"),
                          {{IDYES,tr(L"继续下载")},{IDNO,tr(L"取消更新并退出")}},IDYES);
   if(answer!=IDNO)return 0;
   updates::checker.cancel();
  }
  DestroyWindow(w);return 0;
 case WM_DESTROY:
  passwordTools::clipboard.expire(w,true);
  thumbnails::suspend();
  if(!shellTask){
   RevokeDragDrop(w);
   if(clipFiles::Clipboard::active&&OleIsCurrentClipboard(clipFiles::Clipboard::active)==S_OK)OleSetClipboard(nullptr);
  }
  PostQuitMessage(0);return 0;
 }
 }catch(...){warning(failure());return 0;}
 return DefWindowProcW(w,m,a,b);
}
// 右键任务只创建进度窗，沿用主窗口的计时、重名处理和任务结束逻辑。
INT_PTR CALLBACK shellTaskProc(HWND w,UINT m,WPARAM a,LPARAM b){
 switch(m){
 case WM_INITDIALOG:
  appearance::dialog(w);
  statusLine=GetDlgItem(w,61);progress=GetDlgItem(w,62);
  SendMessageW(w,WM_SETICON,ICON_BIG,(LPARAM)logo);return TRUE;
 case WM_COMMAND:
  if(LOWORD(a)!=IDCANCEL)return FALSE;
  [[fallthrough]];
 case WM_CLOSE:
  if(busy){command(CANCELJOB);EnableWindow(GetDlgItem(w,IDCANCEL),FALSE);}
  return TRUE;
 case RarPassword:
 case extractionUI::conflictMessage:{
  auto result=proc(w,m,a,b);
  SetWindowLongPtrW(w,DWLP_MSGRESULT,result);return TRUE;
 }
 case WM_TIMER:case FINISHED:case WM_DESTROY:
  proc(w,m,a,b);return TRUE;
 }
 return FALSE;
}
void showStartupNotice(const P& app,menu::Action action,bool empty,bool synced){
 // 更新成功提示只会消费一次。文件关联仍指向旧副本时，下次打开主窗口再提醒。
 if(!shellTask&&action!=menu::Customize&&updates::takeInstallNotice(app)){
  S message=updateSuccess();
  if(empty)setStatus(synced?message:tr(L"已成功更新到 panZip ")+decode(updates::version)+tr(L"    菜单未同步，请打开「工具 → 右键菜单诊断」"));
  else{updateNotice=message;SetWindowTextW(win,decoderTitle(message).c_str());}
 }else if(!synced)setStatus(tr(L"菜单未同步，请打开「工具 → 右键菜单诊断」"));
 else if(empty&&associations::pointsElsewhere(app))
  setStatus(tr(L"打开方式仍指向另一份 panZip。要改用安装版，请选择“工具 → 文件关联”。"));
}
int runApp(HINSTANCE inst,int show,const vector<S>& args){
 appInst=inst;appearance::dark=appearance::preference();
 decodeSandbox::warn=[]{
  S message=S(tr(decodeSandbox::warningText))+tr(L"\n\n确定要继续吗？");
  check(MessageBoxW(win,message.c_str(),tr(L"panZip 兼容模式 · 解码无沙箱保护"),
                    MB_ICONWARNING|MB_OKCANCEL|MB_DEFBUTTON2)==IDOK,L"操作已取消");
 };
 auto com=OleInitialize(nullptr);
 requestArchiveKey=[](const P& path){
  KeyRequest request{path};KeyRequest* empty=nullptr;
  check(pendingRarKey.compare_exchange_strong(empty,&request),tr(L"请先完成上一次密码输入。"));
  SendMessageW(win,RarPassword,0,0);
  pendingRarKey=nullptr;return request.result;
 };
 INITCOMMONCONTROLSEX common{sizeof(common),ICC_LISTVIEW_CLASSES|ICC_TREEVIEW_CLASSES|ICC_PROGRESS_CLASS};InitCommonControlsEx(&common);
 dpi=screenDpi();logo=loadLogo(px(64));
 auto action=args.empty()?menu::Root:menu::parse(args.front());
 shellTask=(action>=menu::Here&&action<=menu::Separate)||action==menu::Shortcut||action==menu::DropZip;
 if(shellTask){
  win=CreateDialogW(inst,MAKEINTRESOURCEW(110),nullptr,shellTaskProc);
  check(win,tr(L"无法打开任务进度窗口。"));
 }else{
  WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=proc;wc.lpszClassName=L"panZipWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hIcon=logo;wc.hbrBackground=(HBRUSH)GetStockObject(WHITE_BRUSH);RegisterClassW(&wc);
  RECT r;SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
  int width=min<int>(px(1010),r.right-r.left-px(32)),height=min<int>(px(645),r.bottom-r.top-px(36));
  auto w=CreateWindowExW(0,wc.lpszClassName,decoderTitle(L"panZip").c_str(),WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,(r.right+r.left-width)/2,(r.bottom+r.top-height)/2,width,height,nullptr,nullptr,inst,nullptr);
  check(w,tr(L"无法打开主窗口。"));
  if(action!=menu::Customize){ShowWindow(w,show);UpdateWindow(w);}
 }
 auto event=action==menu::Root||action==menu::Open?integration::ShellEvent::OpenApp:integration::ShellEvent::ExplorerCommand;
 bool synced=integration::syncShell(executable,event);
 showStartupNotice(executable,action,args.empty(),synced);
 if(!shellTask&&action!=menu::Customize){
  if(associations::takeOffer(executable,args.empty()&&IsWindowVisible(win)&&!IsIconic(win))){
   try{associations::show(win,true);}catch(...){warning(failure());}
  }
  // 等首次设置对话框关闭再检查更新，避免两个提示相互遮挡。
  SetTimer(win,updates::timer,1000,nullptr);
 }
 if(action==menu::Customize){menuEditor::show();DestroyWindow(win);}
 else if(action!=menu::Root){
  try{
   check(args.size()>1,tr(L"没有选中的文件。"));
   vector<P> files;
   for(size_t i=1;i<args.size();i++)files.push_back(fs::absolute(args[i]));
   if(shellTask){
    S title=files.size()==1?files.front().filename().wstring():to_wstring(files.size())+tr(L" 个项目");
    SetWindowTextW(win,decoderTitle(title+L"  -  panZip").c_str());
   }
   if(action==menu::Open)load(files.front());
   else if(action==menu::Shortcut)runPreset(args.front(),files);
   else if(action==menu::DropZip)runZipDrop(files);
   else if(action>=menu::Here&&action<=menu::Smart)batch(files,false,true,action);
   else if(action==menu::Pack||action==menu::Secure||action==menu::Separate)compressFiles(files,false,action==menu::Secure,action==menu::Separate);
   else begin(tr(L"快速压缩"),[=](Result& r){
    r.path=quickPack(files,action==menu::Seven,action==menu::TarGz);r.msg=tr(L"压缩完成");
   });
  }catch(...){warning(failure());}
  if(shellTask&&!busy)DestroyWindow(win);
 }else if(!args.empty()){
  vector<P> paths;for(auto& a:args)paths.push_back(fs::absolute(a));
  if(paths.size()==1&&!fs::is_directory(paths[0]))load(paths[0]);else dropped(paths);
 }
 MSG msg;
 while(GetMessageW(&msg,nullptr,0,0)>0){
  if(shellTask&&IsDialogMessageW(win,&msg))continue;
  if(!shellTask&&thumbnails::grid&&msg.message==WM_MOUSEWHEEL&&(GET_KEYSTATE_WPARAM(msg.wParam)&MK_CONTROL)){
   POINT p{GET_X_LPARAM(msg.lParam),GET_Y_LPARAM(msg.lParam)};RECT rc{};
   if(GetWindowRect(listBox,&rc)&&PtInRect(&rc,p)){thumbnails::zoom(GET_WHEEL_DELTA_WPARAM(msg.wParam));continue;}
  }
  int nav=shellTask?0:navigation::shortcut(msg);
  if(nav||(!shellTask&&msg.message==WM_KEYDOWN)){
   try{
    if(nav){command(nav);continue;}
    bool ctrl=GetKeyState(VK_CONTROL)<0;
    if(!ctrl&&msg.wParam==VK_TAB&&(msg.hwnd==win||IsChild(win,msg.hwnd))){
     bool reverse=GetKeyState(VK_SHIFT)<0;
     HWND next=!current&&!busy&&!reverse&&msg.hwnd==win?welcomeOpen:
               GetNextDlgTabItem(win,msg.hwnd==win?nullptr:msg.hwnd,reverse);
     if(next){
      SendMessageW(win,WM_CHANGEUISTATE,MAKEWPARAM(UIS_CLEAR,UISF_HIDEFOCUS),0);
      SetFocus(next);
     }
     continue;
    }
    if(!ctrl&&msg.wParam==VK_RETURN&&IsChild(win,msg.hwnd)&&appearance::is(msg.hwnd,L"Button")){
     SendMessageW(msg.hwnd,BM_CLICK,0,0);continue;
    }
    if(msg.wParam==VK_SPACE&&msg.hwnd==listBox&&current&&!busy&&previewKeys::plain()&&ListView_GetSelectedCount(listBox)==1){
     int row=ListView_GetNextItem(listBox,-1,LVNI_SELECTED);
     if(row>=0&&row<int(visible.size())&&previewKeys::allowed(*current,current->files[visible[row]])){
      if(!(msg.lParam&(1L<<30)))command(VIEW);
      continue;
     }
    }
    if(ctrl&&msg.hwnd==listBox){
     if(msg.wParam=='C'){command(GetKeyState(VK_SHIFT)<0?COPYPATHS:COPYFILES);continue;}
     if(msg.wParam=='V'){command(PASTEFILES);continue;}
     if(thumbnails::grid){
      if(msg.wParam==VK_ADD||msg.wParam==VK_OEM_PLUS){thumbnails::zoom(WHEEL_DELTA);continue;}
      if(msg.wParam==VK_SUBTRACT||msg.wParam==VK_OEM_MINUS){thumbnails::zoom(-WHEEL_DELTA);continue;}
      if(msg.wParam=='0'){thumbnails::zoom(0);continue;}
     }
    }
    if(ctrl&&msg.wParam=='A'&&msg.hwnd==listBox){ListView_SetItemState(listBox,-1,LVIS_SELECTED,LVIS_SELECTED);continue;}
    if(msg.hwnd==listBox&&(msg.wParam==VK_F2||msg.wParam==VK_DELETE||(ctrl&&msg.wParam==VK_RETURN))){command(msg.wParam==VK_F2?ARCHIVE_RENAME:msg.wParam==VK_DELETE?ARCHIVE_DELETE:ARCHIVE_EDIT);continue;}
    int cmd=ctrl?(msg.wParam=='Z'&&msg.hwnd!=query?UNDO_EXTRACT:msg.wParam=='J'?TASK_CENTER:msg.wParam=='O'?OPEN:msg.wParam=='N'?100:msg.wParam=='F'?(GetKeyState(VK_SHIFT)<0?CROSS_SEARCH:FINDITEM):msg.wParam=='W'?CLEAR:msg.wParam=='E'?EXTRACT:0):msg.wParam==VK_F4?VIEW:msg.wParam==VK_F5?TEST:msg.wParam==VK_RETURN&&msg.hwnd==listBox?VIEW:0;
    if(cmd){command(cmd);continue;}
    if(msg.wParam==VK_ESCAPE){if(busy)command(CANCELJOB);else if(query)SetWindowTextW(query,L"");continue;}
   }catch(...){warning(failure());continue;}
  }
  TranslateMessage(&msg);DispatchMessageW(&msg);
 }
 try{updates::checker.close();}catch(...){MessageBoxW(nullptr,failure().c_str(),tr(L"更新未完成，已保留当前版本"),MB_OK|MB_ICONWARNING);}
 if(SUCCEEDED(com))OleUninitialize();return 0;
}
