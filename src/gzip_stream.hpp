#pragma once
namespace gzipStream {
using deflateStream::Input;
using deflateStream::Output;
using deflateStream::Sink;
struct Meta{string name;U size=0;DWORD crc=0,mtime=0;unsigned members=0;};
inline void valid(bool ok){check(ok,L"GZIP 数据不完整或校验失败。");}
inline Meta read(HANDLE file,U bytes,const Sink& sink){
 Input input(file,bytes);Meta result;
 auto dword=[&](){DWORD value=0;for(unsigned i=0;i<32;i+=8)value|=input.byte()<<i;return value;};
 while(input.remaining){
  checkpoint();unsigned first=input.byte();
  if(!first&&result.members){
   while(input.remaining)valid(!input.byte());
   break;
  }
  valid(first==31);string header(1,char(first));
  auto byte=[&](){valid(header.size()<(1u<<20));auto b=input.byte();header.push_back(char(b));return b;};
  valid(byte()==139&&byte()==8);unsigned flags=byte();valid(!(flags&224));
  DWORD mtime=0;for(unsigned i=0;i<32;i+=8)mtime|=byte()<<i;
  if(!result.members)result.mtime=mtime;
  byte();byte();
  if(flags&4){unsigned n=byte();n+=byte()<<8;while(n--)byte();}
  if(flags&8){
   while(auto c=byte())if(!result.members){valid(result.name.size()<65535);result.name.push_back(char(c));}
  }
  if(flags&16)while(byte()){}
  if(flags&2){
   auto crc=input.byte();crc|=input.byte()<<8;
   valid((libdeflate_crc32(0,header.data(),header.size())&65535)==crc);
  }
  Output out(INT64_MAX-result.size,sink);deflateStream::inflate(input,out);
  valid(dword()==out.crc&&dword()==DWORD(out.emitted));
  result.size+=out.emitted;result.crc=out.crc;++result.members;
 }
 valid(result.members!=0);return result;
}
} // namespace gzipStream
