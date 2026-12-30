#pragma once
inline S decodeText(const string& data){
 if(data.starts_with("\xff\xfe")){
  S text((data.size()-2)/2,0);memcpy(text.data(),data.data()+2,text.size()*2);return text;
 }
 auto text=decode(data,MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,data.data(),int(data.size()),nullptr,0)?CP_UTF8:936);
 if(!text.empty()&&text.front()==0xfeff)text.erase(0,1);
 return text;
}

namespace decodeJob {
enum class Mode:DWORD { Extract,Cache,Preview,Search,Repair,Catalog };
enum Outcome:BYTE { Skipped,Miss,Hit };
struct Transfer{
 Mode mode=Mode::Extract;
 string* preview=nullptr;
 const S* term=nullptr;
 vector<BYTE>* results=nullptr;
 Archive* catalog=nullptr;
};
constexpr DWORD maxTransfer=32u<<20;
inline void previewBytes(const Archive& a,const Entry& e,string& data){
 check(!e.dir&&e.size<=maxTransfer,L"文件过大，请解压后查看。");
 if(a.seven||a.rar)streamExtract(a,{&e},{},true,&data);
 else if(a.tar)tarStream::extract(a,{&e},{},true,&data);
 else{
  check(a.fast||(zipSelection::candidate(a)&&zipSelection::readable(a,e)),decodeIO::badRequest);
  ZipReader reader(a.file);data=reader.value(e);
 }
 check(data.size()==e.size,L"预览读取失败。");
}
// 固实 7Z、RAR 和 TAR 每包只读一次。父进程只接收每条记录的匹配状态。
inline void findText(const Archive& a,const vector<const Entry*>& list,const S& term,BYTE* result){
 vector<bool> selected(a.files.size()),hits(a.files.size());
 for(auto e:list){
  check(!e->dir&&!e->enc&&e->size&&e->size<=(2u<<20),decodeIO::badRequest);
  selected.at(size_t(e-a.files.data()))=true;
 }
 if(!a.seven&&!a.rar&&!a.tar){
  check(a.fast||zipSelection::indexed(a,list),decodeIO::badRequest);
  ZipReader reader(a.file);
  for(size_t i=0;i<list.size();++i){
   checkpoint();
   try{result[i]=containsNoCase(decodeText(reader.value(*list[i])),term)?Hit:Miss;}
   catch(const bad_alloc&){throw;}
   catch(...){checkpoint();result[i]=Skipped;}
  }
  return;
 }
 string bytes;
 auto match=[&](size_t i,const unsigned char* data,size_t n){
  check(i<a.files.size()&&selected[i]&&bytes.size()<=a.files[i].size&&n<=a.files[i].size-bytes.size(),decodeIO::badRequest);
  bytes.append(reinterpret_cast<const char*>(data),n);
  if(bytes.size()==a.files[i].size){
   hits[i]=containsNoCase(decodeText(bytes),term);bytes.clear();
  }
 };
 if(a.tar)tarStream::extract(a,list,{},true,nullptr,match);
 else{
  decodeIO::Stream source(a.file);check(bool(source),L"无法读取压缩包。");
  if(a.seven)fengzip::seven::extract(source,*a.seven,selected,match,checkpoint);
  else rarWin::extract(source,a,selected,match);
 }
 for(size_t i=0;i<list.size();++i)result[i]=hits[size_t(list[i]-a.files.data())]?Hit:Miss;
}
inline void recover(const Archive& a,const vector<const Entry*>& list,const P& root,BYTE* result){
 ZipReader reader(a.file);
 ZipWriteQueue queue;ZipWritePacer pacer;pacer.start(root);
 workers=1;
 for(size_t i=0;i<list.size();++i){
  checkpoint();
  auto& e=*list[i];
  check(zipSelection::byOffset(e)&&!e.dir,decodeIO::badRequest);
  auto path=root/to_wstring(&e-a.files.data());
  try{
   streamZipEntry(reader,e,path,false,queue,pacer,nullptr);
   result[i]=Hit;
  }catch(const S& err){
   if(!err.starts_with(L"CRC")&&!err.starts_with(L"解码失败")&&!err.starts_with(L"ZIP ")&&!err.starts_with(L"读取压缩包"))throw;
   result[i]=Skipped;
  }
 }
}
} // namespace decodeJob
