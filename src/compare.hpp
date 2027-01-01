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
  check(!menu::part(path).number&&!menu::legacyRarPart(path),tr(L"请选择单卷压缩包。"));
  Handle h(fileIdentity::open(path));
  check(h.h!=INVALID_HANDLE_VALUE&&GetFileType(h)==FILE_TYPE_DISK,tr(L"无法读取压缩包，请检查路径或文件占用。"));
  stamp=fileIdentity::info(h,false);
  archive=inspect(path);
  check(!archive.locked&&archive.rarVolumes.size()<=1,tr(L"请选择文件名未加密的单卷压缩包。"));
  check(stamp.same(fileIdentity::info(h,false)),tr(L"压缩包已变动，请重新对比。"));
 }
 void verify(HANDLE h)const{
  check(h!=INVALID_HANDLE_VALUE&&stamp.same(fileIdentity::info(h,false)),tr(L"压缩包已变动，请重新对比。"));
 }
};
inline int pathOrder(wstring_view a,wstring_view b){
 return CompareStringOrdinal(a.data(),int(a.size()),b.data(),int(b.size()),TRUE);
}
// 两个 Archive 在对比期间不变。只排序路径视图，不复制每个名称和父目录。
struct Named{wstring_view path;int id;};
using Names=vector<Named>;
inline Names names(const Archive& a){
 constexpr auto conflict=L"包内有重复、歧义或不安全的路径，无法对比。";
 Names result;result.reserve(a.files.size());
 for(size_t i=0;i<a.files.size();++i){
  checkpoint();auto& e=a.files[i];
  check(!e.link&&safePath(e.name),conflict);
  result.push_back({e.name,int(i)});
 }
 size_t comparisons=0;
 auto less=[&](const Named& x,const Named& y){
  if((++comparisons&4095)==0)checkpoint();
  return pathOrder(x.path,y.path)==CSTR_LESS_THAN;
 };
 if(!is_sorted(result.begin(),result.end(),less))sort(result.begin(),result.end(),less);
 // 仅对比文件，目录结构随文件保留。拒绝把同一路径同时当作文件和目录。
 wstring_view parent;
 for(size_t i=0;i<result.size();++i){
  checkpoint();
  const auto path=result[i].path;
  check(!i||pathOrder(result[i-1].path,path)==CSTR_LESS_THAN,conflict);
  // 同一目录下的连续条目复用已检查的前缀，包含末尾分隔符以区分 dir 与 dir2。
  if(!path.starts_with(parent))parent={};
  for(size_t at=path.find(L'\\',parent.size());at!=S::npos;at=path.find(L'\\',at+1)){
   auto prefix=path.substr(0,at);
   auto it=lower_bound(result.begin(),result.begin()+i,Named{prefix,0},less);
   check(it==result.begin()+i||pathOrder(it->path,prefix)!=CSTR_EQUAL||a.files[it->id].dir,tr(L"包内文件和目录重名。"));
   parent=path.substr(0,at+1);
  }
 }
 erase_if(result,[&](const Named& item){return a.files[item.id].dir;});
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
  // 两个列表采用相同的排序规则，可以顺序归并。保留原名以识别仅大小写的变化。
  rows.reserve(max(old.size(),next.size()));
  auto l=old.begin(),r=next.begin();
  while(l!=old.end()||r!=next.end()){
   checkpoint();
   int order=l==old.end()?CSTR_GREATER_THAN:r==next.end()?CSTR_LESS_THAN:pathOrder(l->path,r->path);
   if(order==CSTR_LESS_THAN){add(Removed,l->id,-1);++l;}
   else if(order==CSTR_GREATER_THAN){add(Added,-1,r->id);++r;}
   else{
    add(classify(before.archive.files[l->id],after.archive.files[r->id]),l->id,r->id);
    ++l;++r;
   }
  }
  stable_sort(rows.begin(),rows.end(),[](auto& a,auto& b){return a.kind<b.kind;});
  sort(delta.begin(),delta.end());
 }
 const Entry& file(const Row& r)const{return r.newId<0?before.archive.files[r.oldId]:after.archive.files[r.newId];}
 S summary()const{
  S text;
  for(int i=0;i<Count;++i){
   if(i==Uncertain&&!counts[i])continue;
   if(!text.empty())text+=L"     ";
   text+=tr(labels[i])+S(L" ")+to_wstring(counts[i]);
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
   check(WriteFile(GetStdHandle(STD_OUTPUT_HANDLE),text.data(),DWORD(text.size()),&n,nullptr)&&n==text.size(),tr(L"无法写入对比结果。"));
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
