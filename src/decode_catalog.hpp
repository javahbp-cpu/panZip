#pragma once
namespace decodeIO {
// TAR 扫描可能解码整个压缩流。UU/XX 要先解码才能知道各段大小。
// 批量回传定长元数据和 UTF-16 名称，不在主进程解码，也不创建明文目录清单。
struct Row{
 U size,offset;
 DWORD crc;
 WORD length,flags;
};
struct Batch{
 DWORD used=0;
 void flush(){
  if(used){ask(Op::Catalog,used);used=0;}
 }
 void add(const Entry& e,U offset){
  check(!e.name.empty()&&e.name.size()<=30000,badRequest);
  auto bytes=DWORD(e.name.size()*sizeof(wchar_t));
  if(used+sizeof(Row)+bytes>sizeof(channel->rows))flush();
  Row row{e.size,offset,e.crc,WORD(e.name.size()),WORD(e.dir|e.hasCrc<<1)};
  memcpy(channel->rows+used,&row,sizeof(row));used+=sizeof(row);
  memcpy(channel->rows+used,e.name.data(),bytes);used+=bytes;
 }
};
struct Catalog{
 Archive* target=nullptr;
 U chars=0;
 set<S> names;
 void accept(const Call& call,DWORD length){
  check(target&&length&&length<=sizeof(call.rows),badRequest);
  // 先复制快照，长度、标志和每个名称都按父进程的限额重新验证。
  auto bytes=make_unique_for_overwrite<BYTE[]>(length);
  memcpy(bytes.get(),call.rows,length);
  auto& a=*target;
  auto ext=lower(a.file.extension().native());
  bool asar=ext==L".asar",shared=layered(a.file),single=ext==L".gz"&&!shared;
  for(DWORD pos=0;pos<length;){
   checkpoint();
   check(sizeof(Row)<=length-pos,badRequest);
   Row row;memcpy(&row,bytes.get()+pos,sizeof(row));pos+=sizeof(row);
   auto size=row.length*sizeof(wchar_t);
   check(size<=length-pos&&row.length<=30000&&row.flags<=3,badRequest);
   Entry e;e.name.resize(row.length);memcpy(e.name.data(),bytes.get()+pos,size);pos+=DWORD(size);
   e.dir=row.flags&1;e.size=row.size;
   check(safePath(e.name)&&(!e.dir||!e.size)&&e.size<=INT64_MAX-a.bytes,badRequest);
   chars+=e.name.size();
   if(a.tar){
    check(a.files.size()<524288&&chars<=(32u<<20)&&(!single||
          (a.files.empty()&&!e.dir&&e.name.find(L'\\')==S::npos)),badRequest);
    e.method=single?L"GZip":L"Tar";e.stamp=tarStream::displayTime(row.offset);
    e.packed=single?a.diskSize:e.size;e.sharedPacked=shared;
    e.crc=row.crc;e.hasCrc=single&&(row.flags&2);
   }else{
    check(a.native&&a.files.size()<200000&&chars<=(16u<<20)&&
          e.size<=nativeRead::maxDecodedBytes-a.bytes&&names.insert(lower(e.name)).second,badRequest);
    e.method=asar?L"ASAR":ext==L".xxe"?L"XXE":L"UUE";e.packed=e.size;e.offset=row.offset;
    if(asar)check(e.dir||(e.offset<=a.diskSize&&e.size<=a.diskSize-e.offset),badRequest);
    else check(!e.dir&&e.name.find(L'\\')==S::npos&&e.offset==a.bytes,badRequest);
   }
   a.bytes+=e.size;a.files.push_back(std::move(e));
  }
 }
};
} // namespace decodeIO
