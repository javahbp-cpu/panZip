#pragma once
namespace decodeJob {
constexpr size_t hashWidth=32;
// 在解码进程中边读边算，固实包只解一遍。只交回摘要，不把候选文件落盘。
inline void hashFiles(const Archive& a,const vector<const Entry*>& list,BYTE* output){
 rarCrypto::Algorithm sha(BCRYPT_SHA256_ALGORITHM);
 rarCrypto::Hash hash;
 size_t active=SIZE_MAX,completed=0;U left=0;
 vector<int> slots(a.files.size(),-1);
 vector<bool> selected(a.files.size());
 for(size_t i=0;i<list.size();i++){
  auto e=list[i];auto id=size_t(e-a.files.data());
  check(!e->dir&&!e->link&&e->size&&!selected.at(id),decodeIO::badRequest);
  slots[id]=int(i);selected[id]=true;
 }
 auto feed=[&](size_t id,const BYTE* bytes,size_t n){
  checkpoint();
  if(!n)return;
  check(n<=MAXDWORD&&slots.at(id)>=0,decodeIO::badRequest);
  if(active==SIZE_MAX){
   active=id;left=a.files[id].size;
   check(BCryptCreateHash(sha.h,&hash.h,nullptr,0,nullptr,0,0)>=0,L"无法计算文件摘要。");
  }
  check(active==id&&n<=left&&BCryptHashData(hash.h,const_cast<BYTE*>(bytes),ULONG(n),0)>=0,decodeIO::badRequest);
  doneBytes+=n;left-=n;
  if(!left){
   check(BCryptFinishHash(hash.h,output+hashWidth*slots[id],hashWidth,0)>=0,L"无法核对文件内容。");
   BCryptDestroyHash(hash.h);hash.h=nullptr;slots[id]=-1;active=SIZE_MAX;++completed;
  }
 };
 if(a.tar)tarStream::extract(a,list,{},true,nullptr,feed);
 else if(a.seven||a.rar){
  decodeIO::Stream source(a.file);check(bool(source),L"无法读取压缩包。");
  if(a.seven)fengzip::seven::extract(source,*a.seven,selected,feed,checkpoint);
  else rarWin::extract(source,a,selected,feed);
 }else{
  check(a.fast||zipSelection::indexed(a,list),L"暂不支持核对这种压缩方式。");
  ZipReader reader(a.file);
  for(auto e:list){
   checkpoint();auto id=size_t(e-a.files.data());
   if(ZipReader::streaming(*e))reader.stream(*e,[&](auto data,DWORD n){feed(id,data,n);});
   else feed(id,reader.read(*e),size_t(e->size));
  }
 }
 check(completed==list.size(),L"未能读完全部候选文件。");
}
}
