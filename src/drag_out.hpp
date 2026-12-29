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
 Stage stage(fs::temp_directory_path());
 P root=unpack(a,stage.path,false,ids,false,false);
 workers=0;
 vector<P> candidates;
 for(int i:selected){
  checkpoint();
  P name=a.files[i].name;P p=fs::exists(root/name)?root/name:stage.path/name;
  if(fs::exists(p))candidates.push_back(p);
 }
 if(candidates.empty())candidates.push_back(root);
 P folder=candidates.front().parent_path();
 if(any_of(candidates.begin(),candidates.end(),[&](const P& p){return p.parent_path()!=folder;})){
  folder=stage.path;candidates={root};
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
