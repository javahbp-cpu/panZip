#pragma once
namespace tarStream {
using File=zipWriter::File;
inline U seconds(const FILETIME& stamp){
 auto ticks=(U(stamp.dwHighDateTime)<<32)|stamp.dwLowDateTime;
 return ticks<116444736000000000ull?0:ticks/10000000-11644473600ull;
}
inline string attribute(string key,string value){
 string body=" "+key+"="+value+"\n";
 auto length=body.size()+1;
 while(length!=to_string(length).size()+body.size())length=to_string(length).size()+body.size();
 return to_string(length)+body;
}
inline void writeTar(const vector<File>& files,const Sink& send){
 const array<Byte,1024> zero{};
 auto pad=[&](U size){if(size%512)send(zero.data(),DWORD(512-size%512));};
 auto header=[&](string_view name,char type,U size,U time){
  array<Byte,512> block{};
  auto put=[&](size_t pos,string_view value){memcpy(block.data()+pos,value.data(),value.size());};
  auto octal=[&](size_t pos,unsigned digits,U value){
   while(digits){block[pos+--digits]=Byte('0'+value%8);value>>=3;}
   check(!value,L"TAR 字段超过支持范围。");
  };
  valid(name.size()<=100);
  put(0,name);octal(100,7,type=='5'?0755:0644);
  octal(108,7,0);octal(116,7,0);octal(124,11,size);octal(136,11,time);
  put(148,"        ");block[156]=type;put(257,"ustar");put(263,"00");
  unsigned sum=0;for(auto c:block)sum+=c;
  octal(148,6,sum);block[154]=0;send(block.data(),512);
 };
 unsigned serial=0;
 for(auto& file:files){
  checkpoint();++serial;
  bool dir=file.attr&FILE_ATTRIBUTE_DIRECTORY;
  U size=file.size,time=seconds(file.stamp);
  constexpr U limit=(1ull<<33)-1;
  string paxData;
  if(file.name.size()>100||any_of(file.name.begin(),file.name.end(),[](unsigned char c){return c>=128;}))
   paxData+=attribute("path",file.name);
  if(size>limit){paxData+=attribute("size",to_string(size));size=0;}
  if(time>limit){paxData+=attribute("mtime",to_string(time));time=0;}
  if(!paxData.empty()){
   header("PaxHeaders/"+to_string(serial),'x',paxData.size(),time);
   send(reinterpret_cast<const Byte*>(paxData.data()),DWORD(paxData.size()));pad(paxData.size());
  }
  header(file.name.size()<=100?file.name:"PaxFile-"+to_string(serial)+(dir?"/":""),dir?'5':'0',size,time);
  if(!dir){zipWriter::stream(file,send);pad(file.size);}
 }
 send(zero.data(),DWORD(zero.size()));
}
inline void create(const vector<P>& paths,const P& target,unsigned level){
 auto type=codec(target);bool single=type==L"gzip"&&!layered(target);
 check(type==L"tar"||type==L"gzip"||type==L"xz"||type==L"bzip2",L"该格式仅支持读取。");
 if(single)check(paths.size()==1&&fs::is_regular_file(paths[0]),L"GZIP 仅支持单个文件，多个文件请选 TAR.GZ。");
 vector<File> files;
 check(zipWriter::collect(paths,files),L"文件名超长。");
 if(type==L"xz"||type==L"bzip2"){
  success(engine({L"a",L"-t"+type,L"-mx="+to_wstring(level),L"-siarchive.tar",L"-bso0",L"-bsp0",L"--",target.wstring()},
                 false,{},96ull<<20,{},false,{},[&](HANDLE pipe){
   writeTar(files,[&](const Byte* data,DWORD n){
    checkpoint();DWORD written=0;
    check(WriteFile(pipe,data,n,&written,nullptr)&&written==n,L"压缩数据管道已关闭，请检查磁盘空间。");
   });
  }));
  return;
 }
 ofstream out(target,ios::binary);out.exceptions(ios::badbit|ios::failbit);
 Sink write=[&](const Byte* bytes,DWORD n){out.write(reinterpret_cast<const char*>(bytes),n);};
 if(type==L"tar")writeTar(files,write);
 else{
  auto word=[&](U n){for(int i=0;i<4;i++)out.put(char(n>>(8*i)));};
  out.put(31);out.put(char(139));out.put(8);out.put(single?8:0);
  word(single?min<U>(seconds(files[0].stamp),UINT32_MAX):0);out.put(0);out.put(char(255));
  if(single)out.write(files[0].name.c_str(),files[0].name.size()+1);
  deflateWrite::Stream encoder(level,write);
  Sink send=[&](const Byte* data,DWORD n){encoder.feed(data,n);};
  if(single)zipWriter::stream(files[0],send);else writeTar(files,send);
  encoder.finish();word(encoder.crc);word(encoder.size);
 }
 out.close();
}
} // namespace tarStream
