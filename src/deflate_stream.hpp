#pragma once
#include <array>

// RFC 1951。大文件只保留输入块、输出块和最近 32 KiB 的回溯窗口。
namespace deflateStream {
using Byte=unsigned char;
constexpr DWORD block=512u<<10;
inline void require(bool ok){if(!ok)throw S(L"解码失败，Deflate 数据不完整或格式错误。");}
struct Input{
 HANDLE file;
 U remaining;
 vector<Byte> buf=vector<Byte>(128u<<10);
 function<void()> poll=checkpoint;
 size_t pos=0,end=0;
 Input(HANDLE h,U bytes):file(h),remaining(bytes){}
 Input(vector<Byte>&& memory,size_t n):file(nullptr),remaining(n),buf(std::move(memory)),end(n){}
 bool refill(){
  if(!remaining)return false;
  poll();
  pos=0;end=min<U>(remaining,buf.size());
  readExact(file,buf.data(),DWORD(end));return true;
 }
 unsigned byte(){
  if(pos==end)require(refill());
  --remaining;return buf[pos++];
 }
 void copy(Byte* to,size_t count){
  while(count){
   if(pos==end)require(refill());
   auto n=min(count,end-pos);
   memcpy(to,buf.data()+pos,n);to+=n;pos+=n;count-=n;remaining-=n;
  }
 }
 // 最后一个码可能只用了预读字节的一部分，把尚未消费的整字节交回 GZIP 尾部解析。
 void unread(unsigned n){
  if(n<=pos){pos-=n;remaining+=n;return;}
  LARGE_INTEGER back{};back.QuadPart=-LONGLONG(end-pos+n);
  require(SetFilePointerEx(file,back,nullptr,FILE_CURRENT));pos=end=0;remaining+=n;
 }
};
struct Bits{
 Input& in;
 unsigned bits=0,have=0;
 void fill(unsigned n){
  while(have<n&&in.remaining){bits|=in.byte()<<have;have+=8;}
 }
 void drop(unsigned n){require(have>=n);bits>>=n;have-=n;}
 unsigned get(unsigned n){
  fill(n);auto value=bits&((1u<<n)-1);drop(n);return value;
 }
 void align(){drop(have%8);in.unread(have/8);bits=have=0;}
};
inline unsigned reverse(unsigned v,unsigned n){
 v=((v&0x5555)<<1)|((v>>1)&0x5555);
 v=((v&0x3333)<<2)|((v>>2)&0x3333);
 v=((v&0x0f0f)<<4)|((v>>4)&0x0f0f);
 return (((v&255)<<8)|(v>>8))>>(16-n);
}
struct Codes{
 static constexpr unsigned width=10;
 array<unsigned short,1u<<width> fast{};
 array<unsigned short,288> symbols{};
 array<unsigned,16> count{},first{},base{};
 void build(const Byte* lengths,unsigned n,bool allowSingle=true,bool allowEmpty=false){
  count.fill(0);fast.fill(0);
  for(unsigned i=0;i<n;++i)if(lengths[i])++count[lengths[i]];
  int free=1;unsigned total=0;
  for(unsigned len=1;len<=15;++len){
   first[len]=(first[len-1]+count[len-1])<<1;
   base[len]=total;total+=count[len];free=free*2-int(count[len]);require(free>=0);
  }
  require(!free||(allowSingle&&total==1&&count[1])||(allowEmpty&&!total));
  auto next=base;
  for(unsigned sym=0;sym<n;++sym){
   unsigned len=lengths[sym];if(!len)continue;
   auto index=next[len]++;symbols[index]=sym;
   if(len<=width){
    auto code=reverse(first[len]+index-base[len],len);
    for(unsigned j=code;j<fast.size();j+=1u<<len)fast[j]=(sym<<4)|len;
   }
  }
 }
 unsigned read(Bits& b)const{
  b.fill(width);
  auto value=fast[b.bits&(fast.size()-1)];
  if(value){b.drop(value&15);return value>>4;}
  b.fill(15);
  auto code=reverse(b.bits&32767,15);
  for(unsigned len=width+1;len<=15;++len){
   auto i=(code>>(15-len))-first[len];
   if(i<count[len]){b.drop(len);return symbols[base[len]+i];}
  }
  throw S(L"解码失败，Deflate 码无效。");
 }
};
struct Trees{
 Codes literals,distances;
 void fixed(){
  array<Byte,288> lengths{};
  for(unsigned i=0;i<288;++i)lengths[i]=i<144?8:i<256?9:i<280?7:8;
  literals.build(lengths.data(),288);
  lengths.fill(5);distances.build(lengths.data(),32);
 }
 void dynamic(Bits& b){
  auto nl=b.get(5)+257,nd=b.get(5)+1,nc=b.get(4)+4;
  require(nl<=286&&nd<=32);
  constexpr unsigned order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
  array<Byte,320> lengths{};
  for(unsigned i=0;i<nc;++i)lengths[order[i]]=b.get(3);
  Codes table;table.build(lengths.data(),19,false);
  for(unsigned i=0;i<nl+nd;){
   auto v=table.read(b);
   if(v<16){lengths[i++]=Byte(v);continue;}
   require(v!=16||i);
   auto repeat=v==16?3+b.get(2):v==17?3+b.get(3):11+b.get(7);
   require(repeat<=nl+nd-i);
   Byte prior=v==16?lengths[i-1]:0;
   fill_n(lengths.data()+i,repeat,prior);i+=repeat;
  }
  require(lengths[256]!=0);
  literals.build(lengths.data(),nl);distances.build(lengths.data()+nl,nd,true,true);
 }
};
constexpr unsigned lenBase[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
constexpr unsigned lenBits[]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
constexpr unsigned distBase[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
constexpr unsigned distBits(unsigned code){return code<4?0:(code/2)-1;}
using Sink=function<void(const Byte*,DWORD)>;
struct Output{
 static constexpr size_t window=32768;
 vector<Byte> buffer=vector<Byte>(block+window);
 Byte* data=buffer.data()+window;
 U limit,emitted=0;
 unsigned used=0;
 DWORD crc=0;
 const Sink& write;
 function<void()> poll=checkpoint;
 Output(U size,const Sink& sink):limit(size),write(sink){}
 void flush(){
  if(!used)return;
  poll();require(used<=limit-emitted);
  crc=libdeflate_crc32(crc,data,used);write(data,used);
  if(used==block)memcpy(buffer.data(),data+used-window,window);
  emitted+=used;used=0;
 }
 void match(unsigned dist,unsigned length){
  require(dist<=emitted+used);
  while(length){
   auto n=min<unsigned>(length,block-used);
   auto p=data+used;
   if(dist>=n)memcpy(p,p-dist,n);
   else if(dist==1)memset(p,p[-1],n);
   else{
    // LZ 匹配允许重叠，先复制一个周期，随后按已生成的长度翻倍。
    memcpy(p,p-dist,dist);
    for(unsigned i=dist;i<n;i*=2)memcpy(p+i,p,min(i,n-i));
   }
   used+=n;length-=n;if(used==block)flush();
  }
 }
};
inline void inflate(Input& input,Output& out){
 Bits b{input};
 static const Trees fixed=[](){Trees t;t.fixed();return t;}();
 Trees dyn;
 bool last=false;
 do{
  input.poll();last=b.get(1);auto type=b.get(2);require(type!=3);
  if(!type){
   b.align();auto n=b.get(16);require((n^b.get(16))==65535);
   while(n){
    auto count=min<unsigned>(n,block-out.used);
    input.copy(out.data+out.used,count);out.used+=count;n-=count;
    if(out.used==block)out.flush();
   }
   continue;
  }
  if(type==2)dyn.dynamic(b);
  const auto& codes=type==2?dyn:fixed;
  for(;;){
   unsigned code=codes.literals.read(b);
   if(code<256){
    out.data[out.used++]=Byte(code);
    if(out.used==block)out.flush();
   }else if(code==256)break;
   else{
    require(code<=285);code-=257;
    auto length=lenBase[code]+b.get(lenBits[code]);
    auto dc=codes.distances.read(b);require(dc<30);
    out.match(distBase[dc]+b.get(distBits(dc)),length);
   }
  }
 }while(!last);
 b.align();out.flush();
}
} // namespace deflateStream
