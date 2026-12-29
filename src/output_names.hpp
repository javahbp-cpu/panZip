#pragma once
namespace archiveNames {
// 每个原始父目录独立编号。第一遍先预留所有原名，让已有的 “文件 (2).txt” 保持原名。
struct Names{
 map<pair<wstring_view,S>,unsigned> used;
 map<wstring_view,S> folders;
 template<class Visit> static void parts(const Entry& e,Visit visit){
  wstring_view path=e.name;
  for(size_t at=0;;){
   auto end=path.find(L'\\',at);
   visit(path.substr(0,at),path.substr(at,end-at),path.substr(0,end),end!=S::npos||e.dir);
   if(end==S::npos)return;
   at=end+1;
  }
 }
 void reserve(const Entry& e){
  parts(e,[&](wstring_view parent,wstring_view name,wstring_view,bool){
   used.try_emplace({parent,lower(S(name))},0u);
   check(used.size()<=2*fengzip::zipEntries,L"压缩包目录层级过多。");
  });
 }
 S claim(wstring_view parent,S name,bool dir){
  auto& next=used.at({parent,lower(name)});
  if(!next){next=1;return name;}
  auto suffix=dir?S{}:archiveSuffix(name);
  name.resize(name.size()-suffix.size());
  for(;;){
   checkpoint();
   auto dest=numberedName(name,suffix,++next);
   if(used.emplace(make_pair(parent,lower(dest)),1u).second)return dest;
  }
 }
 S assign(const Entry& e){
  S result;
  parts(e,[&](wstring_view parent,wstring_view name,wstring_view full,bool dir){
   if(!parent.empty())result+=L'\\';
   if(!dir){result+=claim(parent,S(name),false);return;}
   // 同一个目录的子项可能在目录条目之前出现。不同大小写的父目录分别保留。
   auto [it,first]=folders.try_emplace(full);
   if(first)it->second=claim(parent,S(name),true);
   result+=it->second;
  });
  check(safePath(result),L"重名后路径过长，请分批提取。");
  return result;
 }
};

// 目录和文件均使用同一张输出表。解码器继续按原始条目和序号读取、校验数据。
// 只有当前选择确实需要改名时才保留新路径，分发任务后各线程只读。
struct Destinations{
 P root;
 map<const Entry*,S> renamed;
 Destinations(const P& dir,const Archive& a,const vector<const Entry*>& list,bool test):root(dir){
  if(test||list.size()<2||(!a.nameClashes&&!a.folderClashes))return;
  Names names;
  for(auto e:list){checkpoint();names.reserve(*e);}
  size_t longest=0;
  for(auto e:list){
   checkpoint();auto dest=names.assign(*e);
   longest=max(longest,dest.size());
   if(dest!=e->name)renamed.emplace(e,std::move(dest));
  }
  root=stagingPath(root,longest);
 }
 P path(const Entry& e)const{
  auto it=renamed.find(&e);
  return root/(it==renamed.end()?e.name:it->second);
 }
};
} // namespace archiveNames
