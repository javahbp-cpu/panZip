#pragma once
namespace archiveDiff {
enum Change {Added,Modified,Removed,Uncertain,Same,Count};
constexpr const wchar_t* labels[]={L"新增",L"修改",L"删除",L"待核对",L"相同"};
constexpr const char* keys[]={"added","modified","removed","unknown","same"};
struct Row{Change kind;int oldId,newId;};
struct Source{
 Archive archive;
 fileIdentity::Stamp stamp;
 explicit Source(const P& path){
  check(!menu::part(path).number&&!menu::legacyRarPart(path),L"请选择单卷压缩包。");
  Handle h(fileIdentity::open(path));
  check(h.h!=INVALID_HANDLE_VALUE&&GetFileType(h)==FILE_TYPE_DISK,L"无法读取压缩包，请检查路径或文件占用。");
  stamp=fileIdentity::info(h,false);
  archive=inspect(path);
  check(!archive.locked&&archive.rarVolumes.size()<=1,L"请选择文件名未加密的单卷压缩包。");
  check(stamp.same(fileIdentity::info(h,false)),L"压缩包已变动，请重新对比。");
 }
 void verify(HANDLE h)const{
  check(h!=INVALID_HANDLE_VALUE&&stamp.same(fileIdentity::info(h,false)),L"压缩包已变动，请重新对比。");
 }
};
struct PathOrder{
 bool operator()(const S& a,const S& b)const{
  return CompareStringOrdinal(a.c_str(),int(a.size()),b.c_str(),int(b.size()),TRUE)==CSTR_LESS_THAN;
 }
};
using Names=map<S,int,PathOrder>;
inline Names names(const Archive& a){
 Names result;
 for(size_t i=0;i<a.files.size();++i){
  checkpoint();auto& e=a.files[i];
  check(!e.link&&safePath(e.name)&&result.emplace(e.name,int(i)).second,L"包内有重复、歧义或不安全的路径，无法对比。");
 }
 // 仅对比文件，目录结构随文件保留。拒绝把同一路径同时当作文件和目录。
 for(auto& [path,index]:result){
  checkpoint();
  for(size_t at=path.find(L'\\');at!=S::npos;at=path.find(L'\\',at+1)){
   auto it=result.find(path.substr(0,at));
   check(it==result.end()||a.files[it->second].dir,L"包内文件和目录重名。");
  }
 }
 erase_if(result,[&](const auto& item){return a.files[item.second].dir;});
 return result;
}
inline Change classify(const Entry& a,const Entry& b){
 if(a.size!=b.size||a.name!=b.name)return Modified;
 if(!a.size)return Same;
 if(!a.hasCrc||!b.hasCrc)return Uncertain;
 return a.crc==b.crc?Same:Modified;
}
struct Comparison{
 Source before,after;
 vector<Row> rows;
 vector<int> delta;
 unsigned counts[Count]{};
 Comparison(const P& oldPath,const P& newPath):before(oldPath),after(newPath){
  auto old=names(before.archive),next=names(after.archive);
  auto add=[&](Change kind,int a,int b){
   ++counts[kind];rows.push_back({kind,a,b});
   if(kind==Added||kind==Modified)delta.push_back(b);
  };
  for(auto& [name,i]:next){
   checkpoint();auto it=old.find(name);
   if(it==old.end())add(Added,-1,i);
   else{
    auto j=it->second;old.erase(it);
    add(classify(before.archive.files[j],after.archive.files[i]),j,i);
   }
  }
  for(auto& [name,i]:old){checkpoint();add(Removed,i,-1);}
  stable_sort(rows.begin(),rows.end(),[](auto& a,auto& b){return a.kind<b.kind;});
  sort(delta.begin(),delta.end());
 }
 const Entry& file(const Row& r)const{return r.newId<0?before.archive.files[r.oldId]:after.archive.files[r.newId];}
 S summary()const{
  S text;
  for(int i=0;i<Count;++i){
   if(i==Uncertain&&!counts[i])continue;
   if(!text.empty())text+=L"     ";
   text+=labels[i]+S(L" ")+to_wstring(counts[i]);
  }
  return text;
 }
 P extract(const P& dest,bool gui=false)const{
  // 空选择在通用解压接口中代表全部，差异为空时决不能调用。
  if(delta.empty())return {};
  Handle old(fileIdentity::open(before.archive.file)),fresh(fileIdentity::open(after.archive.file));
  before.verify(old);after.verify(fresh);checkpoint();
  undo::Session session(after.archive.file.filename().native(),gui);
  return unpack(after.archive,dest,false,delta,false,gui,{},menu::Folder);
 }
 void print()const{
  auto write=[](string text){
   DWORD n=0;
   check(WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text.data(),DWORD(text.size()),&n,nullptr)&&n==text.size(),L"无法写入对比结果。");
  };
  string text;
  for(int i=0;i<Count;++i)text+=string(keys[i])+"="+to_string(counts[i])+"\n";
  for(auto& row:rows){
   if(row.kind==Same)break;
   text+=string(keys[row.kind])+"\t"+utf8(file(row).name)+"\n";
   if(text.size()>=65536){write(std::move(text));text.clear();}
  }
  if(!text.empty())write(std::move(text));
 }
};
} // namespace archiveDiff
