#pragma once
#include <string_view>
#include "folder_sizes.hpp"

// 列表排序常重复比较同一路径。直接比较文件名视图，避免每次分配路径和小写副本。
inline wstring_view entryLeaf(wstring_view path){
 auto pos=path.find_last_of(L"\\/");
 return pos==wstring_view::npos?path:path.substr(pos+1);
}
inline bool leafLess(const S& a,const S& b){
 auto left=entryLeaf(a),right=entryLeaf(b);
 return CompareStringOrdinal(left.data(),int(left.size()),right.data(),int(right.size()),TRUE)==CSTR_LESS_THAN;
}

// 只借用当前包的目录，切换包（包括首屏补全）时丢弃所有旧序号。
struct ArchiveList {
 FolderSizes sizes;
 FolderSizes::Count stats(const Entry& entry,int i)const{
  if(entry.dir)return sizes.totals.at(i);
  return {entry.size,entry.packed,1,entry.sharedPacked};
 }
 weak_ptr<Archive> source;
 size_t count=0;
 vector<int> rows,ordered;
 int column=-1;
 bool ascending=true,folder=false;
 S key;
 // 仅缓存 ASCII 路径。含其他字符的路径交给 Windows，保持 FindStringOrdinal 的匹配规则。
 string folded;
 vector<uint32_t> offsets;
 bool tried=false;
 static bool fold(wstring_view input,string& out){
  for(auto c:input){
   if(c>127)return false;
   out+=char(c>=L'A'&&c<=L'Z'?c+(L'a'-L'A'):c);
  }
  return true;
 }
 void prepare(const vector<Entry>& files){
  if(tried)return;
  tried=true;
  constexpr size_t budget=32u<<20;
  if(files.size()+1>budget/sizeof(uint32_t))return;
  size_t limit=budget-(files.size()+1)*sizeof(uint32_t);
  size_t units=0;
  for(auto& file:files){
   if(file.name.size()>limit-units)return;
   units+=file.name.size();
  }
  folded.reserve(units);
  offsets.reserve(files.size()+1);
  offsets.push_back(0);
  for(auto& file:files){
   auto start=folded.size();
   if(!fold(file.name,folded))folded.resize(start);
   offsets.push_back(uint32_t(folded.size()));
  }
 }
 void update(const shared_ptr<Archive>& archive,S text,bool directory,int sortColumn,bool asc,FolderSizes* ready=nullptr){
  if(!archive){*this={};return;}
  auto& files=archive->files;
  bool same=source.lock()==archive&&count==files.size();
  if(!same){
   *this={};source=archive;count=files.size();
   if(ready)sizes=std::move(*ready);else sizes.build(files);
  }
  bool sameOrder=same&&column==sortColumn&&ascending==asc;
  if(!sameOrder)ordered.clear();
  // 关键字延长只会减少命中项。退格、切换目录模式、改变排序时重新计算。
  bool narrow=sameOrder&&folder==directory&&text.starts_with(key);
  string term;
  bool ascii=!directory&&!text.empty()&&fold(text,term);
  if(ascii)prepare(files);
  auto matches=[&](int i){
   if(text.empty())return true;
   if(directory)return files[i].name.starts_with(text);
   if(!ascii||offsets.empty()||offsets[i]==offsets[i+1])return containsNoCase(files[i].name,text);
   return string_view(folded).substr(offsets[i],offsets[i+1]-offsets[i]).find(term)!=string_view::npos;
  };
  if(narrow){
   if(text!=key)erase_if(rows,[&](int i){return !matches(i);});
  }else{
   // 列标题切换时保留当前行顺序，排序键相等的条目不跳动。
   bool resort=same&&sortColumn>=0&&folder==directory&&text==key;
   if(!resort)rows.clear();
   if(text.empty())rows.reserve(files.size());
   if(!ordered.empty()){
    for(int i:ordered)if(matches(i))rows.push_back(i);
   }else{
    if(!resort)for(size_t i=0;i<files.size();++i)if(matches(int(i)))rows.push_back(int(i));
    if(sortColumn>=0){
     stable_sort(rows.begin(),rows.end(),[&](int i,int j){
      if(!asc)swap(i,j);
      auto& l=files[i];auto& r=files[j];
      switch(sortColumn){
       case 0:return leafLess(l.name,r.name);
       case 1:return stats(l,i).bytes<stats(r,j).bytes;
       case 2:return stats(l,i).packed<stats(r,j).packed;
       case 3:return l.stamp<r.stamp;
       case 4:return l.method<r.method;
       default:return l.name<r.name;
      }
     });
     if(rows.size()==files.size())ordered=rows;
    }
   }
  }
  key=std::move(text);folder=directory;column=sortColumn;ascending=asc;
 }
};
