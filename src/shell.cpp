// Explorer 只负责枚举命令和传递文件路径，归档读写在独立的主程序中执行。
#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <atomic>
#include <memory>
#include "shell_actions.hpp"
#include "menu_trace.hpp"

namespace {
using namespace menu;
using std::wstring;
using std::filesystem::path;
HMODULE module;
std::atomic<long> locks{0};
path application(){
 wchar_t file[32768];
 DWORD n=GetModuleFileNameW(module,file,std::size(file));
 if(!n||n==std::size(file))throw E_FAIL;
 return path(file).parent_path()/L"panZip.exe";
}
template<class Interface> class ComObject:public Interface{
 std::atomic<ULONG> refs{1};
public:
 ComObject(){++locks;}
 virtual ~ComObject(){--locks;}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** value) override{
  if(!value)return E_POINTER;
  *value=nullptr;
  if(iid!=IID_IUnknown&&iid!=__uuidof(Interface))return E_NOINTERFACE;
  *value=static_cast<Interface*>(this);AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef() override{return ++refs;}
 ULONG STDMETHODCALLTYPE Release() override{auto n=--refs;if(!n)delete this;return n;}
};
HRESULT readPath(IShellItemArray* files,DWORD i,path& p){
 IShellItem* item=nullptr;HRESULT hr=files->GetItemAt(i,&item);
 if(FAILED(hr))return hr;
 PWSTR raw=nullptr;hr=item->GetDisplayName(SIGDN_FILESYSPATH,&raw);item->Release();
 if(FAILED(hr))return hr;
 std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> guard(raw,CoTaskMemFree);
 p=raw;
 if(!p.is_absolute()||!p.has_filename()||p.native().find(L'"')!=wstring::npos)return E_INVALIDARG;
 return S_OK;
}
HRESULT start(const path& exe,wstring& cmd){
 STARTUPINFOW si{sizeof(si)};PROCESS_INFORMATION pi{};
 if(!CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,FALSE,0,nullptr,exe.parent_path().c_str(),&si,&pi))
  return HRESULT_FROM_WIN32(GetLastError());
 CloseHandle(pi.hThread);CloseHandle(pi.hProcess);return S_OK;
}
class Command:public ComObject<IExplorerCommand>{
 Action id;
 BYTE command;
 GUID revision{};
 wchar_t label[std::size(Preset{}.title)]{};
public:
 explicit Command(Action a):id(a),command(a){}
 Command(BYTE index,const Presets& presets):
  id(Action(presets.data[index].action)),command(Count+index),revision(presets.revision){
  std::copy_n(presets.data[index].title,std::size(label),label);
 }
 HRESULT STDMETHODCALLTYPE GetTitle(IShellItemArray*,LPWSTR* out) override{
  // Explorer 可以长期缓存 DLL。每次重新取标题时都读取最新语言设置。
  auto hr=out?SHStrDupW(command>=Count?label:title(id,i18n::resolve(i18n::preference())),out):E_POINTER;
  if(id==Root&&SUCCEEDED(hr))menuTrace::mark(menuTrace::Title);
  return hr;
 }
 HRESULT STDMETHODCALLTYPE GetIcon(IShellItemArray*,LPWSTR* out) override{
  if(!out)return E_POINTER;
  *out=nullptr;if(id!=Root)return E_NOTIMPL;
  menuTrace::mark(menuTrace::Properties);
  try{return SHStrDupW((application().wstring()+L",0").c_str(),out);}catch(...){return E_FAIL;}
 }
 HRESULT STDMETHODCALLTYPE GetToolTip(IShellItemArray*,LPWSTR* out) override{if(out)*out=nullptr;return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetCanonicalName(GUID* out) override{
  if(!out)return E_POINTER;
  *out=clsid;out->Data1+=command;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE GetState(IShellItemArray* files,BOOL slow,EXPCMDSTATE* state) override{
  if(!state)return E_POINTER;
  auto hr=selectionState(files,slow,state);
  if(id==Root){
   if(FAILED(hr))menuTrace::mark(menuTrace::StateFailed,hr);
   else menuTrace::mark(*state==ECS_ENABLED?menuTrace::Enabled:menuTrace::Hidden);
  }else if(hr==S_OK&&*state==ECS_ENABLED)
   menuTrace::mark(menuTrace::Available|(id>=Here&&id<=Smart?menuTrace::Extract:0));
  return hr;
 }
 HRESULT selectionState(IShellItemArray* files,BOOL slow,EXPCMDSTATE* state){
  *state=ECS_HIDDEN;
  try{
   DWORD n=0;if(!files||FAILED(files->GetCount(&n))||!n)return S_OK;
   if((id==Open&&n!=1)||(id==Separate&&n<2))return S_OK;
   // 已经是压缩包时优先显示解压命令，仍可用“添加到压缩包”重新打包。
   if(command<Count&&(id==Zip||id==Seven||id==TarGz||id==Separate)){
    if(!slow&&n>16)return E_PENDING;
    bool allArchives=true;
    for(DWORD i=0;i<n;i++){
     path p;if(FAILED(readPath(files,i,p))||!archive(p)){allArchives=false;break;}
    }
    if(allArchives)return S_OK;
   }
   if(id>=Open&&id<=Smart){
    if(!slow&&n>16)return E_PENDING;
    for(DWORD i=0;i<n;i++){
     path p;if(FAILED(readPath(files,i,p))||!archive(p))return S_OK;
    }
   }
   *state=ECS_ENABLED;return S_OK;
  }catch(...){return E_FAIL;}
 }
 HRESULT STDMETHODCALLTYPE Invoke(IShellItemArray* files,IBindCtx*) override{
  menuTrace::mark(menuTrace::Invoked);
  auto hr=launch(files);
  menuTrace::mark(SUCCEEDED(hr)?menuTrace::Started:menuTrace::Failed,hr);
  return hr;
 }
 HRESULT launch(IShellItemArray* files){
  try{
   DWORD n=0;if(id==Root||!files||FAILED(files->GetCount(&n))||!n||(id==Open&&n!=1)||(id==Separate&&n<2))return E_INVALIDARG;
   auto exe=application();wstring cmd=L"\""+exe.wstring()+L"\" "+
     (command>=Count?argument(revision,command-Count):wstring(items[id].arg));
   for(DWORD i=0;id!=Customize&&i<n;i++){
    path p;HRESULT hr=readPath(files,i,p);if(FAILED(hr))return hr;
    cmd+=L" \""+p.wstring()+L"\"";
    if(cmd.size()>=32767)return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
   }
   return start(exe,cmd);
  }catch(...){return E_FAIL;}
 }
 HRESULT STDMETHODCALLTYPE GetFlags(EXPCMDFLAGS* flags) override{
  if(!flags)return E_POINTER;
  if(id==Root)menuTrace::mark(menuTrace::Properties);
  *flags=id==Root?ECF_HASSUBCOMMANDS:ECF_DEFAULT;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE EnumSubCommands(IEnumExplorerCommand** out) override;
};
// 复用菜单组件的注册和升级。悬停只检查数据格式，松手后再交给主程序确认和写入。
class RootCommand final:public Command,public IPersistFile,public IDropTarget{
 path target;
 bool accept=false;
 FORMATETC format{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
public:
 RootCommand():Command(Root){}
 HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid,void** out) override{
  if(!out)return E_POINTER;
  if(iid==IID_IPersist||iid==IID_IPersistFile)*out=static_cast<IPersistFile*>(this);
  else if(iid==IID_IDropTarget)*out=static_cast<IDropTarget*>(this);
  else return Command::QueryInterface(iid,out);
  AddRef();return S_OK;
 }
 ULONG STDMETHODCALLTYPE AddRef() override{return Command::AddRef();}
 ULONG STDMETHODCALLTYPE Release() override{return Command::Release();}
 HRESULT STDMETHODCALLTYPE GetClassID(CLSID* out) override{
  if(!out)return E_POINTER;
  *out=clsid;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE IsDirty() override{return S_FALSE;}
 HRESULT STDMETHODCALLTYPE Save(LPCOLESTR,BOOL) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE SaveCompleted(LPCOLESTR) override{return E_NOTIMPL;}
 HRESULT STDMETHODCALLTYPE GetCurFile(LPOLESTR* out) override{
  if(!out)return E_POINTER;
  *out=nullptr;return target.empty()?E_FAIL:SHStrDupW(target.c_str(),out);
 }
 HRESULT STDMETHODCALLTYPE Load(LPCOLESTR file,DWORD) override{
  accept=false;target.clear();
  try{
   if(!file||!zipDropEnabled())return E_ACCESSDENIED;
   path p(file);
   if(!p.is_absolute()||_wcsicmp(p.extension().c_str(),L".zip")||p.native().find(L'"')!=wstring::npos)return E_INVALIDARG;
   target=std::move(p);return S_OK;
  }catch(...){return E_FAIL;}
 }
 HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data,DWORD keys,POINTL pt,DWORD* effect) override{
  accept=!target.empty()&&data&&data->QueryGetData(&format)==S_OK;
  return DragOver(keys,pt,effect);
 }
 HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL,DWORD* effect) override{
  if(!effect)return E_POINTER;
  *effect=accept?(*effect&DROPEFFECT_COPY):DROPEFFECT_NONE;return S_OK;
 }
 HRESULT STDMETHODCALLTYPE DragLeave() override{accept=false;return S_OK;}
 HRESULT STDMETHODCALLTYPE Drop(IDataObject* data,DWORD,POINTL,DWORD* effect) override{
  if(!effect)return E_POINTER;
  bool take=accept&&data&&(*effect&DROPEFFECT_COPY)&&zipDropEnabled();
  accept=false;*effect=DROPEFFECT_NONE;
  if(!take)return S_OK;
  try{
   auto dest=target;
   STGMEDIUM medium{};
   auto hr=data->GetData(&format,&medium);
   if(FAILED(hr))return hr;
   struct Guard{STGMEDIUM* m;~Guard(){ReleaseStgMedium(m);}} guard{&medium};
   if(medium.tymed!=TYMED_HGLOBAL||!medium.hGlobal)return DV_E_TYMED;
   auto files=(HDROP)medium.hGlobal;
   UINT count=DragQueryFileW(files,UINT_MAX,nullptr,0);
   if(!count||dest.empty()||target!=dest)return E_INVALIDARG;
   auto exe=application();
   wstring cmd=L"\""+exe.native()+L"\" "+zipDropArg+L" \""+dest.native()+L"\"";
   for(UINT i=0;i<count;i++){
    UINT n=DragQueryFileW(files,i,nullptr,0);
    if(!n||cmd.size()+n+3>=32767)return HRESULT_FROM_WIN32(ERROR_FILENAME_EXCED_RANGE);
    wstring name(n,0);
    if(DragQueryFileW(files,i,name.data(),n+1)!=n||name.find(L'"')!=wstring::npos)return E_INVALIDARG;
    path p(name);
    if(!p.is_absolute()||!p.has_filename()||!_wcsicmp(p.c_str(),dest.c_str()))return E_INVALIDARG;
    cmd+=L" \""+name+L"\"";
   }
   hr=start(exe,cmd);
   if(SUCCEEDED(hr))*effect=DROPEFFECT_COPY;
   return hr;
  }catch(...){return E_FAIL;}
 }
};
class Commands final:public ComObject<IEnumExplorerCommand>{
 Presets presets;
 Layout order;
 ULONG index;
public:
 Commands(const Presets& values,const Layout& list,ULONG pos=0):presets(values),order(list),index(pos){}
 HRESULT STDMETHODCALLTYPE Next(ULONG n,IExplorerCommand** out,ULONG* fetched) override{
  if(fetched)*fetched=0;
  if(!out||(!fetched&&n!=1))return E_POINTER;
  ULONG i=0;
  while(i<n&&index<order.size){
   auto value=order.entries[index];
   if(value&hidden){++index;continue;}
   out[i]=value>=Count?new(std::nothrow) Command(value-Count,presets):new(std::nothrow) Command(actionOf(value));
   if(!out[i]){while(i)out[--i]->Release();return E_OUTOFMEMORY;}
   ++i;++index;
  }
  if(i)menuTrace::mark(menuTrace::Returned);
  if(fetched)*fetched=i;
  return i==n?S_OK:S_FALSE;
 }
 HRESULT STDMETHODCALLTYPE Skip(ULONG n) override{
  while(n&&index<order.size)if(!(order.entries[index++]&hidden))--n;
  return n?S_FALSE:S_OK;
 }
 HRESULT STDMETHODCALLTYPE Reset() override{index=0;return S_OK;}
 HRESULT STDMETHODCALLTYPE Clone(IEnumExplorerCommand** out) override{
  if(!out)return E_POINTER;
  *out=new(std::nothrow) Commands(presets,order,index);return *out?S_OK:E_OUTOFMEMORY;
 }
};
HRESULT Command::EnumSubCommands(IEnumExplorerCommand** out){
 if(!out)return E_POINTER;
 *out=nullptr;if(id!=Root)return E_NOTIMPL;
 Presets presets;readPresets(presets);
 *out=new(std::nothrow) Commands(presets,Layout(readOrder(),presets));
 if(*out)menuTrace::mark(menuTrace::Enumerated);
 return *out?S_OK:E_OUTOFMEMORY;
}
class Factory final:public ComObject<IClassFactory>{
 HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* outer,REFIID iid,void** out) override{
  if(!out)return E_POINTER;
  *out=nullptr;if(outer)return CLASS_E_NOAGGREGATION;
  auto c=new(std::nothrow) RootCommand();if(!c)return E_OUTOFMEMORY;
  auto hr=c->QueryInterface(iid,out);c->Release();
  if(SUCCEEDED(hr))menuTrace::mark(menuTrace::Created);
  return hr;
 }
 HRESULT STDMETHODCALLTYPE LockServer(BOOL lock) override{locks+=lock?1:-1;return S_OK;}
};
}
extern "C" BOOL WINAPI DllMain(HINSTANCE instance,DWORD reason,LPVOID){
 if(reason==DLL_PROCESS_ATTACH)module=instance;
 return TRUE;
}
extern "C" HRESULT WINAPI DllCanUnloadNow(){return locks==0?S_OK:S_FALSE;}
extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID id,REFIID iid,void** out){
 if(!out)return E_POINTER;
 *out=nullptr;if(id!=menu::clsid)return CLASS_E_CLASSNOTAVAILABLE;
 auto factory=new(std::nothrow) Factory();if(!factory)return E_OUTOFMEMORY;
 auto hr=factory->QueryInterface(iid,out);factory->Release();return hr;
}
