#pragma once
// 包内允许省略目录记录。把 docs\a.txt 中的 docs 也作为目录参与重名检查，
// 同时区分仅在 Windows 上落盘冲突的目录和包内完全重名的记录。
namespace archiveNames {
inline bool zipContainer(wstring_view ext){
 return ext==L".zip"||ext==L".zipx"||ext==L".jar"||ext==L".apk"||ext==L".xpi"||ext==L".cbz";
}
struct Key{DWORD hash;unsigned index,length;};
inline void inspect(Archive& a,bool parents,const wchar_t* duplicate=nullptr){
 vector<Key> keys;keys.reserve(a.files.size());
 // 大包中的父目录可能交错出现。小型缓存避免为每个文件重复排序整串父目录。
 vector<wstring_view> recent(parents?clamp<size_t>(a.files.size()/2,16,16384):0);
 wstring_view previous;
 S folded;
 for(unsigned i=0;i<a.files.size();++i){
  checkpoint();
  wstring_view path=a.files[i].name;
  folded=path;CharLowerBuffW(folded.data(),DWORD(folded.size()));
  DWORD hash=libdeflate_crc32(0,folded.data(),folded.size()*sizeof(wchar_t));
  keys.push_back({hash,i,unsigned(path.size())});
  if(!parents||a.folderClashes)continue;
  auto end=path.rfind(L'\\');
  if(end==S::npos||path.substr(0,end)==previous)continue;
  previous=path.substr(0,end);
  // 逐段续算，避免长路径重复扫描。缓存只跳过确实见过的相同前缀。
  size_t from=0;hash=0;
  for(size_t pos=path.find(L'\\');pos!=S::npos;pos=path.find(L'\\',pos+1)){
   hash=libdeflate_crc32(hash,folded.data()+from,(pos-from)*sizeof(wchar_t));from=pos;
   auto prefix=path.substr(0,pos);
   auto& seen=recent[hash%recent.size()];
   if(seen==prefix)continue;
   seen=prefix;
   // 极深目录不无限分配检查表，改在解压时按所选条目分配路径。
   if(keys.size()-i>2*fengzip::zipEntries){a.folderClashes=true;break;}
   keys.push_back({hash,i,unsigned(pos)});
  }
 }
 // 只排序定长键。散列相同的组再核对完整路径，不能凭散列判断重名。
 sort(keys.begin(),keys.end(),[](const Key& l,const Key& r){return l.hash<r.hash;});
 for(size_t i=0;i<keys.size();){
  auto end=i+1;
  while(end<keys.size()&&keys[end].hash==keys[i].hash)++end;
  if(end==i+1){++i;continue;}
  // 缓存冲突只会重复记录已见过的目录，优先消除完全相同的父路径。
  const auto& head=keys[i];
  wstring_view name=a.files[head.index].name;
  if(head.length<name.size()&&all_of(keys.begin()+i+1,keys.begin()+end,[&](const Key& k){
   wstring_view other=a.files[k.index].name;
   return k.length==head.length&&k.length<other.size()&&other.substr(0,k.length)==name.substr(0,head.length);
  })){i=end;continue;}
  // 先收集目录，再检查文件。同一组可以有多份文件和目录，结果不依赖排序顺序。
  map<S,wstring_view> folders;
  if(parents)for(size_t j=i;j<end;++j){
   checkpoint();auto& key=keys[j];auto& e=a.files[key.index];
   if(!e.dir&&key.length==e.name.size())continue;
   auto path=wstring_view(e.name).substr(0,key.length);
   auto [it,unique]=folders.try_emplace(lower(S(path)),path);
   if(!unique&&it->second!=path)a.folderClashes=true;
  }
  map<S,unsigned> entries;
  set<pair<wstring_view,bool>> exact;
  for(;i<end;++i){
   checkpoint();auto& key=keys[i];auto& e=a.files[key.index];
   if(key.length!=e.name.size())continue;
   // 原生流式格式仍拒绝完全相同的重复记录。大小写不同的路径可以按原始序号区分。
   if(duplicate)check(exact.emplace(e.name,e.dir).second,duplicate);
   auto [it,unique]=entries.try_emplace(lower(e.name),key.index);
   if(!e.dir&&folders.contains(it->first))a.folderClashes=e.alsoParent=true;
   if(!unique){
    a.nameClashes=true;
    e.nameClash=a.files[it->second].nameClash=true;
   }
  }
 }
 if(a.nameClashes||a.folderClashes)a.fast=false;
}
} // namespace archiveNames
