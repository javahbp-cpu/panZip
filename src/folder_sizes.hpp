#pragma once
// 只对有显式目录的包建索引。用文件路径的连续区间做差，嵌套再深也只统计一遍文件。
struct FolderSizes {
 struct Count{U bytes=0,packed=0;unsigned files=0,solid=0;};
 vector<Count> totals;
 void build(const vector<Entry>& entries){
  totals.clear();
  if(none_of(entries.begin(),entries.end(),[](auto& e){return e.dir;}))return;
  vector<int> ordered;ordered.reserve(entries.size());
  for(int i=0;i<int(entries.size());i++)if(!entries[i].dir)ordered.push_back(i);
  sort(ordered.begin(),ordered.end(),[&](int i,int j){return entries[i].name<entries[j].name;});
  vector<Count> sums(ordered.size()+1);
  for(size_t i=0;i<ordered.size();i++){
   auto& f=entries[ordered[i]];auto& sum=sums[i+1];sum=sums[i];
   sum.bytes+=f.size;sum.packed+=f.packed;sum.files++;sum.solid+=f.sharedPacked;
  }
  auto before=[&](const S& key){
   return sums[lower_bound(ordered.begin(),ordered.end(),key,[&](int i,const S& k){return entries[i].name<k;})-ordered.begin()];
  };
  totals.resize(entries.size());
  for(size_t i=0;i<entries.size();++i)if(entries[i].dir){
   auto prefix=entries[i].name+L"\\";
   auto a=before(prefix);++prefix.back();auto b=before(prefix);
   totals[i]={b.bytes-a.bytes,b.packed-a.packed,b.files-a.files,b.solid-a.solid};
  }
 }
};
