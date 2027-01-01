#pragma once
namespace archiveSpace {
struct Row{
 int id;
 size_t prefix=0;
 U bytes=0;
 unsigned count=0,group=0;
};
struct Report{
 shared_ptr<Archive> archive;
 bool duplicates=false,all=false;
 S folder;
 vector<Row> rows,files;
 vector<int> keep;
 U total=0,saved=0;
 unsigned groups=0,skipped=0;
 explicit Report(shared_ptr<Archive> source):archive(std::move(source)){}
 void analyze(S dir){
  folder=std::move(dir);
  auto& entries=archive->files;
  map<wstring_view,int> index;
  for(int i=0;i<int(entries.size());i++){
   checkpoint();auto& e=entries[i];
   if(!e.name.starts_with(folder))continue;
   size_t end=e.name.find(L'\\',folder.size());
   if(end==S::npos&&e.dir)end=e.name.size();
   if(end!=S::npos){
    auto [it,added]=index.try_emplace(wstring_view(e.name).substr(0,end),int(rows.size()));
    if(added)rows.push_back({i,end});
    auto& row=rows[it->second];
    if(!e.dir){row.bytes+=e.size;++row.count;}
   }else rows.push_back({i,0,e.size,1});
   if(!e.dir){files.push_back({i,0,e.size,1});total+=e.size;}
  }
  auto larger=[](auto& a,auto& b){return a.bytes>b.bytes;};
  stable_sort(rows.begin(),rows.end(),larger);stable_sort(files.begin(),files.end(),larger);
 }
 void compare(){
  duplicates=true;
  auto& a=*archive;auto& entries=a.files;
  ArchiveLock source(a);
  check(!a.locked,tr(L"请先在工具菜单里使用密码打开。"));
  check(a.fast||a.rar||a.seven||a.tar||zipSelection::candidate(a),tr(L"这个包的压缩方式暂不支持查重。"));
  vector<int> ids;
  for(int i=0;i<int(entries.size());i++){
   auto& e=entries[i];if(e.dir)continue;
   if(e.link||(e.enc&&!a.key)||(!a.fast&&!a.rar&&!a.seven&&!a.tar&&!zipSelection::readable(a,e))){++skipped;continue;}
   if(e.size)ids.push_back(i);
  }
  sort(ids.begin(),ids.end(),[&](int i,int j){
   auto& l=entries[i];auto& r=entries[j];return l.size!=r.size?l.size>r.size:l.crc<r.crc;
  });
  // 同一大小里只要有条目没有 CRC，就要一起核对，不能把未知 CRC 当成 0。
  vector<const Entry*> candidates;
  for(size_t start=0,end;start<ids.size();start=end){
   checkpoint();end=start;bool crc=true;
   while(end<ids.size()&&entries[ids[end]].size==entries[ids[start]].size)crc&=entries[ids[end++]].hasCrc;
   for(size_t j=start;j<end;j++){
    auto& e=entries[ids[j]];
    if(end-start>1&&(!crc||(j>start&&entries[ids[j-1]].crc==e.crc)||(j+1<end&&entries[ids[j+1]].crc==e.crc))){
     candidates.push_back(&e);total+=e.size;
    }
   }
  }
  if(candidates.empty())return;
  sort(candidates.begin(),candidates.end());
  totalBytes=total;doneBytes=0;
  vector<BYTE> hashes;
  decodeJob::Transfer request{decodeJob::Mode::Hashes};request.hashes=&hashes;
  decodeJob::run(a,candidates,{},true,nullptr,nullptr,request);
  constexpr size_t width=decodeJob::hashWidth;
  check(hashes.size()==width*candidates.size(),tr(L"文件核对未完成。"));
  ids.clear();
  for(int i=0;i<int(candidates.size());++i)ids.push_back(i);
  auto cmp=[&](int l,int r){return memcmp(hashes.data()+l*width,hashes.data()+r*width,width);};
  stable_sort(ids.begin(),ids.end(),[&](int l,int r){
   return candidates[l]->size!=candidates[r]->size?candidates[l]->size>candidates[r]->size:cmp(l,r)<0;
  });
  vector<bool> omit(entries.size());
  for(size_t i=0,end;i<ids.size();i=end){
   checkpoint();auto bytes=candidates[ids[i]]->size;end=i+1;
   while(end<ids.size()&&bytes==candidates[ids[end]]->size&&!cmp(ids[i],ids[end]))end++;
   if(end-i==1)continue;
   ++groups;
   for(size_t n=i;n<end;n++){
    int id=int(candidates[ids[n]]-entries.data());
    rows.push_back({id,0,bytes,0,groups});
    if(n!=i){omit[id]=true;saved+=bytes;}
   }
  }
  // 只选文件，选中目录会再次把跳过的副本带进解压清单。
  for(int i=0;i<int(entries.size());i++)if(!omit[i]&&!entries[i].dir)keep.push_back(i);
 }
 const vector<Row>& view()const{return all?files:rows;}
 S summary()const{
  if(!duplicates)return (folder.empty()?S(tr(L"整个压缩包")):nameSafety::visible(folder))+L"    "+to_wstring(files.size())+tr(L" 个文件    共 ")+sizeText(total);
  S s=groups?to_wstring(groups)+tr(L" 组内容相同，每组只取一份可节省 ")+sizeText(saved):tr(L"没找到重复的非空文件");
  if(skipped)s+=L"    "+to_wstring(skipped)+tr(L" 项未核对");
  return s;
 }
};
}
