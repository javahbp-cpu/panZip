#pragma once
namespace archiveSearch {
inline P indexFile(){return localData::storage()/L"search-index.dat";}
inline bool hasIndex(){
 try{return GetFileAttributesW(indexFile().c_str())!=INVALID_FILE_ATTRIBUTES;}catch(...){return false;}
}
inline void clearIndex(){
 auto path=indexFile();
 if(DeleteFileW(path.c_str()))return;
 DWORD code=GetLastError();
 check(code==ERROR_FILE_NOT_FOUND||code==ERROR_PATH_NOT_FOUND,L"无法清除索引，请稍后重试。");
}
inline void safeRoot(const P& folder){
 for(auto p=folder;p!=p.root_path();p=p.parent_path()){
  auto attr=GetFileAttributesW(p.c_str());
  check(attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),L"请选择实际文件夹，不要选择目录链接。");
 }
}
// 只在本次搜索窗口内复用已解密数据。清除、替换或关闭后不再保留。
struct IndexSession{
 fileIdentity::Stamp stamp;
 shared_ptr<const string> content;
 shared_ptr<const string> read(){
  Handle h(fileIdentity::open(indexFile()));
  if(h.h==INVALID_HANDLE_VALUE){
   auto code=GetLastError();content.reset();
   localData::valid(code==ERROR_FILE_NOT_FOUND||code==ERROR_PATH_NOT_FOUND);
   return make_shared<string>();
  }
  auto actual=fileIdentity::info(h,false);
  if(content&&stamp.same(actual))return content;
  content=make_shared<string>(localData::read(h));stamp=actual;
  return content;
 }
};
struct NameIndex{
 using Stamp=fileIdentity::Stamp;
 struct Block{Stamp stamp;string_view packed;};
 static constexpr auto version=L"panZip filename index 2";
 bool active=false,broken=false,full=false;
 shared_ptr<const string> previous;
 map<P,Block> entries;
 localData::Writer output;
 unsigned saved=0;
 void begin(const P& root,bool deep,IndexSession* session=nullptr){
  try{
   output.text(version);output.text(root.native());output.number(BYTE(deep));active=true;
   previous=session?session->read():make_shared<string>(localData::load(indexFile()));
   if(previous->empty())return;
   localData::Reader r{*previous};
   if(r.text()!=version||r.text()!=root.native()||r.number<BYTE>()!=deep)return;
   while(!r.input.empty()){
    checkpoint();P file=r.text();Block block;block.stamp.decode(r);
    auto length=r.number<DWORD>();localData::valid(length<=r.input.size()&&entries.size()<100000);
    block.packed=r.input.substr(0,length);r.input.remove_prefix(length);
    localData::valid(entries.emplace(std::move(file),block).second);
   }
  }catch(const bad_alloc&){throw;}
  catch(...){checkpoint();entries.clear();previous.reset();broken=true;}
 }
 void append(const P& file,const Stamp& stamp,string_view packed){
  if(full)return;
  auto needed=4+file.native().size()*2+60+4+packed.size();
  if(output.data.size()+needed>localData::maxBytes||saved>=100000){full=true;return;}
  output.text(file.native());stamp.encode(output);output.number(DWORD(packed.size()));
  output.data.append(packed);++saved;
 }
 void remember(const Archive& a,const Stamp& stamp){
  if(!active||full||!stamp.file||a.key||a.locked||a.rarVolumes.size()>1||menu::part(a.file).number||
     any_of(a.files.begin(),a.files.end(),[](auto& e){return e.enc||e.link;}))return;
  localData::Writer names;
  for(size_t i=0;i<a.files.size();++i){
   checkpoint();auto& entry=a.files[i];if(entry.dir)continue;
   if(entry.name.size()>32767||names.data.size()+16+entry.name.size()*2>localData::maxBytes){full=true;return;}
   names.number(DWORD(i));names.number(entry.size);names.text(entry.name);
  }
  append(a.file,stamp,names.data);
 }
 // 只缓存文件名、大小和目录序号。点开结果仍然重新读包，正文搜索不读取这里的数据。
 template<class Visit> bool lookup(const P& file,const Stamp& stamp,Visit visit){
  if(!active||!stamp.file)return false;
  auto it=entries.find(file);
  if(it==entries.end()||!it->second.stamp.same(stamp))return false;
  localData::Reader r{it->second.packed};
  while(!r.input.empty()){
   checkpoint();auto id=r.number<DWORD>();auto bytes=r.number<U>();auto name=r.text();
   localData::valid(id<=INT_MAX);
   if(!visit(name,bytes,int(id),false))break;
  }
  append(file,stamp,it->second.packed);return true;
 }
 void finish(){
  if(!active)return;
  checkpoint();
  if(!previous||output.data!=*previous){
   try{localData::save(indexFile(),output.data,true);broken=false;}
   catch(...){checkpoint();broken=true;}
  }
 }
};
} // namespace archiveSearch
