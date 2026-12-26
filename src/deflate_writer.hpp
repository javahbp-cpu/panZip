#pragma once
#include "ordered_write.hpp"

// ZIP 和 GZIP 共用一个 RFC 1951 输出流。每块独立压缩，始终按原顺序输出。
namespace deflateWrite {
using namespace deflateStream;
using Buffer=vector<Byte>;
using Encoder=unique_ptr<libdeflate_compressor,decltype(&libdeflate_free_compressor)>;
inline Encoder encoder(unsigned level){
 Encoder enc(level?libdeflate_alloc_compressor(level):nullptr,libdeflate_free_compressor);
 check(!level||enc!=nullptr,L"压缩内存不足。");return enc;
}
constexpr unsigned chunk=orderedWrite::chunk;
inline void connect(Buffer& packed,size_t n,size_t expected){
 // libdeflate 的最后一个块可能结束于字节中间。按码表找到 BFINAL 和末位，
 // 清掉 BFINAL 后插入一个空的非末尾 Stored 块，下一段才能从字节边界开始。
 Input input(std::move(packed),n);Bits bits{input};
 static const Trees fixed=[](){Trees t;t.fixed();return t;}();
 Trees dyn;bool last=false;size_t header=0,produced=0;
 do{
  checkpoint();header=input.pos*8-bits.have;
  last=bits.get(1);auto type=bits.get(2);require(type!=3);
  if(!type){
   bits.align();auto bytes=bits.get(16);
   require((bytes^bits.get(16))==65535&&input.remaining>=bytes);
   input.remaining-=bytes;input.pos+=bytes;produced+=bytes;continue;
  }
  if(type==2)dyn.dynamic(bits);
  const auto& tree=type==2?dyn:fixed;
  for(;;){
   auto code=tree.literals.read(bits);
   if(code<256){++produced;continue;}
   if(code==256)break;
   require(code<=285);code-=257;
   auto length=lenBase[code]+bits.get(lenBits[code]);
   auto dist=tree.distances.read(bits);require(dist<30);
   require(distBase[dist]+bits.get(distBits(dist))<=produced);
   produced+=length;
  }
 }while(!last);
 auto end=input.pos*8-bits.have;
 require(produced==expected&&(end+7)/8==n);
 packed=std::move(input.buf);packed[header/8]&=Byte(~(1u<<(header%8)));
 if(end%8)packed[end/8]&=Byte((1u<<(end%8))-1);
 packed.resize(n);packed.resize((end+3+7)/8,0);
 packed.insert(packed.end(),{0,0,255,255});
}
inline void encode(libdeflate_compressor* enc,const Buffer& bytes,bool last,Buffer& packed){
 checkpoint();packed.resize(bytes.size());
 size_t n=enc&&!bytes.empty()?libdeflate_deflate_compress(enc,bytes.data(),bytes.size(),packed.data(),packed.size()):0;
 if(n&&n<bytes.size()){
  if(last)packed.resize(n);else connect(packed,n,bytes.size());
  return;
 }
 packed.clear();
 size_t at=0;
 do{
  unsigned length=unsigned(min<size_t>(65535,bytes.size()-at));
  packed.insert(packed.end(),{Byte(last&&at+length==bytes.size()),Byte(length),Byte(length>>8),Byte(~length),Byte(~length>>8)});
  packed.insert(packed.end(),bytes.begin()+at,bytes.begin()+at+length);at+=length;
 }while(at<bytes.size());
}
struct Codec{
 Encoder enc;
 explicit Codec(unsigned level):enc(encoder(level)){}
 void encode(const Buffer& bytes,bool last,Buffer& packed){deflateWrite::encode(enc.get(),bytes,last,packed);}
};
using Stream=orderedWrite::Stream<Codec>;
} // namespace deflateWrite
