#pragma once
#include <dwmapi.h>

namespace appearance {
inline bool dark=false;
constexpr COLORREF canvas=RGB(30,32,36),surface=RGB(43,46,51),edge=RGB(73,78,86);
constexpr COLORREF text=RGB(235,238,242),muted=RGB(178,186,196),accent=RGB(120,188,242);
inline COLORREF color(COLORREF day,COLORREF night){return dark?night:day;}
inline int dpiFor(HWND w,int fallback){
 using Fn=UINT(WINAPI*)(HWND);
 static auto get=reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
 UINT value=get&&w?get(w):0;
 return value?int(value):fallback;
}
inline int scale(HWND w,int n){
 static int system=[](){auto dc=GetDC(nullptr);int d=dc?GetDeviceCaps(dc,LOGPIXELSX):96;if(dc)ReleaseDC(nullptr,dc);return d;}();
 return MulDiv(n,dpiFor(w,system),96);
}
inline int scrollWidth(int scale){
 using Fn=int(WINAPI*)(int,UINT);
 static auto get=reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetSystemMetricsForDpi"));
 return get?get(SM_CXVSCROLL,scale):GetSystemMetrics(SM_CXVSCROLL);
}
inline bool preference(){
 HIGHCONTRASTW hc{sizeof(hc)};
 if(!SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0)||(hc.dwFlags&HCF_HIGHCONTRASTON))return false;
 DWORD light=1,n=sizeof(light);
 return !RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&n)&&!light;
}
inline bool is(HWND w,const wchar_t* type){
 wchar_t name[48]{};
 return GetClassNameW(w,name,48)&&!_wcsicmp(name,type);
}
inline HBRUSH brush(HDC dc,COLORREF bg){
 SetDCBrushColor(dc,bg);return (HBRUSH)GetStockObject(DC_BRUSH);
}
inline void caption(HWND w){
 BOOL use=dark;
 if(FAILED(DwmSetWindowAttribute(w,20,&use,sizeof(use))))DwmSetWindowAttribute(w,19,&use,sizeof(use));
}
inline void face(HDC dc,RECT r,HWND w,bool hot,bool down,bool focused){
 auto style=GetWindowLongW(w,GWL_STYLE)&BS_TYPEMASK;
 bool enabled=IsWindowEnabled(w),box=style==BS_AUTOCHECKBOX;
 int unit=max(1L,(r.bottom-r.top)/16);
 auto bg=box?canvas:down?RGB(51,78,100):hot?RGB(59,65,74):surface;
 FillRect(dc,&r,brush(dc,bg));
 if(box){
  int width=min<int>(r.bottom-r.top,MulDiv(14,dpiFor(w,96),96));
  RECT mark{r.left,(r.bottom-width)/2,r.left+width,(r.bottom+width)/2};
  DrawFrameControl(dc,&mark,DFC_BUTTON,DFCS_BUTTONCHECK|(SendMessageW(w,BM_GETCHECK,0,0)==BST_CHECKED?DFCS_CHECKED:0)|(enabled?0:DFCS_INACTIVE));
  r.left+=width+4*unit;
 }else FrameRect(dc,&r,brush(dc,enabled&&(focused||style==BS_DEFPUSHBUTTON)?accent:edge));
 wchar_t label[160]{};GetWindowTextW(w,label,160);
 SetTextColor(dc,enabled?text:RGB(142,150,160));SetBkMode(dc,TRANSPARENT);
 DrawTextW(dc,label,-1,&r,DT_VCENTER|DT_SINGLELINE|DT_END_ELLIPSIS|(box?DT_LEFT:DT_CENTER));
 if(focused){InflateRect(&r,-2,-2);DrawFocusRect(dc,&r);}
}
inline LRESULT CALLBACK listProc(HWND w,UINT msg,WPARAM a,LPARAM b,UINT_PTR,DWORD_PTR archive){
 if(msg==WM_NOTIFY&&(dark||archive)){
  auto cd=(NMCUSTOMDRAW*)b;
  if(cd->hdr.code==NM_CUSTOMDRAW&&cd->hdr.hwndFrom==ListView_GetHeader(w)){
   auto bg=color(RGB(242,246,249),surface);
   if(cd->dwDrawStage==CDDS_PREPAINT){
    FillRect(cd->hdc,&cd->rc,brush(cd->hdc,bg));return CDRF_NOTIFYITEMDRAW|CDRF_NOTIFYPOSTPAINT;
   }
   if(cd->dwDrawStage==CDDS_POSTPAINT){
    auto header=cd->hdr.hwndFrom;RECT right{},item{};
    GetClientRect(header,&right);
    int n=Header_GetItemCount(header);
    if(n>0&&Header_GetItemRect(header,n-1,&item)&&item.right<right.right){
     right.left=item.right;FillRect(cd->hdc,&right,brush(cd->hdc,bg));
    }
   }
   if(cd->dwDrawStage==CDDS_ITEMPREPAINT){
    wchar_t label[128]{};HDITEMW item{};item.mask=HDI_TEXT|HDI_FORMAT;item.pszText=label;item.cchTextMax=128;
    if(!Header_GetItem(cd->hdr.hwndFrom,int(cd->dwItemSpec),&item))return CDRF_DODEFAULT;
    RECT r=cd->rc;FillRect(cd->hdc,&r,brush(cd->hdc,cd->uItemState&CDIS_HOT?color(RGB(227,236,242),edge):bg));
    InflateRect(&r,-MulDiv(7,dpiFor(w,96),96),0);
    auto ink=color(RGB(65,86,103),text);
    SetTextColor(cd->hdc,ink);SetBkMode(cd->hdc,TRANSPARENT);
    if(archive&&(item.fmt&(HDF_SORTUP|HDF_SORTDOWN))){
     int delta=MulDiv(4,dpiFor(w,96),96),x=(item.fmt&HDF_RIGHT)?r.left+delta:r.right-delta;
     int y=(r.top+r.bottom)/2,dir=(item.fmt&HDF_SORTUP)?1:-1;
     auto pen=SelectObject(cd->hdc,GetStockObject(DC_PEN));SetDCPenColor(cd->hdc,ink);
     MoveToEx(cd->hdc,x-delta,y+dir*delta/2,nullptr);LineTo(cd->hdc,x,y-dir*delta/2);
     LineTo(cd->hdc,x+delta,y+dir*delta/2);SelectObject(cd->hdc,pen);
     if(item.fmt&HDF_RIGHT)r.left+=delta*3;else r.right-=delta*3;
    }
    DrawTextW(cd->hdc,label,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|((item.fmt&HDF_RIGHT)?DT_RIGHT:DT_LEFT));
    return CDRF_SKIPDEFAULT;
   }
  }
 }
 return DefSubclassProc(w,msg,a,b);
}
inline void listColors(HWND list,bool archive=false){
 SetWindowTheme(list,dark?L"DarkMode_Explorer":L"Explorer",nullptr);
 ListView_SetBkColor(list,dark?canvas:GetSysColor(COLOR_WINDOW));
 ListView_SetTextBkColor(list,dark?canvas:GetSysColor(COLOR_WINDOW));
 ListView_SetTextColor(list,dark?text:GetSysColor(COLOR_WINDOWTEXT));
 // 切换主题时保留主列表的表头样式。
 DWORD_PTR existing=0;
 if(!GetWindowSubclass(list,listProc,1,&existing)||archive)SetWindowSubclass(list,listProc,1,archive);
 InvalidateRect(list,nullptr,TRUE);
}
inline BOOL CALLBACK styleChild(HWND c,LPARAM){
 if(is(c,WC_LISTVIEWW))listColors(c);
 else if(is(c,PROGRESS_CLASSW)){
  SetWindowTheme(c,dark?L"":nullptr,dark?L"":nullptr);
  SendMessageW(c,PBM_SETBKCOLOR,0,dark?surface:CLR_DEFAULT);
  SendMessageW(c,PBM_SETBARCOLOR,0,dark?accent:CLR_DEFAULT);
 }
 else if(is(c,L"Edit")||is(c,L"ComboBox"))SetWindowTheme(c,dark?L"DarkMode_Explorer":nullptr,nullptr);
 return TRUE;
}
inline void apply(HWND w){
 caption(w);
 EnumChildWindows(w,styleChild,0);
 RedrawWindow(w,nullptr,nullptr,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN|RDW_FRAME);
}
inline LRESULT CALLBACK dialogProc(HWND w,UINT m,WPARAM a,LPARAM b,UINT_PTR,DWORD_PTR){
 if(m==WM_SETTINGCHANGE||m==WM_THEMECHANGED){
  dark=preference();apply(w);
 }
 if(dark){
  if(m==WM_CTLCOLORDLG||m==WM_CTLCOLORSTATIC||m==WM_CTLCOLOREDIT||m==WM_CTLCOLORLISTBOX||m==WM_CTLCOLORBTN){
   auto dc=(HDC)a;
   auto bg=m==WM_CTLCOLOREDIT||m==WM_CTLCOLORLISTBOX||(m==WM_CTLCOLORSTATIC&&is((HWND)b,L"Edit"))?surface:canvas;
   SetTextColor(dc,IsWindowEnabled((HWND)b)?text:muted);SetBkColor(dc,bg);
   return (LRESULT)brush(dc,bg);
  }
  if(m==WM_NOTIFY){
   auto cd=(NMCUSTOMDRAW*)b;
   if(cd->hdr.code==NM_CUSTOMDRAW&&cd->dwDrawStage==CDDS_PREPAINT&&is(cd->hdr.hwndFrom,L"Button")){
    auto c=cd->hdr.hwndFrom;auto state=cd->uItemState;
    face(cd->hdc,cd->rc,c,state&CDIS_HOT,state&CDIS_SELECTED,state&CDIS_FOCUS);
    return CDRF_SKIPDEFAULT;
   }
  }
 }
 return DefSubclassProc(w,m,a,b);
}
inline void dialog(HWND w){
 i18n::localizeDialog(w);
 SetWindowSubclass(w,dialogProc,1,0);
 if(dark)apply(w);
}
}
