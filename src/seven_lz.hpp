#pragma once
// 独立的 C++17 字节流解码器。只依赖标准库，不调用平台 API。
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <istream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fengzip::seven {
using Byte=std::uint8_t;
using Word=std::uint32_t;
using Size=std::uint64_t;
using Buffer=std::vector<Byte>;
using Sink=std::function<void(const Byte*,size_t)>;
struct Unsupported:std::runtime_error{using std::runtime_error::runtime_error;};
struct Invalid:std::runtime_error{using std::runtime_error::runtime_error;};
inline void require(bool ok){if(!ok)throw Invalid("7Z 数据损坏或不完整");}
inline void support(bool ok){if(!ok)throw Unsupported("不支持此 7Z 编码或资源需求超过限制");}

struct Crc {
 Word value=~Word(0);
 void add(const Byte* p,size_t count){
  static const auto table=[]{
   std::array<Word,256> t{};
   for(Word i=0;i<256;++i){
    Word v=i;
    for(int k=0;k<8;k++)v=(v>>1)^((v&1)?0xedb88320u:0u);
    t[i]=v;
   }
   return t;
  }();
  Word v=value;
  while(count--)v=table[(v^*p++)&255]^(v>>8);
  value=v;
 }
 Word get()const{return ~value;}
};

// 限定压缩流边界，禁止损坏的块借用后续块或文件头中的数据。
class Input {
 std::istream& file;
 Buffer buf=Buffer(65536);
 size_t pos=0,end=0;
 Size left;
 void fill(){
  require(left!=0);pos=0;end=size_t(std::min<Size>(left,buf.size()));
  require(bool(file.read(reinterpret_cast<char*>(buf.data()),std::streamsize(end))));
  crc.add(buf.data(),end);
 }
public:
 Crc crc;
 Input(std::istream& src,Size offset,Size length):file(src),left(length){
  require(offset<=INT64_MAX&&bool(file.seekg(std::streamoff(offset))));
 }
 Size remaining()const{return left;}
 Byte take(){
  if(pos==end)fill();
  --left;return buf[pos++];
 }
 unsigned big16(){unsigned hi=take();return hi*256+take();}
 void copy(const Sink& sink){
  while(left){fill();sink(buf.data(),end);left-=end;}
 }
};

using Prob=std::uint16_t;
class Range {
 Input& in;
 Size stop;
 Word code=0,width=~Word(0);
 Byte next(){require(in.remaining()>stop);return in.take();}
 void normalize(){
  if(width<(1u<<24)){width<<=8;code=(code<<8)|next();}
 }
public:
 Range(Input& stream,Size count):in(stream),stop(stream.remaining()-count){
  require(count>=5&&count<=in.remaining()&&next()==0);
  for(int i=0;i<4;i++)code=(code<<8)|next();
  require(code<width);
 }
 bool finished()const{return code==0&&in.remaining()==stop;}
 unsigned bit(Prob& p){
  Word threshold=(width>>11)*p;
  unsigned one=code>=threshold;
  if(one){width-=threshold;code-=threshold;p-=p>>5;}
  else{width=threshold;p+=(2048-p)>>5;}
  normalize();return one;
 }
 Word direct(unsigned bits){
  Word n=0;
  while(bits--){
   width>>=1;
   unsigned b=code>=width;
   if(b)code-=width;
   n=(n<<1)|b;normalize();
  }
  return n;
 }
 unsigned tree(Prob* probs,unsigned bits,bool reverse=false){
  unsigned node=1,result=0;
  for(unsigned i=0;i<bits;i++){
   unsigned b=bit(probs[node]);node=2*node+b;
   if(reverse)result|=b<<i;
  }
  return reverse?result:node-(1u<<bits);
 }
};

struct LengthModel{
 Prob choice[2],low[16][8],mid[16][8],high[256];
 unsigned read(Range& coder,unsigned position){
  if(!coder.bit(choice[0]))return 2+coder.tree(low[position],3);
  if(!coder.bit(choice[1]))return 10+coder.tree(mid[position],3);
  return 18+coder.tree(high,8);
 }
};
struct Model{
 Prob match[12][16],repeat[12],first[12],second[12],third[12],shortRep[12][16];
 Prob slots[4][64],suffix[10][32],align[16];
 LengthModel normal,rep;
 void reset(){
  // 所有概率从 1/2 开始，逐个自适应更新。
  auto init=[](auto& a){std::fill(std::begin(a),std::end(a),Prob(1024));};
  for(auto& row:match)init(row);
  for(auto& row:shortRep)init(row);
  for(auto& row:slots)init(row);
  for(auto& row:suffix)init(row);
  init(align);init(repeat);init(first);init(second);init(third);
  for(auto m:{&normal,&rep}){
   init(m->choice);init(m->high);
   for(auto& row:m->low)init(row);
   for(auto& row:m->mid)init(row);
  }
 }
 // 距离按从零开始的偏移编码，0 表示复制前一个字节。
 Word distance(Range& r,unsigned length){
  unsigned slot=r.tree(slots[std::min(length-2,3u)],6);
  if(slot<4)return slot;
  unsigned bits=slot/2-1;
  Word prefix=Word(2+(slot&1))<<bits;
  if(slot<14)return prefix+r.tree(suffix[slot-4],bits,true);
  return prefix+(r.direct(bits-4)<<4)+r.tree(align,4,true);
 }
};

class Lz {
 Input& in;
 const Sink& sink;
 Buffer dict,block=Buffer(65536);
 size_t cursor=0,used=0;
 Size position=0,left;
 unsigned lc=0,lp=0,pb=0,state=0;
 std::array<Word,4> recent{};
 Model model{};
 std::vector<Prob> literals;
 void resetDict(){cursor=0;position=0;}
 void properties(Byte prop,bool lzma2){
  lc=prop%9;lp=(prop/9)%5;pb=prop/45;
  require(pb<=4&&(!lzma2||lc+lp<=4));
 }
 void resetState(){
  state=0;recent.fill(0);model.reset();
  literals.assign(size_t(768)<<(lc+lp),1024);
 }
 Byte prior(Word distance)const{
  require(distance<position&&distance<dict.size());
  size_t back=size_t(distance)+1;
  return dict[cursor>=back?cursor-back:dict.size()+cursor-back];
 }
 void emit(Byte b){
  require(left!=0);--left;++position;
  dict[cursor++]=b;if(cursor==dict.size())cursor=0;
  block[used++]=b;
  if(used==block.size()){sink(block.data(),used);used=0;}
 }
 Byte literal(Range& r){
  unsigned previous=position?prior(0):0;
  unsigned index=((unsigned(position)&((1u<<lp)-1))<<lc)+(previous>>(8-lc));
  Prob* p=literals.data()+index*768;
  unsigned node=1;
  if(state>=7){
   unsigned guide=prior(recent[0]);
   while(node<256){
    unsigned expected=(guide>>7)&1;guide<<=1;
    unsigned b=r.bit(p[256+expected*256+node]);
    node=2*node+b;if(b!=expected)break;
   }
  }
  while(node<256)node=node*2+r.bit(p[node]);
  return Byte(node);
 }
 void compressed(Size raw,Size packed,bool allowEndMarker){
  require(raw<=left);
  Range r(in,packed);
  while(raw){
   unsigned pos=unsigned(position)&((1u<<pb)-1);
   if(!r.bit(model.match[state][pos])){
    emit(literal(r));--raw;
    state=state<4?0:state<10?state-3:state-6;
    continue;
   }
   unsigned len;
   if(!r.bit(model.repeat[state])){
    len=model.normal.read(r,pos);
    for(unsigned i=3;i>0;i--)recent[i]=recent[i-1];
    recent[0]=model.distance(r,len);
    state=state<7?7:10;
   }else{
    if(!r.bit(model.first[state])){
     if(!r.bit(model.shortRep[state][pos])){
      state=state<7?9:11;emit(prior(recent[0]));--raw;continue;
     }
    }else{
     unsigned idx=!r.bit(model.second[state])?1:2+r.bit(model.third[state]);
     Word d=recent[idx];
     while(idx>0){recent[idx]=recent[idx-1];--idx;}
     recent[0]=d;
    }
    len=model.rep.read(r,pos);state=state<7?8:11;
   }
   require(len<=raw);raw-=len;
   while(len--)emit(prior(recent[0]));
  }
  // 有些 LZMA1 写入器在已知长度后仍会追加结束标记。
  if(allowEndMarker&&!r.finished()){
   unsigned pos=unsigned(position)&((1u<<pb)-1);
   require(r.bit(model.match[state][pos])&&!r.bit(model.repeat[state]));
   unsigned len=model.normal.read(r,pos);
   require(len==2&&model.distance(r,len)==UINT32_MAX);
  }
  require(r.finished());
 }
 void chunks(){
  bool needDict=true,needProps=true;
  for(;;){
   Byte control=in.take();
   if(control==0)break;
   if(control==1||control>=224){resetDict();needDict=false;needProps=true;}
   require(!needDict);
   if(control<128){
    require(control==1||control==2);
    unsigned n=in.big16()+1;
    require(n<=left);
    while(n--)emit(in.take());
    // 控制字 2 只追加原始字节。后续压缩块可以继续使用上一次的概率模型。
    continue;
   }
   unsigned raw=((control&31u)<<16)+in.big16()+1;
   unsigned packed=in.big16()+1;
   if(control>=192){properties(in.take(),true);needProps=false;}
   require(!needProps);
   if(control>=160)resetState();
   compressed(raw,packed,false);
  }
 }
public:
 Lz(Input& source,Size output,const Sink& write):in(source),sink(write),left(output){}
 void run(bool lzma2,const Buffer& props,Size capacity){
  if(!lzma2)properties(props.at(0),false);
  dict.resize(size_t(capacity));
  if(lzma2)chunks();else{resetState();compressed(left,in.remaining(),true);}
  require(!left&&!in.remaining());
  if(used)sink(block.data(),used);
 }
};
} // namespace fengzip::seven
