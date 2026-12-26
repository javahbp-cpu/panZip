#pragma once
#include <bit>
#include "seven_lz.hpp"

// LZMA2 写入端。与读取端共享概率模型布局，不依赖外部编码器。
namespace fengzip::seven {
class RangeWriter {
 Size low=0;
 Word width=~Word(0);
 Byte cache=0;
 size_t pending=1;
 void shift(){
  Word lo=Word(low);unsigned carry=unsigned(low>>32);
  if(lo<0xff000000u||carry){
   Byte value=cache;
   do{bytes.push_back(Byte(value+carry));value=255;}while(--pending);
   cache=Byte(lo>>24);
  }
  ++pending;low=Word(lo<<8);
 }
 void normalize(){if(width<(1u<<24)){width<<=8;shift();}}
public:
 Buffer bytes;
 void bit(Prob& prob,unsigned one){
  auto bound=(width>>11)*prob;
  if(one){low+=bound;width-=bound;prob-=prob>>5;}
  else{width=bound;prob+=(2048-prob)>>5;}
  normalize();
 }
 void tree(Prob* probs,unsigned bits,Word code,bool reverse=false){
  unsigned node=1;
  for(unsigned i=0;i<bits;i++){
   auto digit=(code>>(reverse?i:bits-i-1))&1;
   bit(probs[node],digit);node=node*2+digit;
  }
 }
 void direct(unsigned bits,Word code){
  while(bits){
   width>>=1;
   if((code>>--bits)&1)low+=width;
   normalize();
  }
 }
 void length(LengthModel& model,unsigned pos,unsigned n){
  bit(model.choice[0],n>=10);
  if(n<10){tree(model.low[pos],3,n-2);return;}
  bit(model.choice[1],n>=18);
  if(n<18)tree(model.mid[pos],3,n-10);else tree(model.high,8,n-18);
 }
 void distance(Model& model,unsigned n,Word back){
  auto probs=model.slots[std::min(n-2,3u)];
  if(back<4){tree(probs,6,back);return;}
  unsigned bits=std::bit_width(back)-2;
  auto slot=(bits+1)*2+((back>>bits)&1);
  tree(probs,6,slot);
  if(slot<14)tree(model.suffix[slot-4],bits,back,true);
  else{direct(bits-4,back>>4);tree(model.align,4,back,true);}
 }
 bool full()const{return bytes.size()+pending>=65000;}
 void finish(){for(unsigned i=0;i<5;i++)shift();}
};

class Lzma2Encoder{
 // 每个并行块有独立的字典，块内最多回溯 1 MiB。长度以 LZMA 的 273 字节为限。
 Model model;
 std::array<Prob,768*8> literals;
 std::array<Word,4> recent{};
 unsigned state=0,depth;
 std::vector<Word> heads,prev;
 const Byte* data=nullptr;
 unsigned size=0;
 struct Match{Word distance=0;unsigned length=0,index=4;};
 Word hash(unsigned i)const{
  Word key=Word(data[i])|(Word(data[i+1])<<8)|(Word(data[i+2])<<16);
  return (key*2654435761u)>>16;
 }
 void insert(unsigned i){
  if(i+2>=size)return;
  auto& first=heads[hash(i)];
  if(depth>1)prev[i]=first;
  first=i+1;
 }
 unsigned equal(unsigned a,unsigned b,unsigned limit)const{
  unsigned length=0;
  while(length+8<=limit){
   Size x,y;std::memcpy(&x,data+a+length,8);std::memcpy(&y,data+b+length,8);
   if(x!=y)break;
   length+=8;
  }
  while(length<limit&&data[a+length]==data[b+length])++length;
  return length;
 }
 Match find(unsigned i)const{
  Match best;
  unsigned limit=std::min(size-i,273u);
  for(unsigned j=0;j<4;j++){
   auto dist=recent[j];
   if(dist>=i)continue;
   auto length=equal(i,i-dist-1,limit);
   if(length>best.length&&(length>=2||!j)){
    best={dist,length,j};if(length==limit)return best;
   }
  }
  if(limit<3)return best;
  auto entry=heads[hash(i)];
  for(unsigned probes=0;entry&&probes<depth;probes++){
   auto at=entry-1;entry=depth>1?prev[at]:0;
   if(data[at+best.length]!=data[i+best.length])continue;
   auto length=equal(i,at,limit);Word distance=i-at-1;
   if(length<3||(length==3&&distance>4095))continue;
   // 重复距离只需少量控制位，与普通匹配接近时优先保留。
   if(length>best.length+unsigned(best.index<4&&best.length>=2)){
    best={distance,length,4};if(length==limit)break;
   }
  }
  return best;
 }
 void literal(RangeWriter& r,unsigned i){
  auto probs=literals.data()+(i?(data[i-1]>>5)*768:0);
  unsigned node=1;bool guided=state>=7;
  unsigned guide=guided?data[i-recent[0]-1]:0;
  for(int k=7;k>=0;k--){
   unsigned digit=(data[i]>>k)&1,expect=(guide>>k)&1;
   r.bit(probs[node+(guided?256+expect*256:0)],digit);
   guided=guided&&digit==expect;node=node*2+digit;
  }
  state=state<4?0:state<10?state-3:state-6;
 }
 unsigned symbol(RangeWriter& r,unsigned i){
  auto hit=find(i);auto pos=i&3u;
  // 贪心取短匹配会截断下一个更长的重复串，尤其是日志中的时间和连续编号。
  if(depth>1&&hit.length>=2&&hit.length<64&&i+hit.length<size){
   auto next=find(i+1);
   if(next.length>hit.length+1||(next.length==hit.length+1&&hit.index==4&&
                               (next.index<4||next.distance<hit.distance/2))){
    hit={};
    if(i>recent[0]&&data[i]==data[i-recent[0]-1])hit={recent[0],1,0};
   }
  }
  r.bit(model.match[state][pos],hit.length!=0);
  if(!hit.length){literal(r,i);return 1;}
  unsigned index=hit.index;
  r.bit(model.repeat[state],index<4);
  if(index==4){
   r.length(model.normal,pos,hit.length);r.distance(model,hit.length,hit.distance);
   state=state<7?7:10;index=3;
  }else{
   r.bit(model.first[state],index!=0);
   if(!index){
    r.bit(model.shortRep[state][pos],hit.length>1);
    if(hit.length==1){state=state<7?9:11;return 1;}
   }else{
    r.bit(model.second[state],index!=1);
    if(index!=1)r.bit(model.third[state],index==3);
   }
   r.length(model.rep,pos,hit.length);state=state<7?8:11;
  }
  while(index){recent[index]=recent[index-1];--index;}
  recent[0]=hit.distance;return hit.length;
 }
public:
 explicit Lzma2Encoder(unsigned level):depth(level<2?1:level<5?8:level<8?24:96),heads(65536){}
 template<class Stop> void encode(const Buffer& source,bool last,Buffer& out,Stop stop){
  require(source.size()<=(1u<<20));out.clear();
  data=source.data();size=unsigned(source.size());
  std::fill(heads.begin(),heads.end(),0);if(depth>1)prev.resize(size);
  auto big16=[&](unsigned value){out.push_back(Byte(value>>8));out.push_back(Byte(value));};
  for(unsigned pos=0;pos<size;){
   stop();unsigned start=pos;
   RangeWriter r;model.reset();literals.fill(1024);recent.fill(0);state=0;
   while(pos<size&&!r.full()){
    auto length=symbol(r,pos);
    for(unsigned j=0;j<length;j++)insert(pos++);
    if((pos&16383)<length)stop();
   }
   r.finish();unsigned raw=pos-start;
   require(r.bytes.size()<=65536);
   if(r.bytes.size()+3>=raw&&raw<=65536){
    out.push_back(start?2:1);big16(raw-1);
    out.insert(out.end(),data+start,data+pos);
   }else{
    // 后续分段保留块内字典，重置状态与概率。属性为 lc=3、lp=0、pb=2。
    out.push_back(Byte((start?192u:224u)|((raw-1)>>16)));
    big16(raw-1);big16(unsigned(r.bytes.size()-1));out.push_back(93);
    out.insert(out.end(),r.bytes.begin(),r.bytes.end());
   }
  }
  if(last)out.push_back(0);
 }
};
} // namespace fengzip::seven
