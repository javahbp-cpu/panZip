#pragma once
namespace navigation {
enum {Back=130,Forward,Up,First};
constexpr int Slots=8,Left=142;
HWND back,forwardButton,up;
bool restoring=false;
struct Crumb{HWND button{};size_t end{};};
Crumb crumbs[Slots];
vector<BrowseLocation> history,future;
bool handles(int id){return id>=Back&&id<First+Slots;}
bool isCurrent(int id){return id>=First&&id<First+Slots&&crumbs[id-First].end==folderPrefix.size();}
void create(){
 back=child(L"BUTTON",L"←",BS_OWNERDRAW,Back);
 forwardButton=child(L"BUTTON",L"→",BS_OWNERDRAW,Forward);
 up=child(L"BUTTON",tr(L"↑ 上一级"),BS_OWNERDRAW,Up);
}
// 包里可能没有单独的父目录条目，按原始路径分隔符定位，显示名只用于绘制。
size_t parent(size_t end){
 if(end<2)return 0;
 auto pos=folderPrefix.rfind(L'\\',end-2);
 return pos==S::npos?0:pos+1;
}
S caption(size_t end){
 size_t start=parent(end);
 return nameSafety::visible(folderPrefix.substr(start,end-start-1));
}
void arrange(int width){
 bool open=bool(current),inside=open&&!folderPrefix.empty();
 ShowWindow(forwardButton,open?SW_SHOW:SW_HIDE);ShowWindow(back,open?SW_SHOW:SW_HIDE);ShowWindow(up,open?SW_SHOW:SW_HIDE);
 ShowWindow(pathBar,open&&!inside?SW_SHOW:SW_HIDE);
 if(open){
  MoveWindow(back,px(6),px(75),px(36)-px(6),px(27),TRUE);
  MoveWindow(forwardButton,px(36),px(75),px(66)-px(36),px(27),TRUE);
  EnableWindow(forwardButton,!busy&&!future.empty());
  MoveWindow(up,px(66),px(75),px(74),px(27),TRUE);
  EnableWindow(back,!busy&&(!history.empty()||GetWindowTextLengthW(query)));
  EnableWindow(up,!busy&&inside);
 }
 int x=px(Left+3),room=max(0,width-px(220)-x),count=0;
 auto place=[&](size_t end,const S& label,int span){
  auto& slot=crumbs[count];
  if(!slot.button)slot.button=child(L"BUTTON",L"",BS_OWNERDRAW,First+count);
  slot.end=end;++count;
  SetWindowTextW(slot.button,label.c_str());
  EnableWindow(slot.button,!busy&&end!=folderPrefix.size());
  MoveWindow(slot.button,x,px(77),span,px(23),TRUE);ShowWindow(slot.button,SW_SHOW);
  x+=span;room-=span;
 };
 if(inside){
  place(0,tr(L"根目录"),min(room,px(54)));
  // 从末尾保留能放下的层级，省略号列出其余目录。控件数量不随路径深度增长。
  struct Part{size_t end;S name;int width;};
  vector<Part> tail;
  auto dc=GetDC(win);auto old=SelectObject(dc,body);
  int left=room;
  for(size_t end=folderPrefix.size();end;end=parent(end)){
   bool more=parent(end)!=0;
   if(tail.size()>=size_t(Slots-(more?2:1)))break;
   auto name=caption(end);SIZE size{};
   GetTextExtentPoint32W(dc,name.c_str(),int(name.size()),&size);
   int available=max(0,left-(more?px(36):0));
   int span=min(px(200),int(size.cx)+px(26));
   if(!tail.empty()&&span>available)break;
   span=min(span,available);
   tail.push_back({end,std::move(name),span});left-=span;
  }
  SelectObject(dc,old);ReleaseDC(win,dc);
  if(parent(tail.back().end))place(S::npos,L"…",min(room,px(36)));
  for(auto it=tail.rbegin();it!=tail.rend();++it)place(it->end,it->name,it->width);
 }else if(open)MoveWindow(pathBar,x,px(80),room,px(20),TRUE);
 for(;count<Slots;++count)if(crumbs[count].button)ShowWindow(crumbs[count].button,SW_HIDE);
}
vector<size_t> hiddenLevels(){
 vector<size_t> ends;
 for(size_t end=parent(crumbs[2].end);end;end=parent(end))ends.push_back(end);
 reverse(ends.begin(),ends.end());
 return ends;
}
size_t chooseHidden(){
 auto ends=hiddenLevels();
 auto menu=CreatePopupMenu();if(!menu)return S::npos;
 for(size_t i=0;i<ends.size();++i){
  S label=to_wstring(i+1)+L"   ";
  for(auto c:caption(ends[i])){if(c==L'&')label+=c;label+=c;}
  AppendMenuW(menu,MF_STRING,i+1,label.c_str());
 }
 RECT rc{};GetWindowRect(crumbs[1].button,&rc);
 UINT selected=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_NONOTIFY,rc.left,rc.bottom,0,win,nullptr);
 DestroyMenu(menu);
 return selected&&selected<=ends.size()?ends[selected-1]:S::npos;
}
void saveLocation(vector<BrowseLocation>& stack,S filter,int entry=-1){
 if(entry<0&&ListView_GetSelectedCount(listBox)==1){
  int row=ListView_GetNextItem(listBox,-1,LVNI_SELECTED);
  if(row>=0&&row<int(visible.size()))entry=visible[row];
 }
 if(stack.size()>=64)stack.erase(stack.begin());
 stack.push_back({std::move(filter),!folderPrefix.empty(),entry,ListView_GetTopIndex(listBox)});
}
void remember(S filter,int entry=-1){
 future.clear();saveLocation(history,std::move(filter),entry);
}
void show(const BrowseLocation& location){
 struct Restore{~Restore(){restoring=false;}} guard;
 restoring=true;
 folderPrefix=location.folder?location.filter:S{};
 if(field(query)!=location.filter)SetWindowTextW(query,location.filter.c_str());else refresh();
 if(location.top>0&&location.top<int(visible.size())){
  RECT item{};
  if(ListView_GetItemRect(listBox,0,&item,LVIR_BOUNDS))
   ListView_Scroll(listBox,0,(location.top-ListView_GetTopIndex(listBox))*(item.bottom-item.top));
 }else if(!visible.empty())ListView_EnsureVisible(listBox,0,FALSE);
 // 排序会改变行号，同名条目也必须按原始序号找回。
 auto it=location.entry<0?visible.end():find(visible.begin(),visible.end(),location.entry);
 int row=it==visible.end()?-1:int(it-visible.begin());
 ListView_SetSelectionMark(listBox,row);
 if(row>=0){
  ListView_SetItemState(listBox,row,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
  ListView_EnsureVisible(listBox,row,FALSE);
 }
 SetFocus(listBox);
}
void enter(S prefix,int entry){
 remember(field(query),entry);
 show({std::move(prefix),true,-1,0});
}
void go(int id){
 if(!current||busy)return;
 if(id==Forward){
  if(future.empty())return;
  saveLocation(history,field(query));
  auto next=std::move(future.back());future.pop_back();show(next);return;
 }
 if(id==Back&&(!history.empty()||GetWindowTextLengthW(query)))saveLocation(future,field(query));
 if(id==Back&&!history.empty()){
  auto last=std::move(history.back());history.pop_back();show(last);return;
 }
 if(folderPrefix.empty()){
  if(id==Back&&GetWindowTextLengthW(query))show({{},false,-1,0});
  return;
 }
 size_t end=parent(folderPrefix.size());
 if(id>=First){
  auto& slot=crumbs[id-First];
  if(!(GetWindowLongW(slot.button,GWL_STYLE)&WS_VISIBLE))return;
  end=slot.end==S::npos?chooseHidden():slot.end;
  if(end>=folderPrefix.size())return;
 }
 auto childName=folderPrefix.substr(0,folderPrefix.find(L'\\',end));
 int selected=-1;
 for(int i=0;i<int(current->files.size());++i){
  auto& file=current->files[i];
  if(file.dir&&file.name==childName){selected=i;break;}
 }
 if(id!=Back)remember(folderPrefix);
 show({folderPrefix.substr(0,end),end!=0,selected,0});
}
int shortcut(const MSG& msg){
 if(msg.message!=WM_KEYDOWN&&msg.message!=WM_SYSKEYDOWN&&msg.message!=WM_XBUTTONUP)return 0;
 if(!current||busy||(msg.hwnd!=win&&!IsChild(win,msg.hwnd)))return 0;
 if(msg.message==WM_XBUTTONUP&&GET_XBUTTON_WPARAM(msg.wParam)==XBUTTON1)return Back;
 if(!future.empty()&&((msg.message==WM_XBUTTONUP&&GET_XBUTTON_WPARAM(msg.wParam)==XBUTTON2)||
    (msg.message==WM_KEYDOWN&&msg.wParam==VK_BROWSER_FORWARD)))return Forward;
 if(msg.message==WM_SYSKEYDOWN&&(msg.lParam&(1L<<29)))
  return msg.wParam==VK_LEFT?Back:msg.wParam==VK_RIGHT?Forward:msg.wParam==VK_UP?Up:0;
 if(msg.message==WM_KEYDOWN&&(msg.wParam==VK_BROWSER_BACK||
    (msg.wParam==VK_BACK&&msg.hwnd!=query)))return Back;
 return 0;
}
}
