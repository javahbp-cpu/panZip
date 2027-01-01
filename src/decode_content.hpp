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
enum class Mode:DWORD { Extract,Cache,Preview,Search,Repair,Catalog,Thumbnails,Hashes };
enum Outcome:BYTE { Skipped,Miss,Hit };
struct Transfer{
 Mode mode=Mode::Extract;
 string* preview=nullptr;
 const S* term=nullptr;
 vector<BYTE>* results=nullptr;
 Archive* catalog=nullptr;
 vector<BYTE>* pictures=nullptr;
 stop_token stop;
 vector<BYTE>* hashes=nullptr;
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
// 搜索和缩略图按批次处理。固实 7Z、RAR 和 TAR 每批只读一次，回调按传入的顺序编号。
template<class Consume> inline void visitContent(const Archive& a,const vector<const Entry*>& list,U limit,Consume consume){
 for(auto e:list)check(!e->dir&&!e->enc&&e->size&&e->size<=limit,decodeIO::badRequest);
 if(!a.seven&&!a.rar&&!a.tar){
  check(a.fast||zipSelection::indexed(a,list),decodeIO::badRequest);
  ZipReader reader(a.file);
  for(size_t i=0;i<list.size();++i){
   checkpoint();
   try{consume(i,reader.value(*list[i]));}
   catch(const bad_alloc&){throw;}
   catch(...){checkpoint();}
  }
  return;
 }
 vector<bool> selected(a.files.size());
 vector<unsigned> slots(a.files.size());
 for(unsigned j=0;j<list.size();++j){
  auto i=size_t(list[j]-a.files.data());
  selected.at(i)=true;slots[i]=j;
 }
 string bytes;
 auto match=[&](size_t i,const unsigned char* data,size_t n){
  check(i<a.files.size()&&selected[i]&&bytes.size()<=a.files[i].size&&n<=a.files[i].size-bytes.size(),decodeIO::badRequest);
  bytes.append(reinterpret_cast<const char*>(data),n);
  if(bytes.size()==a.files[i].size){
   consume(slots[i],bytes);bytes.clear();
  }
 };
 if(a.tar)tarStream::extract(a,list,{},true,nullptr,match);
 else{
  decodeIO::Stream source(a.file);check(bool(source),L"无法读取压缩包。");
  if(a.seven)fengzip::seven::extract(source,*a.seven,selected,match,checkpoint);
  else rarWin::extract(source,a,selected,match);
 }
}
inline void findText(const Archive& a,const vector<const Entry*>& list,const S& term,BYTE* result){
 fill_n(result,list.size(),Skipped);
 visitContent(a,list,2u<<20,[&](size_t i,const string& bytes){
  result[i]=containsNoCase(decodeText(bytes),term)?Hit:Miss;
 });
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
