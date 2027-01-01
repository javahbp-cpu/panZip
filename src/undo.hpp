#pragma once
#include "local_data.hpp"
#include "file_batch.hpp"

namespace undo {
using localData::valid;
inline P journal(){return localData::storage()/L"last-extraction.dat";}
inline bool local(const P& path){
 auto root=path.root_path();
 return path.is_absolute()&&root.native().size()==3&&root.native()[1]==L':'&&
        GetDriveTypeW(root.c_str())==DRIVE_FIXED&&safePath(path.relative_path().wstring());
}
// 长源包的父目录可能带扩展前缀。清单仍只接受普通的本地固定盘绝对路径。
inline P recordPath(const P& path){
 auto& s=path.native();
 if(s.size()>=7&&s.starts_with(L"\\\\?\\")&&s[5]==L':'&&s[6]==L'\\')return s.substr(4);
 return path;
}
using fileIdentity::Stamp;
using fileIdentity::open;
using fileIdentity::info;
using fileIdentity::snapshot;
struct Item{
 P dest;
 Stamp stamp;
 P backup;
 Stamp original;
};
// 仍用同一份加密清单原子替换。只有一条时沿用旧版格式，历史总量也受 32 MiB 限制。
constexpr size_t historyLimit=5;
inline vector<string_view> history(string_view data){
 if(data.empty())return {};
 localData::Reader r{data};
 auto tag=r.text();
 if(tag==L"panZip undo 2")return {data};
 valid(tag==L"panZip history 1");
 vector<string_view> entries;
 while(!r.input.empty()){
  auto n=r.number<DWORD>();
  valid(entries.size()<historyLimit&&n&&n<=r.input.size());
  auto entry=r.input.substr(0,n);r.input.remove_prefix(n);
  valid(localData::Reader{entry}.text()==L"panZip undo 2");
  entries.push_back(entry);
 }
 valid(!entries.empty());return entries;
}
inline string encodeHistory(const vector<string_view>& entries){
 valid(!entries.empty()&&entries.front().size()<=localData::maxBytes);
 if(entries.size()==1)return string(entries.front());
 localData::Writer w;w.text(L"panZip history 1");
 size_t count=0;
 for(auto entry:entries){
  if(count==historyLimit||entry.size()+sizeof(DWORD)>localData::maxBytes-w.data.size())break;
  w.number(DWORD(entry.size()));w.data.append(entry);++count;
 }
 return count<2?string(entries.front()):std::move(w.data);
}
// 防止多个右键解压进程同时读到同一份旧清单，或覆盖正要撤销的记录。
struct JournalLock{
 Handle gate{CreateMutexW(nullptr,FALSE,L"Local\\panZip.UndoHistory")};
 JournalLock(){
  valid(gate.h!=nullptr);
  auto status=WaitForSingleObject(gate,30000);
  valid(status==WAIT_OBJECT_0||status==WAIT_ABANDONED);
 }
 ~JournalLock(){ReleaseMutex(gate);}
};
struct Record{
 S archive;
 vector<Item> items;
 string encode()const{
  localData::Writer w;w.text(L"panZip undo 2");w.text(archive);w.number(DWORD(items.size()));
  for(auto& item:items){
   w.text(item.dest.native());item.stamp.encode(w);w.text(item.backup.native());
   if(!item.backup.empty())item.original.encode(w);
  }
  return std::move(w.data);
 }
 static Record decode(const string& bytes){
  auto entries=history(bytes);valid(!entries.empty());
  localData::Reader r{entries.front()};valid(r.text()==L"panZip undo 2");
  Record result;result.archive=r.text();auto count=r.number<DWORD>();valid(count&&count<=100000);
  for(DWORD i=0;i<count;++i){
   Item item;item.dest=r.text();item.stamp.decode(r);item.backup=r.text();
   if(!item.backup.empty()){
    valid(local(item.backup)&&!item.stamp.directory()&&item.dest.parent_path()==item.backup.parent_path()&&
          item.backup!=item.dest&&item.backup.extension()==L".bak");
    item.original.decode(r);valid(!item.original.directory());
   }
   result.items.push_back(std::move(item));
  }
  valid(r.input.empty());return result;
 }
};
struct Session;
inline thread_local Session* current=nullptr;
// 只在明确的交互解压操作内记录，预览、测试、编辑和拖放的临时文件不进入清单。
struct Batch{
 Record record;
 bool disabled=false;
 size_t bytes=0;
 void disable(){disabled=true;record.items.clear();}
 bool save()noexcept{
  if(disabled||record.items.empty())return false;
  Record latest=std::move(record);
  try{
   auto encoded=latest.encode();
   JournalLock guard;
   auto previous=localData::load(journal());
   auto entries=history(previous);entries.insert(entries.begin(),encoded);
   localData::save(journal(),encodeHistory(entries));return true;
  }catch(...){return false;}
 }
};
struct Session:Batch{
 Session* prior=current;
 Batch* group=nullptr;
 bool finished=false;
 explicit Session(S name,bool enabled=true){
  record.archive=std::move(name);current=enabled?this:nullptr;
 }
 // 任务中心逐个启动工作线程。上一个线程已 join 后才会转交同一批记录。
 explicit Session(Batch& batch):Batch(std::move(batch)),group(&batch){current=this;}
 Session(const Session&)=delete;
 bool finish()noexcept{
  if(exchange(finished,true))return false;
  current=prior;
  if(group){*group=std::move(static_cast<Batch&>(*this));return false;}
  return save();
 }
 ~Session(){finish();}
};
// 先分配好本批记录，再由各线程填入各自的文件标识。撤销依赖原有的目录遍历顺序。
struct Capture{size_t index;P path;};
inline void captureFiles(vector<Item>& items,const vector<Capture>& files,unsigned count){
 fileBatch(files,count,[&](const Capture& f){checkpoint();items[f.index].stamp=snapshot(f.path);});
}
struct Pending{
 Session* session=current;
 size_t first=0;
 bool committed=false;
 Pending(const P& from,const P& target){
  if(!session||session->disabled)return;
  auto& items=session->record.items;first=items.size();
  try{
   auto dest=recordPath(target);valid(local(dest));
   auto add=[&](const P& target){
    session->bytes+=target.native().size()*2+68;
    valid(session->bytes<=localData::maxBytes&&items.size()<100000&&target.native().size()<=32767);
    items.push_back({target});
   };
   add(dest);items[first].stamp=snapshot(from);
   if(items[first].stamp.directory()){
    vector<Capture> files;
    unsigned count=0;
    auto flush=[&]{
     // 固定磁盘且无寻道开销时，每 128 个文件允许一个线程，保留手工上限。
     if(!count)count=files.size()>=256&&zipFastSeek(from)?
      min(12u,fengzip::workerCount((files.size()+127)/128,512u<<10,requestedThreads)):1u;
     captureFiles(items,files,count);files.clear();
    };
    for(auto& entry:fs::recursive_directory_iterator(from)){
     checkpoint();add(dest/entry.path().lexically_relative(from));
     // 进入子目录前先检查目录本身，不能延迟到遍历完成之后。
     if(entry.is_directory())items.back().stamp=snapshot(entry.path());
     else files.push_back({items.size()-1,entry.path()});
     if(files.size()==2048)flush();
    }
    if(!files.empty())flush();
   }
  }catch(...){session->disable();checkpoint();}
 }
 void commit(const P& backup={},U replacedCreation=0)noexcept{
  if(!session||session->disabled)return;
  try{
   auto& item=session->record.items.at(first);auto now=snapshot(item.dest);
   // 同名替换时 NTFS 可能沿用原件创建时间。只接受确认过的原件时间，文件 ID 等仍须匹配。
   if(!backup.empty()&&now.created==replacedCreation)item.stamp.created=now.created;
   valid(item.stamp.same(now,true));item.stamp=now;
   if(!backup.empty()){item.backup=recordPath(backup);item.original=snapshot(backup);}
   committed=true;
  }catch(...){session->disable();}
 }
 ~Pending(){if(session&&!committed&&!session->disabled)session->record.items.resize(first);}
};
inline void parents(const P& path){
 valid(local(path));
 for(auto dir=path.parent_path();dir!=dir.root_path();dir=dir.parent_path()){
  DWORD a=GetFileAttributesW(ioPath(dir).c_str());
  valid(a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY)&&!(a&FILE_ATTRIBUTE_REPARSE_POINT));
 }
}
inline bool renameLocked(HANDLE h,const P& target){
 auto path=ioPath(target);
 auto bytes=DWORD(path.native().size()*sizeof(wchar_t));
 vector<unsigned char> buf(sizeof(FILE_RENAME_INFO)+bytes);
 auto name=reinterpret_cast<FILE_RENAME_INFO*>(buf.data());
 name->ReplaceIfExists=FALSE;name->FileNameLength=bytes;
 memcpy(name->FileName,path.c_str(),bytes);
 return SetFileInformationByHandle(h,FileRenameInfo,name,DWORD(buf.size()))!=FALSE;
}
struct Result{unsigned removed=0,restored=0,kept=0;};
inline void openVerified(const Item& item,Handle& file){
 parents(item.dest);
 file.h=open(item.dest,true);
 valid(item.stamp.same(info(file)));
}
inline void removeItem(const Item& item,Result& result,Handle& file){
 if(!file.h)openVerified(item,file);
 else valid(item.stamp.directory()&&file.h!=INVALID_HANDLE_VALUE);
 if(!item.backup.empty()){
  Handle original(open(item.backup,true));
  valid(item.original.same(info(original)));
  // 全程持有两个独占句柄，原件归位成功后再移除新文件。目标遇到并发创建时不覆盖。
  auto pending=uniqueName(item.dest.parent_path()/L".panZip-undo.tmp",false);
  valid(renameLocked(file,pending));
  if(!renameLocked(original,item.dest)){
   renameLocked(file,item.dest);
   throw S(L"原件还原失败，已保留备份。");
  }
 }
 FILE_DISPOSITION_INFO erase{TRUE};
 valid(SetFileInformationByHandle(file,FileDispositionInfo,&erase,sizeof(erase))!=FALSE);
 if(!item.backup.empty())++result.restored;
 else if(!item.stamp.directory())++result.removed;
}
inline Result apply(const string& approved,bool forget=false){
 JournalLock guard;
 Handle lock(CreateFileW(journal().c_str(),GENERIC_READ|DELETE,0,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 valid(lock.h!=INVALID_HANDLE_VALUE&&localData::read(lock)==approved);
 auto entries=history(approved);valid(!entries.empty());
 Result result;
 if(!forget){
  auto record=Record::decode(approved);
  auto& items=record.items;
  // 记录按目录先序写入。逆序删除时，先核对并独占直接父目录，删除子项可能
  // 改变某些文件系统报告的目录创建时间。仍由系统拒绝删除非空目录。
  struct Step{int parent=-1;Handle folder;};
  vector<Step> steps(items.size());
  int parent=-1;
  for(int i=0;i<int(items.size());++i){
   auto dir=items[i].dest.parent_path();
   while(parent>=0&&items[parent].dest!=dir)parent=steps[parent].parent;
   steps[i].parent=parent;
   if(items[i].stamp.directory())parent=i;
  }
  for(int i=int(items.size())-1;i>=0;--i){
   checkpoint();
   int p=steps[i].parent;
   if(p>=0&&!steps[p].folder.h){
    auto& held=steps[p].folder;
    try{openVerified(items[p],held);}
    catch(const S&){held.close();held.h=INVALID_HANDLE_VALUE;}
    catch(const fs::filesystem_error&){held.close();held.h=INVALID_HANDLE_VALUE;}
   }
   Handle file(exchange(steps[i].folder.h,nullptr));
   try{removeItem(items[i],result,file);}catch(const S&){++result.kept;}
   catch(const fs::filesystem_error&){++result.kept;}
  }
 }
 if(entries.size()==1){
  FILE_DISPOSITION_INFO erase{TRUE};
  valid(SetFileInformationByHandle(lock,FileDispositionInfo,&erase,sizeof(erase))!=FALSE);
 }else{
  entries.erase(entries.begin());
  lock.close();localData::save(journal(),encodeHistory(entries));
 }
 return result;
}
} // namespace undo
