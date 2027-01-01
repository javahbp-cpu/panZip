#pragma once
#include <richedit.h>

namespace helpBook {
enum {Search=1900,Topics,Article};
struct Page{
 S title,text;
 vector<CHARRANGE> headings;
};
// 文本手册和内置帮助共用一份内容。方括号标记主题，空行后的第一行是小标题。
inline vector<Page> read(S source){
 erase(source,L'\r');
 vector<Page> pages;
 bool heading=false,license=false;
 for(size_t pos=0;pos<source.size();){
  auto end=source.find(L'\n',pos);
  auto line=source.substr(pos,end-pos);
  pos=end==S::npos?source.size():end+1;
  if(!license&&line.size()>2&&line.front()==L'【'&&line.back()==L'】'){
   pages.push_back({line.substr(1,line.size()-2)});
   license=pages.back().title==L"GNU GPL v3";
   heading=true;continue;
  }
  if(pages.empty())continue;
  auto& p=pages.back();
  if(line.empty()&&(!license||p.text.empty())){heading=true;continue;}
  if(!p.text.empty())p.text+=L'\r';
  if(heading&&!license)p.headings.push_back({LONG(p.text.size()),LONG(p.text.size()+line.size())});
  p.text+=line;heading=false;
 }
 check(!pages.empty(),tr(L"无法读取使用说明。"));
 return pages;
}
struct Dialog{
 static S manual(){
  S text=decode(decodeResource(208));
  if(auto guide=i18n::lookup(L"@help")){
   auto license=text.rfind(L"【GNU GPL v3】");
   if(license!=S::npos)return S(guide)+L"\n\n"+text.substr(license);
  }
  return text;
 }
 vector<Page> pages=read(manual());
 HWND window=nullptr,search=nullptr,list=nullptr,article=nullptr;
 HFONT font=nullptr;
 HMODULE rich=nullptr;
 int scale=96;
 int px(int n)const{return MulDiv(n,scale,96);}
 ~Dialog(){if(font)DeleteObject(font);if(rich)FreeLibrary(rich);}
 COLORREF paper()const{return appearance::color(RGB(255,255,255),appearance::canvas);}
 COLORREF ink()const{return appearance::color(RGB(41,48,57),appearance::text);}
 void layout(){
  RECT r{};GetClientRect(window,&r);
  int side=px(r.right<px(680)?164:202),gap=px(r.right<px(680)?16:30);
  int width=min(px(720),int(r.right)-side-2*gap);
  MoveWindow(search,px(12),px(16),side-px(24),px(29),TRUE);
  MoveWindow(list,0,px(58),side,r.bottom-px(58),TRUE);
  MoveWindow(article,side+(r.right-side-width)/2,px(20),width,r.bottom-px(36),TRUE);
  InvalidateRect(window,nullptr,TRUE);
 }
 void fonts(){
  auto old=font;
  font=CreateFontW(-px(14),0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
  for(auto h:{search,list,article})SendMessageW(h,WM_SETFONT,WPARAM(font),TRUE);
  SendMessageW(search,EM_SETMARGINS,EC_LEFTMARGIN|EC_RIGHTMARGIN,MAKELPARAM(px(6),px(4)));
  SendMessageW(list,LB_SETITEMHEIGHT,0,px(35));
  if(old)DeleteObject(old);
 }
 void draw(const DRAWITEMSTRUCT& info){
  if(info.itemID==UINT(-1))return;
  auto index=SendMessageW(list,LB_GETITEMDATA,info.itemID,0);
  if(size_t(index)>=pages.size())return;
  auto dc=info.hDC;auto r=info.rcItem;
  bool active=info.itemState&ODS_SELECTED;
  auto blue=appearance::color(RGB(21,92,156),appearance::accent);
  auto bg=active?appearance::color(RGB(225,239,252),RGB(43,65,86)):appearance::color(RGB(245,247,250),appearance::surface);
  FillRect(dc,&r,appearance::brush(dc,bg));
  if(active){RECT mark=r;mark.right=px(3);FillRect(dc,&mark,appearance::brush(dc,blue));}
  if(info.itemState&ODS_FOCUS)DrawFocusRect(dc,&r);
  auto old=SelectObject(dc,font);
  SetBkMode(dc,TRANSPARENT);SetTextColor(dc,active?blue:ink());r.left+=px(16);
  DrawTextW(dc,pages[index].title.c_str(),-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS);
  SelectObject(dc,old);
 }
 void render(){
  int row=int(SendMessageW(list,LB_GETCURSEL,0,0));
  auto index=SendMessageW(list,LB_GETITEMDATA,row,0);
  const Page empty{tr(L"没找到相关说明"),tr(L"换个关键词试试，比如“密码”或“续解”。")};
  const auto& p=size_t(index)<pages.size()?pages[index]:empty;
  S text=p.title+L"\r"+p.text;
  if(!rich){
   S plain;for(auto c:text){if(c==L'\r')plain+=L'\n';else plain+=c;}
   S formatted;appendPreviewLines(formatted,plain);SetWindowTextW(article,formatted.c_str());return;
  }
  SendMessageW(article,WM_SETREDRAW,FALSE,0);
  SendMessageW(article,EM_SETBKGNDCOLOR,0,paper());
  SetWindowTextW(article,text.c_str());
  // RichEdit 的段落位置以单个 CR 计数，字号及段距均使用 twip。
  auto format=[&](LONG first,LONG last,int height,int before,int after,bool bold){
   SendMessageW(article,EM_SETSEL,first,last);
   CHARFORMAT2W cf{};cf.cbSize=sizeof(cf);cf.dwMask=CFM_SIZE|CFM_FACE|CFM_BOLD|CFM_COLOR;
   cf.crTextColor=ink();cf.yHeight=height;cf.dwEffects=bold?CFE_BOLD:0;
   wcscpy(cf.szFaceName,L"Microsoft YaHei UI");
   SendMessageW(article,EM_SETCHARFORMAT,SCF_SELECTION,LPARAM(&cf));
   PARAFORMAT2 pf{};pf.cbSize=sizeof(pf);
   pf.dwMask=PFM_SPACEBEFORE|PFM_SPACEAFTER|PFM_LINESPACING;
   pf.dySpaceBefore=before;pf.dySpaceAfter=after;pf.bLineSpacingRule=5;pf.dyLineSpacing=bold?21:25;
   SendMessageW(article,EM_SETPARAFORMAT,0,LPARAM(&pf));
  };
  format(0,-1,225,0,p.headings.empty()?0:85,false);
  format(0,LONG(p.title.size()),345,0,135,true);
  LONG start=LONG(p.title.size()+1);
  for(auto range:p.headings)format(start+range.cpMin,start+range.cpMax,245,135,50,true);
  auto key=field(search);
  auto hit=key.empty()?0:lower(text).find(lower(key));
  if(hit==S::npos)hit=0;
  SendMessageW(article,EM_SETSEL,hit,hit+key.size());
  SendMessageW(article,WM_VSCROLL,SB_TOP,0);
  if(hit){
   SendMessageW(article,EM_SCROLLCARET,0,0);
   // 留出几行下文，避免搜索命中刚好贴着底边。
   if(SendMessageW(article,EM_GETFIRSTVISIBLELINE,0,0)>0)SendMessageW(article,EM_LINESCROLL,0,3);
  }
  SendMessageW(article,WM_SETREDRAW,TRUE,0);InvalidateRect(article,nullptr,TRUE);
 }
 void filter(){
  auto key=lower(field(search));
  SendMessageW(list,WM_SETREDRAW,FALSE,0);SendMessageW(list,LB_RESETCONTENT,0,0);
  // 标题匹配排在正文匹配前。
  for(bool title:{true,false})for(size_t i=0;i<pages.size();++i){
   auto& p=pages[i];
   if((key.empty()||lower(p.title).find(key)!=S::npos)!=title)continue;
   if(!title&&lower(p.text).find(key)==S::npos)continue;
   auto row=SendMessageW(list,LB_ADDSTRING,0,LPARAM(p.title.c_str()));
   if(row>=0)SendMessageW(list,LB_SETITEMDATA,row,i);
  }
  SendMessageW(list,LB_SETCURSEL,0,0);
  SendMessageW(list,WM_SETREDRAW,TRUE,0);InvalidateRect(list,nullptr,TRUE);
  render();
 }
 static LRESULT CALLBACK keys(HWND w,UINT m,WPARAM a,LPARAM b,UINT_PTR,DWORD_PTR ptr){
  auto& d=*reinterpret_cast<Dialog*>(ptr);
  if(m==WM_KEYDOWN){
   if(a=='F'&&(GetKeyState(VK_CONTROL)&0x8000)){SetFocus(d.search);SendMessageW(d.search,EM_SETSEL,0,-1);return 0;}
   if(w==d.search&&a==VK_DOWN){SetFocus(d.list);return 0;}
  }
  return DefSubclassProc(w,m,a,b);
 }
 void init(HWND w){
  window=w;search=GetDlgItem(w,Search);list=GetDlgItem(w,Topics);scale=appearance::dpiFor(w,96);
  SetWindowTextW(w,(tr(L"使用说明  -  panZip ")+decode(updates::version)).c_str());
  wchar_t system[MAX_PATH];auto n=GetSystemDirectoryW(system,MAX_PATH);
  if(n&&n<MAX_PATH)rich=LoadLibraryW((P(system)/L"Msftedit.dll").c_str());
  auto create=[&](LPCWSTR type){
   return CreateWindowExW(0,type,L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL|ES_NOHIDESEL,
                          0,0,0,0,w,HMENU(INT_PTR(Article)),GetModuleHandleW(nullptr),nullptr);
  };
  if(rich)article=create(MSFTEDIT_CLASS);
  if(!article){
   if(rich){FreeLibrary(rich);rich=nullptr;}
   article=create(L"EDIT");
  }
  check(article,tr(L"无法显示使用说明。"));
  for(auto h:{search,list,article})SetWindowSubclass(h,keys,1,DWORD_PTR(this));
  SendMessageW(search,EM_SETCUEBANNER,TRUE,LPARAM(tr(L"搜索使用说明")));
  SendMessageW(search,EM_SETLIMITTEXT,100,0);
  appearance::dialog(w);fonts();
  MONITORINFO monitor{sizeof(monitor)};
  if(GetMonitorInfoW(MonitorFromWindow(GetParent(w),MONITOR_DEFAULTTONEAREST),&monitor)){
   auto r=monitor.rcWork;
   int width=min<int>(px(900),r.right-r.left-px(24)),height=min<int>(px(636),r.bottom-r.top-px(24));
   SetWindowPos(w,nullptr,(r.right+r.left-width)/2,(r.bottom+r.top-height)/2,width,height,SWP_NOZORDER|SWP_NOACTIVATE);
  }
  layout();filter();
 }
};
inline INT_PTR CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
 auto d=reinterpret_cast<Dialog*>(GetWindowLongPtrW(w,GWLP_USERDATA));
 try{
  if(m==WM_INITDIALOG){
   d=reinterpret_cast<Dialog*>(b);SetWindowLongPtrW(w,GWLP_USERDATA,b);
   d->init(w);SetFocus(d->list);return FALSE;
  }
  if(!d)return FALSE;
  if(m==WM_GETMINMAXINFO){((MINMAXINFO*)b)->ptMinTrackSize={d->px(500),d->px(320)};return TRUE;}
  if(m==WM_CTLCOLORDLG)return INT_PTR(appearance::brush(HDC(a),d->paper()));
  if(m==WM_CTLCOLORLISTBOX)return INT_PTR(appearance::brush(HDC(a),appearance::color(RGB(245,247,250),appearance::surface)));
  if(m==WM_DRAWITEM&&a==Topics){d->draw(*(DRAWITEMSTRUCT*)b);return TRUE;}
  if(m==WM_SIZE&&a!=SIZE_MINIMIZED&&d->article){d->layout();return TRUE;}
  if(m==WM_DPICHANGED&&d->article){
   auto r=(RECT*)b;d->scale=HIWORD(a);d->fonts();
   SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER|SWP_NOACTIVATE);
   d->layout();d->render();return TRUE;
  }
  if((m==WM_SETTINGCHANGE||m==WM_THEMECHANGED)&&d->article)d->render();
  if(m==WM_COMMAND){
   if(LOWORD(a)==Search&&HIWORD(a)==EN_CHANGE){d->filter();return TRUE;}
   if(LOWORD(a)==Topics&&HIWORD(a)==LBN_SELCHANGE){d->render();return TRUE;}
   if(LOWORD(a)==IDOK){SetFocus(d->article);return TRUE;}
   if(LOWORD(a)==IDCANCEL&&!field(d->search).empty()){SetWindowTextW(d->search,L"");return TRUE;}
   if(LOWORD(a)==IDCANCEL){EndDialog(w,0);return TRUE;}
  }
  if(m==WM_CLOSE){EndDialog(w,0);return TRUE;}
 }catch(...){warning(failure(),w);EndDialog(w,0);return TRUE;}
 return FALSE;
}
inline void show(HWND owner){
 Dialog d;
 check(DialogBoxParamW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(113),owner,proc,LPARAM(&d))!=-1,tr(L"无法打开使用说明。"));
}
}
