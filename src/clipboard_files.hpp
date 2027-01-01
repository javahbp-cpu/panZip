#pragma once
namespace clipFiles {
inline CLIPFORMAT effect(){static const auto value=CLIPFORMAT(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT));return value;}
inline CLIPFORMAT privacy(){static const auto value=CLIPFORMAT(RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing"));return value;}
struct Cache{
 shared_ptr<Stage> stage;
 STGMEDIUM data{};
 ~Cache(){if(data.tymed)ReleaseStgMedium(&data);}
};
// 复制只保留选择和源包快照。第一次索取文件时提取，后续粘贴复用同一份只读来源。
struct Clipboard final:dragOut::Source{
 static inline Clipboard* active=nullptr;
 ~Clipboard(){if(active==this)active=nullptr;}
 shared_ptr<Archive> archive;
 vector<int> selected,ids;
 shared_ptr<Cache> cache;
 Clipboard(shared_ptr<Archive> a,vector<int> s,vector<int> i):archive(std::move(a)),selected(std::move(s)),ids(std::move(i)){}
 HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* f)override{
  if(!f||!(f->cfFormat==effect()||f->cfFormat==privacy()))return Source::QueryGetData(f);
  auto copy=*f;copy.cfFormat=CF_HDROP;return Source::QueryGetData(&copy);
 }
 HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD direction,IEnumFORMATETC** formats)override{
  if(!formats)return E_POINTER;
  *formats=nullptr;if(direction!=DATADIR_GET)return E_NOTIMPL;
  FORMATETC f[]={{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL},
                 {effect(),nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL},
                 {privacy(),nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL}};
  return SHCreateStdEnumFmtEtc(UINT(size(f)),f,formats);
 }
 HRESULT STDMETHODCALLTYPE GetData(FORMATETC* f,STGMEDIUM* out)override{
  if(!out)return E_POINTER;
  *out={};auto hr=QueryGetData(f);if(FAILED(hr))return hr;
  if(f->cfFormat!=CF_HDROP){
   auto h=GlobalAlloc(GMEM_MOVEABLE,sizeof(DWORD));auto p=(DWORD*)GlobalLock(h);
   if(!p){if(h)GlobalFree(h);return E_OUTOFMEMORY;}
   *p=f->cfFormat==effect()?DROPEFFECT_COPY:1;GlobalUnlock(h);
   out->tymed=TYMED_HGLOBAL;out->hGlobal=h;return S_OK;
  }
  if(rendering||closed)return E_PENDING;
  AddRef();rendering=true;
  struct Guard{Clipboard* self;~Guard(){self->rendering=false;self->Release();}} guard{this};
  try{
   if(!cache){
    if(busy||!IsWindow(win)||!IsWindowEnabled(win))return E_PENDING;
    auto next=make_shared<Cache>();auto transfer=make_shared<dragOut::Transfer>();
    struct Complete{HANDLE event;~Complete(){SetEvent(event);}} complete{transfer->finished};
    begin(tr(L"准备粘贴"),[a=archive,s=selected,i=ids,next,transfer](Result& r){
     // GetData 会处理窗口消息。等它取完结果再发 FINISHED，避免失败提示重入 OLE。
     struct Notify{
      dragOut::Transfer& job;
      ~Notify(){SetEvent(job.ready);WaitForSingleObject(job.finished,INFINITE);}
     } notify{*transfer};
     dragOut::prepare(*a,s,i,[&](dragOut::Items& items){
      IDataObject* data=nullptr;
      check(SUCCEEDED(items.dataObject(&data))&&data,tr(L"无法准备粘贴的文件。"));
      FORMATETC format{CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};
      auto result=data->GetData(&format,&next->data);data->Release();
      check(SUCCEEDED(result)&&next->data.hGlobal,tr(L"无法获取文件路径。"));
      return true;
     },&next->stage);
     r.msg=tr(L"文件已准备好，可继续粘贴");
     transfer->copied=true;
    });
    if(!transfer->wait(false)||!transfer->copied)return E_ABORT;
    cache=std::move(next);archive.reset();selected.clear();ids.clear();
   }
   out->hGlobal=OleDuplicateData(cache->data.hGlobal,CF_HDROP,0);
   if(!out->hGlobal)return E_OUTOFMEMORY;
   out->tymed=TYMED_HGLOBAL;return S_OK;
  }catch(...){return E_FAIL;}
 }

};
inline S paths(const Archive& a,const vector<int>& ids){
 S value;
 for(int id:ids){
  auto& e=a.files.at(id);
  check(!nameSafety::suspicious(e.name,e.dir),tr(L"名称含有易混淆字符，请先核对实际路径。"));
  check(value.size()+e.name.size()+2<=16u<<20,tr(L"路径过多，请分批复制。"));
  if(!value.empty())value+=L"\r\n";
  value+=e.name;
 }
 return value;
}
inline void copyPaths(){
 auto text=paths(*current,selection());check(!text.empty(),tr(L"请先选中要复制路径的项目。"));
 check(OpenClipboard(win),tr(L"剪贴板正在使用，请稍后再试。"));
 struct Close{~Close(){CloseClipboard();}} close;
 auto bytes=(text.size()+1)*sizeof(wchar_t);auto block=GlobalAlloc(GMEM_MOVEABLE,bytes);
 auto dest=GlobalLock(block);
 if(dest){memcpy(dest,text.c_str(),bytes);GlobalUnlock(block);}
 if(!dest||!EmptyClipboard()||!SetClipboardData(CF_UNICODETEXT,block)){
  if(block)GlobalFree(block);throw S(tr(L"无法复制路径。"));
 }
 setStatus(tr(L"已复制包内路径"));
}
inline void paste(){
 if(Clipboard::active&&OleIsCurrentClipboard(Clipboard::active)==S_OK){
  setStatus(tr(L"请在资源管理器中粘贴，或从资源管理器复制文件到当前包"));return;
 }
 vector<P> files;
 {
  check(OpenClipboard(win),tr(L"剪贴板正在使用，请稍后再试。"));
  struct Close{~Close(){CloseClipboard();}} close;
  auto data=GetClipboardData(CF_HDROP);
  check(data!=nullptr,tr(L"请先在资源管理器里复制文件。"));
  files=dropIn::paths((HDROP)data);
 }
 dropIn::addFiles(files);
}
}
void copyArchiveFiles(shared_ptr<Archive> a,vector<int> selected,vector<int> ids){
 auto data=new clipFiles::Clipboard(std::move(a),std::move(selected),std::move(ids));
 auto hr=OleSetClipboard(data);if(SUCCEEDED(hr))clipFiles::Clipboard::active=data;data->Release();
 check(SUCCEEDED(hr),tr(L"无法使用剪贴板，请稍后再试。"));
 setStatus(tr(L"已复制，保持 panZip 打开，到目标文件夹按 Ctrl+V 解压"));
}
