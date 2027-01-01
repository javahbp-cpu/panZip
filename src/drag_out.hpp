#pragma once
#include "drag_target.hpp"
namespace dragOut {
enum class State{Idle,Dragging,Preparing,Copying,Cleaning};
inline State state=State::Idle; // 只在窗口线程访问。
inline dragTarget::Hover* active=nullptr;
// 拖到另一块屏幕时主窗口可能被遮住。只在位置已核实时显示路径，不抢焦点或接收拖放。
struct PathTip{
 HWND window{};
 TOOLINFOW tool{sizeof(tool)};
 S text;
 void hide(){
  if(window)DestroyWindow(window);
  window=nullptr;text.clear();
 }
 void show(HWND owner,const S& label){
  if(label.empty()){hide();return;}
  if(!window){
   window=CreateWindowExW(WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TRANSPARENT,TOOLTIPS_CLASSW,nullptr,
     WS_POPUP|TTS_NOPREFIX|TTS_ALWAYSTIP,0,0,0,0,owner,nullptr,appInst,nullptr);
   if(!window)return;
   tool.hwnd=owner;tool.uFlags=TTF_TRACK|TTF_ABSOLUTE|TTF_TRANSPARENT;tool.uId=1;
   text=label;tool.lpszText=text.data();
   if(!SendMessageW(window,TTM_ADDTOOLW,0,(LPARAM)&tool)){hide();return;}
   SendMessageW(window,TTM_SETMAXTIPWIDTH,0,appearance::scale(owner,450));
  }else if(text!=label){
   text=label;tool.lpszText=text.data();
   SendMessageW(window,TTM_UPDATETIPTEXTW,0,(LPARAM)&tool);
  }
  POINT point{};
  if(!GetCursorPos(&point)){hide();return;}
  auto offset=appearance::scale(owner,24);
  SendMessageW(window,TTM_TRACKPOSITION,0,MAKELPARAM(point.x+offset,point.y+offset));
  SendMessageW(window,TTM_TRACKACTIVATE,TRUE,(LPARAM)&tool);
 }
};
inline PathTip tip;
inline S hoverPath(){
 try{if(active&&state==State::Dragging)return active->update();}catch(...){}
 return {};
}

// 文件与 PIDL 都归工作线程。同步交给窗口线程做 OLE 拖放，返回后再清理临时目录。
struct Items{
 PIDLIST_ABSOLUTE parent=nullptr;
 vector<PIDLIST_ABSOLUTE> owned;
 vector<PCUITEMID_CHILD> children;
 Items()=default;
 Items(const Items&)=delete;
 ~Items(){for(auto p:owned)ILFree(p);if(parent)ILFree(parent);}
 HRESULT dataObject(IDataObject** out){
  return SHCreateDataObject(parent,UINT(children.size()),children.data(),nullptr,IID_PPV_ARGS(out));
 }
 void load(const P& folder,const vector<P>& files){
  parent=ILCreateFromPathW(folder.c_str());check(parent!=nullptr,tr(L"临时文件夹不可用。"));
  owned.reserve(files.size());children.reserve(files.size());
  for(auto& file:files){
   checkpoint();
   auto item=ILCreateFromPathW(file.c_str());check(item!=nullptr,tr(L"无法准备拖出的文件。"));
   owned.push_back(item);children.push_back(ILFindLastID(item));
  }
 }
};
inline vector<P> collect(const Archive& a,const vector<int>& selected,const vector<int>& ids,const P& stage,P& folder){
 check(!selected.empty()&&!ids.empty(),tr(L"没有可拖出的文件。"));
 // 同一目录的选项需要一个确定的解压基准目录。不能靠路径是否存在猜测，
 // 否则选中 docs 时可能交给资源管理器的却是 docs\docs。
 const auto parent=P(a.files.at(selected.front()).name).parent_path();
 bool together=all_of(selected.begin(),selected.end(),[&](int i){
  checkpoint();return P(a.files.at(i).name).parent_path()==parent;
 });
 P root=unpack(a,stage,false,ids,false,false,{},together?menu::Here:menu::Smart);
 workers=0;
 vector<P> candidates;
 if(together){
  folder=parent.empty()?root:root/parent;
  candidates.reserve(selected.size());
  // 暂存目录只包含本次选择。重名项可能已分别编号，不能再按原名重复交给资源管理器。
  if(a.nameClashes&&any_of(selected.begin(),selected.end(),[&](int i){return a.files.at(i).nameClash;})){
   set<wstring_view> dirs;
   size_t expected=0;
   for(int i:selected){
    auto& e=a.files.at(i);
    if(!e.dir||dirs.insert(e.name).second)++expected;
   }
   for(auto& item:fs::directory_iterator(folder)){
    checkpoint();candidates.push_back(item.path());
   }
   check(candidates.size()==expected,tr(L"重名项数量与选择不符，请分别提取。"));
  }else for(int i:selected){
   checkpoint();
   auto path=root/a.files.at(i).name;
   check(fs::exists(path),tr(L"无法准备全部选中项，已取消拖出。"));
   candidates.push_back(std::move(path));
  }
 }else{
  // 不同父目录的条目以整棵选中树交给 Shell，保留相对路径。
  folder=root.parent_path();candidates.push_back(root);
 }
 return candidates;
}
inline P direct(const Archive& a,const vector<int>& selected,const vector<int>& ids,const dragTarget::Destination& dest){
 checkpoint();
 dragTarget::Directory directory;
 auto changed=tr(L"目标文件夹已变化，请重新拖放。");
 try{check(dest.id.file&&dest.id.same(directory.lock(dest.path)),changed);}
 catch(const S&){throw S(changed);}
 // 与 Shell 交付共用选中树。只在目标卷暂存，最终移动而不再拷贝整份文件。
 Stage stage(dest.path);P folder;
 auto files=collect(a,selected,ids,stage.path,folder);
 for(auto& file:files){
  checkpoint();outputFiles::save(a,file,dest.path/file.filename(),{});
 }
 return dest.path;
}
template<class Deliver>
bool prepare(const Archive& a,const vector<int>& selected,const vector<int>& ids,Deliver deliver,shared_ptr<Stage>* retain=nullptr){
 auto stage=make_shared<Stage>(fs::temp_directory_path(),0,true);P folder;
 auto candidates=collect(a,selected,ids,stage->path,folder);
 check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)),tr(L"无法准备拖出的文件。"));
 struct ComScope{~ComScope(){CoUninitialize();}} comScope;
 Items items;items.load(folder,candidates);
 checkpoint();
 if(retain)*retain=std::move(stage);
 return deliver(items);
}

// 悬停时只公布文件格式。目标在松手后请求 CF_HDROP 时才唤醒解压线程。
// 只提供同步交付：Drop 返回前保留私有目录，不把临时路径交给异步复制。
struct Transfer{
 Handle request{CreateEventW(nullptr,TRUE,FALSE,nullptr)};
 Handle ready{CreateEventW(nullptr,TRUE,FALSE,nullptr)};
 Handle finished{CreateEventW(nullptr,TRUE,FALSE,nullptr)};
 atomic<Items*> items=nullptr;
 atomic_bool copied=false,failed=false;
 dragTarget::Destination destination;
 HRESULT failureCode=S_OK;
 Transfer(){check(request.h&&ready.h&&finished.h,tr(L"无法创建拖放任务。"));}
 void run(const Archive& a,const vector<int>& selected,const vector<int>& ids,Result& result){
  result.msg=tr(L"已取消拖出");
  HANDLE events[]={finished.h,request.h};
  if(WaitForMultipleObjects(2,events,FALSE,INFINITE)!=WAIT_OBJECT_0+1){
   if(!destination.path.empty()&&!cancelTask){
    try{
     result.path=direct(a,selected,ids,destination);result.msg=tr(L"拖出完成");
    }catch(...){
     if(!cancelTask){result.msg=tr(L"拖出失败");result.dragError=failure();}
    }
    return;
   }
   if(failed)result.dragError=tr(L"目标不接受拖入的文件。");
   return;
  }
  try{
   prepare(a,selected,ids,[&](Items& files){
    items=&files;SetEvent(ready);
    WaitForSingleObject(finished,INFINITE);
    items=nullptr;return copied.load();
   });
   if(copied)result.msg=tr(L"拖出完成");
   else if(failed)result.dragError=tr(L"目标没有完成复制，请检查写入权限和可用空间。");
  }catch(...){
   SetEvent(ready);WaitForSingleObject(finished,INFINITE);
   if(!cancelTask){result.msg=tr(L"拖出失败");result.dragError=failure();throw;}
  }
 }
 // 等待时继续处理窗口绘制、密码提示和取消，不在工作线程调用目标窗口。
 bool wait(bool requireItems=true){
  SetEvent(request);
  while(!cancelTask){
   DWORD rc=MsgWaitForMultipleObjectsEx(1,&ready.h,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
   if(rc==WAIT_OBJECT_0)return !cancelTask&&(!requireItems||items.load());
   if(rc!=WAIT_OBJECT_0+1)break;
   MSG msg;
   if(!PeekMessageW(&msg,nullptr,0,0,PM_REMOVE))continue;
   if(msg.message==WM_QUIT){PostQuitMessage(int(msg.wParam));break;}
   if(msg.message==WM_KEYDOWN&&msg.wParam==VK_ESCAPE){command(CANCELJOB);break;}
   TranslateMessage(&msg);DispatchMessageW(&msg);
  }
  cancelTask=true;return false;
 }
};

struct Source:IDataObject,IDropSource,IDropSourceNotify{
 virtual ~Source()=default;
 atomic<ULONG> refs=1;
 shared_ptr<Transfer> job=make_shared<Transfer>();
 bool released=false,rendering=false,closed=false,delivered=false;
 dragTarget::Hover hover;
 dragTarget::Destination confirmed;
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
  if(!out)return E_POINTER;
  *out=nullptr;
  if(id==IID_IUnknown||id==IID_IDataObject)*out=static_cast<IDataObject*>(this);
  else if(id==IID_IDropSource)*out=static_cast<IDropSource*>(this);
  else if(id==__uuidof(IDropSourceNotify))*out=static_cast<IDropSourceNotify*>(this);
  else return E_NOINTERFACE;
  AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release()override{auto n=--refs;if(!n)delete this;return n;}
 HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape,DWORD keys)override{
  if(escape||cancelTask||closed||(keys&MK_RBUTTON))return DRAGDROP_S_CANCEL;
  if(keys&MK_LBUTTON){hover.feedback();return S_OK;}
  tip.hide();
  try{confirmed=hover.release(keys);}catch(...){}
  if(cancelTask||closed||!confirmed.path.empty())return DRAGDROP_S_CANCEL;
  released=true;return DRAGDROP_S_DROP;
 }
 HRESULT STDMETHODCALLTYPE DragEnterTarget(HWND target)override{hover.enter(target);return S_OK;}
 HRESULT STDMETHODCALLTYPE DragLeaveTarget()override{tip.hide();hover.enter(nullptr);return S_OK;}
 HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD effect)override{
  hover.accepted=effect==DROPEFFECT_COPY;
  hover.feedback();
  return DRAGDROP_S_USEDEFAULTCURSORS;
 }
 HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* f)override{
  if(!f)return E_POINTER;
  if(f->cfFormat!=CF_HDROP)return DV_E_FORMATETC;
  if(!(f->tymed&TYMED_HGLOBAL))return DV_E_TYMED;
  if(f->dwAspect!=DVASPECT_CONTENT)return DV_E_DVASPECT;
  return f->lindex==-1?S_OK:DV_E_LINDEX;
 }
 HRESULT STDMETHODCALLTYPE GetData(FORMATETC* f,STGMEDIUM* out)override{
  if(!out)return E_POINTER;
  *out={};
  auto hr=QueryGetData(f);if(FAILED(hr))return hr;
  if(closed||cancelTask)return E_ABORT;
  if(!released||rendering)return E_PENDING;
  rendering=true;
  struct Reset{bool& value;~Reset(){value=false;}} reset{rendering};
  try{
   state=State::Preparing;
   if(!job->wait())return E_ABORT;
   state=State::Copying;
   IDataObject* data=nullptr;
   hr=job->items.load()->dataObject(&data);
   if(FAILED(hr)||!data){job->failed=true;return E_FAIL;}
   hr=data->GetData(f,out);data->Release();
   if(SUCCEEDED(hr))delivered=true;else job->failed=true;
   return hr;
  }catch(...){job->failed=true;return E_FAIL;}
 }
 HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD direction,IEnumFORMATETC** formats)override{
  if(!formats)return E_POINTER;
  *formats=nullptr;
  if(direction!=DATADIR_GET)return E_NOTIMPL;
  FORMATETC f{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
  return SHCreateStdEnumFmtEtc(1,&f,formats);
 }
 HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*,STGMEDIUM*)override{return DATA_E_FORMATETC;}
 HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*,FORMATETC* f)override{if(f)f->ptd=nullptr;return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE SetData(FORMATETC*,STGMEDIUM*,BOOL)override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*,DWORD,IAdviseSink*,DWORD*)override{return OLE_E_ADVISENOTSUPPORTED;}
 HRESULT STDMETHODCALLTYPE DUnadvise(DWORD)override{return OLE_E_ADVISENOTSUPPORTED;}
 HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**)override{return OLE_E_ADVISENOTSUPPORTED;}
};

template<class Drag>
void start(shared_ptr<Archive> a,vector<int> selected,vector<int> ids,Drag drag){
 check(SUCCEEDED(OleInitialize(nullptr)),tr(L"无法初始化文件拖放。"));
 struct OleScope{~OleScope(){OleUninitialize();}} oleScope;
 auto source=new Source;
 struct Scope{
  Source* source;
  bool legacy=GetWindowLongW(win,GWL_EXSTYLE)&WS_EX_ACCEPTFILES;
  ~Scope(){
   active=nullptr;tip.hide();
   source->closed=true;
   if(state!=State::Idle){
    state=source->job->destination.path.empty()?State::Cleaning:State::Preparing;
    if(legacy)DragAcceptFiles(win,TRUE);
   }
   SetEvent(source->job->finished);source->Release();
  }
 } scope{source};
 begin(tr(L"正在准备拖出的文件"),[a,selected=std::move(selected),ids=std::move(ids),job=source->job](Result& result){
  job->run(*a,selected,ids,result);
  if(!result.dragError.empty()&&FAILED(job->failureCode)){
   wchar_t code[24];swprintf(code,size(code),L" (0x%08lX)",DWORD(job->failureCode));
   result.dragError+=code;
  }
 });
 state=State::Dragging;
 active=&source->hover;
 if(scope.legacy)DragAcceptFiles(win,FALSE);
 DWORD effect=0;
 auto hr=drag(static_cast<IDataObject*>(source),static_cast<IDropSource*>(source),DROPEFFECT_COPY,&effect);
 if(hr==DRAGDROP_S_CANCEL&&!cancelTask&&!source->confirmed.path.empty()&&!source->released){
  source->job->destination=std::move(source->confirmed);
  return;
 }
 source->job->failureCode=hr;
 if(!cancelTask&&(FAILED(hr)||(hr==DRAGDROP_S_DROP&&!((effect&DROPEFFECT_COPY)&&source->delivered))))source->job->failed=true;
 source->job->copied=hr==DRAGDROP_S_DROP&&(effect&DROPEFFECT_COPY)&&source->delivered;
}

} // namespace dragOut

void dragSelection(bool clipboard=false){
 if(busy||!current)return;
 auto a=current;auto selected=selection(),ids=expanded(selected);if(ids.empty())return;
 if(a->locked||any_of(ids.begin(),ids.end(),[&](int i){return a->files[i].enc&&!a->key;})){warning(tr(L"请先在工具菜单选择“使用密码打开”。"));return;}
 if(any_of(ids.begin(),ids.end(),[&](int i){auto& e=a->files.at(i);return nameSafety::suspicious(e.name,e.dir);})){
  warning(tr(L"所选文件含有易混淆的名称，请核对实际后缀后使用“解压选中项”。"));return;
 }
 if(clipboard){copyArchiveFiles(a,std::move(selected),std::move(ids));return;}
 dragOut::start(std::move(a),std::move(selected),std::move(ids),DoDragDrop);
}
