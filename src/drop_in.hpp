#pragma once
namespace dropIn {
// 只在拖入时显示目标，不占常驻工具栏。拖到下半区仍沿用原来的打开、批量解压和新建逻辑。
inline bool upper(HWND owner,POINTL screen){
 POINT pt{screen.x,screen.y};RECT r{};
 return ScreenToClient(owner,&pt)&&GetClientRect(owner,&r)&&PtInRect(&r,pt)&&pt.y<r.bottom/2;
}
inline void addFiles(const vector<P>& files){
 auto a=current;
 if(!a||files.empty()||busy)return;
 editable(*a);
 auto dir=files.front().parent_path();
 vector<S> paths;
 for(auto& file:files){
  check(file.is_absolute()&&file.parent_path()==dir&&!file.filename().empty(),tr(L"请从同一个文件夹拖入要添加的项目。"));
  paths.push_back(file.filename().wstring());
 }
 auto folder=folderPrefix;
 S detail=nameSafety::visible(a->file.filename().native()+L"\\"+folder)+tr(L"\n原包会保留为 .bak 备份。");
 auto prompt=files.size()==1?tr(L"添加「")+nameSafety::visible(paths.front())+tr(L"」？"):tr(L"添加这 ")+to_wstring(files.size())+tr(L" 个项目？");
 if(chooseAction(win,tr(L"添加文件"),prompt.c_str(),detail.c_str(),{{IDYES,tr(L"添加")},{IDCANCEL,tr(L"取消")}})!=IDYES||a!=current||busy||folder!=folderPrefix)return;
 begin(tr(L"添加并校验"),[a,paths=std::move(paths),dir,folder](Result& r){
  r.path=modify(*a,Edit::Add,paths,dir,folder);r.msg=tr(L"已添加，原包备份");r.opened=make_shared<Archive>(inspect(a->file));
  r.added=folder+paths.front();
 });
}
inline vector<P> paths(HDROP files){
 UINT count=DragQueryFileW(files,UINT_MAX,nullptr,0);
 vector<P> result;fengzip::DirectoryBudget budget{fengzip::zipEntries,fengzip::zipDirectoryBytes/sizeof(wchar_t)};
 for(UINT i=0;i<count;i++){
  UINT n=DragQueryFileW(files,i,nullptr,0);
  check(n&&n<32768&&budget.take(n),tr(L"拖入的路径过长或项目过多，请分批操作。"));
  S path(n+1,0);check(DragQueryFileW(files,i,path.data(),n+1)==n,tr(L"无法读取拖入的路径。"));
  path.resize(n);result.emplace_back(std::move(path));
 }
 return result;
}
inline LRESULT CALLBACK paint(HWND w,UINT m,WPARAM a,LPARAM b,UINT_PTR,DWORD_PTR){
 if(m==WM_NCHITTEST)return HTTRANSPARENT;
 if(m==WM_ERASEBKGND)return TRUE;
 if(m!=WM_PAINT)return DefSubclassProc(w,m,a,b);
 PAINTSTRUCT ps{};auto dc=BeginPaint(w,&ps);
 RECT box{};GetClientRect(w,&box);
 FillRect(dc,&box,appearance::brush(dc,appearance::color(RGB(248,249,251),appearance::canvas)));
 auto old=SelectObject(dc,big);SetBkMode(dc,TRANSPARENT);
 for(int i:{0,1}){
  RECT row{0,i*box.bottom/2,box.right,(i+1)*box.bottom/2};InflateRect(&row,-px(14),-px(7));
  bool active=GetWindowLongPtrW(w,GWLP_USERDATA)==i;
  auto ink=appearance::color(RGB(22,93,177),appearance::accent);
  auto fill=active?appearance::color(RGB(230,242,255),RGB(36,56,78)):appearance::color(RGB(255,255,255),appearance::surface);
  FillRect(dc,&row,appearance::brush(dc,fill));
  FrameRect(dc,&row,appearance::brush(dc,active?ink:appearance::color(RGB(212,219,228),appearance::edge)));
  SetTextColor(dc,active?ink:appearance::color(RGB(47,55,67),appearance::text));
  S label=i?tr(L"单独打开或新建压缩包"):folderPrefix.empty()?S(tr(L"添加到压缩包根目录")):tr(L"添加到「")+navigation::caption(folderPrefix.size())+tr(L"」");
  InflateRect(&row,-px(16),0);
  DrawTextW(dc,label.c_str(),-1,&row,DT_CENTER|DT_SINGLELINE|DT_VCENTER|DT_END_ELLIPSIS|DT_NOPREFIX);
 }
 SelectObject(dc,old);EndPaint(w,&ps);return 0;
}
struct Target final:IDropTarget {
 atomic<ULONG> refs=1;
 HWND owner,overlay=nullptr;
 weak_ptr<Archive> before;
 bool accept=false;
 FORMATETC format{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
 explicit Target(HWND w):owner(w){}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out)override{
  if(!out)return E_POINTER;
  *out=nullptr;
  if(iid!=IID_IUnknown&&iid!=IID_IDropTarget)return E_NOINTERFACE;
  *out=static_cast<IDropTarget*>(this);AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{auto n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE DragLeave()override{
  if(overlay)DestroyWindow(overlay);
  overlay=nullptr;before.reset();accept=false;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data,DWORD,POINTL pt,DWORD* effect)override{
  DragLeave();
  // 悬停时不请求数据，避免迫使拖出方提前解压。
  accept=(!busy||reading)&&data&&data->QueryGetData(&format)==S_OK&&(*effect&DROPEFFECT_COPY);
  if(accept&&!busy&&current&&acceptsAddition(*current)){
   before=current;RECT box{};GetClientRect(owner,&box);
   overlay=CreateWindowExW(WS_EX_NOACTIVATE,L"STATIC",L"",WS_CHILD,0,0,box.right,box.bottom,owner,nullptr,appInst,nullptr);
   if(overlay&&SetWindowSubclass(overlay,paint,1,0)){
    SetWindowLongPtrW(overlay,GWLP_USERDATA,-1);
    SetWindowPos(overlay,HWND_TOP,0,0,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOMOVE|SWP_SHOWWINDOW);
   }else DragLeave();
  }
  return DragOver(0,pt,effect);
 }
 HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL pt,DWORD* effect)override{
  if(overlay){
   int zone=upper(owner,pt)?0:1;
   if(SetWindowLongPtrW(overlay,GWLP_USERDATA,zone)!=zone)InvalidateRect(overlay,nullptr,FALSE);
  }
  *effect=accept&&(!busy||reading)?(*effect&DROPEFFECT_COPY):DROPEFFECT_NONE;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE Drop(IDataObject* data,DWORD,POINTL pt,DWORD* effect)override{
  bool add=overlay&&upper(owner,pt);
  auto destination=before.lock();auto folder=folderPrefix;
  bool take=accept&&(*effect&DROPEFFECT_COPY)&&(!overlay||destination==current);
  DragLeave();*effect=DROPEFFECT_NONE;
  if(!take||!data)return S_OK;
  STGMEDIUM storage{};
  auto hr=data->GetData(&format,&storage);
  if(FAILED(hr))return hr;
  struct ReleaseData{STGMEDIUM* st;~ReleaseData(){ReleaseStgMedium(st);}} release{&storage};
  try{
   check(storage.tymed==TYMED_HGLOBAL&&storage.hGlobal,tr(L"没有可用的文件路径。"));
   auto files=paths((HDROP)storage.hGlobal);
   if(files.empty())return S_OK;
   if(add&&(busy||!destination||destination!=current||folder!=folderPrefix))return S_OK;
   if(add)addFiles(files);else dropped(std::move(files));
   *effect=DROPEFFECT_COPY;
  }catch(...){warning(failure());}
  return S_OK;
 }
};
inline void install(HWND w){
 auto target=new Target(w);
 if(FAILED(RegisterDragDrop(w,target)))DragAcceptFiles(w,TRUE);
 target->Release();
}
}
