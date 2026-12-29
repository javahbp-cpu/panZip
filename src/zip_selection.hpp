#pragma once
#include <deque>

// Windows 的目标路径可能重名。普通 ZIP 用目录中的偏移读取，输出改名不能改变被读取的条目。
namespace zipSelection {
inline bool candidate(const Archive& a){
 if(!a.nameClashes&&!a.folderClashes)return false;
 auto ext=lower(a.file.extension().native());
 return ext==L".zip"||ext==L".zipx";
}
inline bool byOffset(const Entry& e){
 return !e.enc&&(e.dir||(e.hasCrc&&e.offset!=UINT64_MAX&&!ZipReader::special(e)));
}
inline bool readable(const Archive& a,const Entry& e){
 if(byOffset(e))return true;
 // 特殊方法仍由兼容引擎按原名输出到管道。完全重名时不能据此选择单条记录。
 return a.folderClashes&&!a.cp&&!e.enc&&!e.nameClash&&e.hasCrc&&e.packed<=a.diskSize&&zipStreamMethod(e);
}
inline bool indexed(const Archive& a,const vector<const Entry*>& list){
 return candidate(a)&&all_of(list.begin(),list.end(),[&](auto e){return readable(a,*e);});
}

// 兼容引擎用 -ssc 按原名选取。如果只选了部分完全同名的记录，不能悄悄把其余记录一起取出。
inline void checkNames(const Archive& a,const vector<const Entry*>& list){
 if(!a.nameClashes)return;
 map<wstring_view,size_t> pending;
 for(auto e:list)if(e->nameClash)++pending[e->name];
 if(pending.empty())return;
 for(auto& e:a.files){
  checkpoint();auto it=pending.find(e.name);
  if(it==pending.end())continue;
  check(it->second!=0,L"兼容解压无法区分完全同名的条目，请一起选择同名项或解压整个包。");
  --it->second;
 }
}

// 兼容模式也不能因选中了文件而多提取同名子树。若两者都选中，不能静默丢掉其中一个。
inline void excludeUnselectedFolders(vector<S>& args,const vector<const Entry*>& list){
 set<wstring_view> excluded;
 for(auto e:list)if(e->alsoParent&&excluded.insert(e->name).second)excludeChildFolder(args,*e);
 if(excluded.empty())return;
 constexpr auto conflict=L"兼容模式无法同时提取文件和同名目录。请使用常规解压或分别提取。";
 for(auto e:list){
  checkpoint();wstring_view path=e->name;
  check(!e->dir||!excluded.contains(path),conflict);
  for(auto pos=path.find(L'\\');pos!=S::npos;pos=path.find(L'\\',pos+1))
   check(!excluded.contains(path.substr(0,pos)),conflict);
 }
}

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
   check(used.size()<=2*fengzip::zipEntries,L"ZIP 目录层级过多。");
  });
 }
 S claim(wstring_view parent,S name,bool dir){
  auto& next=used.at({parent,lower(name)});
  if(!next){next=1;return name;}
  auto suffix=dir?S{}:archiveSuffix(name);
  name.resize(name.size()-suffix.size());
  for(;;){
   checkpoint();
   auto number=L" ("+to_wstring(++next)+L")";
   check(number.size()+suffix.size()<255,L"重名文件的扩展名过长，请单独提取。");
   auto length=min(name.size(),255-number.size()-suffix.size());
   if(length&&IS_HIGH_SURROGATE(name[length-1]))--length;
   auto dest=name.substr(0,length)+number+suffix;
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
inline void extract(const Archive& a,const vector<const Entry*>& list,const P& root,bool test,outputFiles::SpaceGuard* space){
 if(test||list.size()<2){fastExtract(a,list,root,test,nullptr,space);return;}
 deque<Entry> renamed;
 map<const Entry*,S> streamNames;
 auto output=list;
 size_t longest=0;
 {
  Names names;
  for(auto e:list){checkpoint();names.reserve(*e);}
  for(auto& e:output){
   checkpoint();auto dest=names.assign(*e);
   longest=max(longest,dest.size());
   if(dest==e->name)continue;
   if(!e->dir&&ZipReader::special(*e))streamNames.emplace(e,std::move(dest));
   else{
    auto& copy=renamed.emplace_back(*e);copy.name=std::move(dest);e=&copy;
   }
  }
 }
 fastExtract(a,output,stagingPath(root,longest),false,nullptr,space,streamNames);
}
} // namespace zipSelection
