#pragma once
namespace dragOut {
constexpr UINT readyMessage=WM_APP+45;
enum class State{Idle,Preparing,Dragging,Cleaning};
inline State state=State::Idle; // 只在窗口线程访问。
inline bool held(){
 return (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON)?VK_RBUTTON:VK_LBUTTON)&0x8000)!=0;
}
inline void release(State next){
 bool captured=state==State::Preparing&&GetCapture()==win;
 state=next;
 if(captured)ReleaseCapture();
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
  parent=ILCreateFromPathW(folder.c_str());check(parent!=nullptr,L"临时文件夹不可用。");
  owned.reserve(files.size());children.reserve(files.size());
  for(auto& file:files){
   checkpoint();
   auto item=ILCreateFromPathW(file.c_str());check(item!=nullptr,L"无法准备拖出的文件。");
   owned.push_back(item);children.push_back(ILFindLastID(item));
  }
 }
};
inline atomic<Items*> pending=nullptr;
inline LRESULT drop(){
 auto items=pending.exchange(nullptr);
 if(!items)return 0;
 bool start=state==State::Preparing&&!cancelTask&&GetCapture()==win&&held();
 release(start?State::Dragging:State::Cleaning);
 if(!start)return 0;
 struct Finish{~Finish(){state=State::Cleaning;}} finish;
 if(FAILED(OleInitialize(nullptr)))return -1;
 struct OleScope{~OleScope(){OleUninitialize();}} oleScope;
 IDataObject* data=nullptr;
 auto hr=items->dataObject(&data);
 if(FAILED(hr)||!data)return -1;
 DWORD effect=0;
 DragAcceptFiles(win,FALSE);
 if(held()&&!cancelTask)hr=SHDoDragDrop(win,data,nullptr,DROPEFFECT_COPY,&effect);
 DragAcceptFiles(win,TRUE);data->Release();
 return FAILED(hr)?-1:hr==DRAGDROP_S_DROP&&effect?1:0;
}

template<class Deliver>
bool prepare(const Archive& a,const vector<int>& selected,const vector<int>& ids,Deliver deliver){
 check(!selected.empty()&&!ids.empty(),L"没有可拖出的文件。");
 // 同一目录的选项需要一个确定的解压基准目录。不能靠路径是否存在猜测，
 // 否则选中 docs 时可能交给资源管理器的却是 docs\docs。
 const auto parent=P(a.files.at(selected.front()).name).parent_path();
 bool together=all_of(selected.begin(),selected.end(),[&](int i){
  checkpoint();return P(a.files.at(i).name).parent_path()==parent;
 });
 Stage stage(fs::temp_directory_path(),0,true);
 P root=unpack(a,stage.path,false,ids,false,false,{},together?menu::Here:menu::Smart);
 workers=0;
 P folder;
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
   check(candidates.size()==expected,L"重名项数量与选择不符，请分别提取。");
  }else for(int i:selected){
   checkpoint();
   auto path=root/a.files.at(i).name;
   check(fs::exists(path),L"无法准备全部选中项，已取消拖出。");
   candidates.push_back(std::move(path));
  }
 }else{
  // 不同父目录的条目以整棵选中树交给 Shell，保留相对路径。
  folder=root.parent_path();candidates.push_back(root);
 }
 check(SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED)),L"无法准备拖出的文件。");
 struct ComScope{~ComScope(){CoUninitialize();}} comScope;
 Items items;items.load(folder,candidates);
 checkpoint();
 return deliver(items);
}
} // namespace dragOut

void dragSelection(){
 if(busy||!current)return;
 auto a=current;auto selected=selection(),ids=expanded(selected);if(ids.empty())return;
 if(a->locked||any_of(ids.begin(),ids.end(),[&](int i){return a->files[i].enc&&!a->key;})){warning(L"请先在工具菜单选择“使用密码打开”。");return;}
 if(any_of(ids.begin(),ids.end(),[&](int i){auto& e=a->files.at(i);return nameSafety::suspicious(e.name,e.dir);})){
  warning(L"所选文件含有易混淆的名称，请核对实际后缀后使用“解压选中项”。");return;
 }
 begin(L"正在准备拖出的文件",[a,selected=std::move(selected),ids=std::move(ids)](Result& r){
  try{
   bool copied=dragOut::prepare(*a,selected,ids,[](dragOut::Items& items){
    dragOut::pending=&items;
    auto result=SendMessageW(win,dragOut::readyMessage,0,0);
    dragOut::pending=nullptr;
    check(result>=0,L"无法初始化文件拖放。");
    return result>0;
   });
   r.msg=copied?L"拖出完成":L"已取消拖出";
  }catch(...){if(!cancelTask)throw;r.msg=L"已取消拖出";}
 });
 dragOut::state=dragOut::State::Preparing;
 SetCapture(win);
}
