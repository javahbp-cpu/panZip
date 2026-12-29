#pragma once

// Windows 的目标路径可能重名。普通 ZIP 用目录中的偏移读取，输出改名不能改变被读取的条目。
namespace zipSelection {
inline bool candidate(const Archive& a){
 if(!a.nameClashes&&!a.folderClashes)return false;
 auto ext=lower(a.file.extension().native());
 return archiveNames::zipContainer(ext);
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
} // namespace zipSelection
