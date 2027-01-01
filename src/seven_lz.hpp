#pragma once
// 独立的 C++17 字节流解码器。只依赖标准库，不调用平台 API。
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <istream>
#include <memory>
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
#ifdef PANZIP_CRC32
  if(count)value=~PANZIP_CRC32(~value,p,count);
#else
  static const auto table=[]{
   std::array<std::array<Word,256>,8> t{};
   for(Word i=0;i<256;++i){
    Word v=i;
    for(int k=0;k<8;k++)v=(v>>1)^((v&1)?0xedb88320u:0u);
    t[0][i]=v;
   }
   for(size_t k=1;k<t.size();++k)for(unsigned i=0;i<256;++i){
    Word v=t[k-1][i];t[k][i]=(v>>8)^t[0][v&255];
   }
   return t;
  }();
  Word v=value;
  // 一次处理 8 个字节，不要求输入对齐，也不依赖主机字节序。
  while(count>=8){
   v^=Word(p[0])|(Word(p[1])<<8)|(Word(p[2])<<16)|(Word(p[3])<<24);
   v=table[7][v&255]^table[6][(v>>8)&255]^table[5][(v>>16)&255]^table[4][v>>24]^
     table[3][p[4]]^table[2][p[5]]^table[1][p[6]]^table[0][p[7]];
   p+=8;count-=8;
  }
  while(count--)v=table[0][(v^*p++)&255]^(v>>8);
  value=v;
#endif
 }
 Word get()const{return ~value;}
};

// 限定压缩流边界，禁止损坏的块借用后续块或文件头中的数据。
class Input {
 std::istream& file;
 Buffer buf;
 size_t pos=0,end=0;
 Size left;
 bool checksum;
 void fill(){
  require(left!=0);pos=0;end=size_t(std::min<Size>(left,buf.size()));
  require(bool(file.read(reinterpret_cast<char*>(buf.data()),std::streamsize(end))));
  if(checksum)crc.add(buf.data(),end);
 }
public:
 Crc crc;
 Input(std::istream& src,Size offset,Size length,bool checkCrc=false):file(src),
  buf(size_t(std::min<Size>(length,262144))),left(length),checksum(checkCrc){
  require(offset<=INT64_MAX&&bool(file.seekg(std::streamoff(offset))));
 }
 Size remaining()const{return left;}
 // 只借出当前编码块以内的连续字节。用完这段后才能再次填充缓冲区。
 const Byte* takeWindow(Size limit,const Byte*& until){
  if(pos==end)fill();
  auto first=buf.data()+pos;
  size_t n=size_t(std::min<Size>(end-pos,limit));
  pos+=n;left-=n;until=first+n;
  return first;
 }
 Byte take(){
  if(pos==end)fill();
  --left;return buf[pos++];
 }
 unsigned big16(){unsigned hi=take();return hi*256+take();}
 void skip(size_t n){
  require(n<=left);
  while(n){
   if(pos==end)fill();
   auto step=std::min(end-pos,n);
   pos+=step;left-=step;n-=step;
  }
 }
 void read(Byte* out,size_t n){
  require(n<=left);
  while(n){
   if(pos==end)fill();
   size_t count=std::min(n,end-pos);
   std::memcpy(out,buf.data()+pos,count);
   pos+=count;left-=count;out+=count;n-=count;
  }
 }
 void copy(const Sink& sink){
  while(left){fill();sink(buf.data(),end);left-=end;}
 }
};

using Prob=std::uint16_t;
#if defined(__clang__) || defined(__GNUC__)
#define PANZIP_INLINE inline __attribute__((always_inline))
#else
#define PANZIP_INLINE inline
#endif
class Range {
 Input& in;
 Size stop;
 Word code=0,width=~Word(0);
 const Byte* cursor=nullptr;
 const Byte* end=nullptr;
 Byte next(){
  if(cursor==end){
   require(in.remaining()>stop);
   cursor=in.takeWindow(in.remaining()-stop,end);
  }
  return *cursor++;
 }
 void normalize(){
  if(width<(1u<<24)){width<<=8;code=(code<<8)|next();}
 }
public:
 Range(Input& stream,Size count):in(stream),stop(stream.remaining()-count){
  require(count>=5&&count<=in.remaining()&&next()==0);
  for(int i=0;i<4;i++)code=(code<<8)|next();
  require(code<width);
 }
 bool finished()const{return code==0&&cursor==end&&in.remaining()==stop;}
 unsigned bit(Prob& p){
  Word prob=p,threshold=(width>>11)*prob;
  unsigned one=code>=threshold;
  if(one){code-=threshold;width-=threshold;p-=prob>>5;}else{width=threshold;p+=(2048-prob)>>5;}
  normalize();return one;
 }
 // 字面量、匹配长度和距离槽共用正向概率树。每位最多补一个字节，窗口末尾逐位检查。
 template<unsigned Bits,unsigned Depth=0> PANZIP_INLINE unsigned forward(Prob* probs,unsigned node=1){
  static_assert(Depth<Bits&&Bits<=8);
  if(size_t(end-cursor)<Bits-Depth){
   while(node<(1u<<Bits))node=2*node+bit(probs[node]);
   return node-(1u<<Bits);
  }
  auto ptr=cursor;
  Word c=code,w=width,prob=probs[node];
  #ifdef __clang__
  #pragma clang loop unroll(full)
  #endif
  for(unsigned i=Depth;i<Bits;i++){
   Word threshold=(w>>11)*prob;
   // 同时读入两个子节点，让下一位的概率读取不必等当前位解完。
   Word children=0;
   if(i+1<Bits)std::memcpy(&children,probs+2*node,4);
   unsigned zero=c<threshold;
   Word lo=c-threshold,hi=w-threshold;
   c=zero?c:lo;w=zero?threshold:hi;
   // 位为 0 时向 2048 靠拢，位为 1 时向 0 靠拢。加 31 保持向零取整。
   probs[node]=Prob(prob+((31+2017*zero-prob)>>5));
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
   children=(children<<16)|(children>>16);
#endif
   prob=zero?(children&65535):children>>16;
   node=2*node+unsigned(!zero);
   if(w<(1u<<24)){c=(c<<8)|*ptr++;w<<=8;}
  }
  cursor=ptr;code=c;width=w;
  return node-(1u<<Bits);
 }
 Word direct(unsigned bits){
  // 距离的高位不更新概率表。把区间和编码值留在局部变量中，补字节仍由 next 检查边界。
  Word n=0,w=width,c=code;
  while(bits--){
   w>>=1;
   unsigned b=c>=w;
   c=b?c-w:c;
   n=2*n+b;
   if(w<(1u<<24)){w<<=8;c=(c<<8)|next();}
  }
  width=w;code=c;return n;
 }
 unsigned reverse(Prob* probs,unsigned bits){
  unsigned node=1,result=0;
  for(unsigned i=0;i<bits;i++){
   unsigned b=bit(probs[node]);node=2*node+b;
   result|=b<<i;
  }
  return result;
 }
};

struct LengthModel{
 Prob choice[2],low[16][8],mid[16][8],high[256];
 unsigned read(Range& coder,unsigned position){
  if(!coder.bit(choice[0]))return 2+coder.forward<3>(low[position]);
  if(!coder.bit(choice[1]))return 10+coder.forward<3>(mid[position]);
  return 18+coder.forward<8>(high);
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
  unsigned slot=r.forward<6>(slots[std::min(length-2,3u)]);
  if(slot<4)return slot;
  unsigned bits=slot/2-1;
  Word prefix=Word(2+(slot&1))<<bits;
  if(slot<14)return prefix+r.reverse(suffix[slot-4],bits);
  // 先消费高位，再用正向概率树解码低四位。距离后缀按低位在前还原。
  Word tail=r.direct(bits-4);
  static constexpr Byte flip[16]={0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15};
  return prefix+(tail<<4)+flip[r.forward<4>(align)];
 }
};

class Lz {
 Input& in;
 const Sink& sink;
 std::unique_ptr<Byte[]> dict;
 size_t capacity=0;
 size_t cursor=0,used=0;
 Size position=0,left;
 unsigned lc=0,lp=0,pb=0,state=0;
 std::array<Word,4> recent{};
 Model model{};
 std::vector<Prob> literals;
 void resetDict(){flush();cursor=0;position=0;}
 void properties(Byte prop,bool lzma2){
  lc=prop%9;lp=(prop/9)%5;pb=prop/45;
  require(pb<=4&&(!lzma2||lc+lp<=4));
 }
 void resetState(){
  state=0;recent.fill(0);model.reset();
  literals.assign(size_t(768)<<(lc+lp),1024);
 }
 Byte prior(Word distance)const{
  require(distance<position&&distance<capacity);
  size_t back=size_t(distance)+1;
  return dict[cursor>=back?cursor-back:capacity+cursor-back];
 }
 // 直接从字典中交付连续片段，回卷或重置前必须先交付尚未输出的数据。
 void flush(){
  if(used)sink(dict.get()+cursor-used,used);
  used=0;
 }
 PANZIP_INLINE void advance(size_t n){
  cursor+=n;used+=n;position+=n;
  if(used>=(256u<<10)||cursor==capacity)flush();
  if(cursor==capacity)cursor=0;
 }
 PANZIP_INLINE void emit(Byte b){dict[cursor]=b;advance(1);}
 PANZIP_INLINE void match(Word distance,size_t n){
  require(distance<position&&distance<capacity);
  size_t back=size_t(distance)+1;
  size_t src=cursor>=back?cursor-back:capacity+cursor-back;
  if(n<=back&&n<=capacity-std::max(cursor,src)){
   std::memmove(dict.get()+cursor,dict.get()+src,n);advance(n);return;
  }
  while(n){
   size_t count=std::min(n,capacity-std::max(cursor,src));
   auto dst=dict.get()+cursor;
   auto from=dict.get()+src;
   // 重叠引用按先写先读展开，不能用 memmove 代替。
   if(count<=back)std::memmove(dst,from,count);
   else if(back==1)std::memset(dst,*from,count);
   else for(size_t i=0;i<count;++i)dst[i]=from[i];
   advance(count);src+=count;if(src==capacity)src=0;n-=count;
  }
 }
 Byte literal(Range& r){
  unsigned previous=position?dict[cursor?cursor-1:capacity-1]:0;
  unsigned index=((unsigned(position)&((1u<<lp)-1))<<lc)+(previous>>(8-lc));
  Prob* p=literals.data()+index*768;
  unsigned node=1;
  if(state<7)return Byte(r.forward<8>(p));
  {
   // 失配之前，导引字节的高位就是树路径。最高位的 1 表示根节点。
   unsigned guide=256u+prior(recent[0]);
#ifdef __clang__
#pragma clang loop unroll(full)
#endif
   for(unsigned depth=0;depth<8;++depth){
    unsigned next=guide>>(7-depth);
    unsigned slot=256+((next&1)<<8)+(next>>1);
    unsigned b=r.bit(p[slot]);
    node=(next&~1u)+b;
    if(b!=(next&1))break;
   }
  }
  // 导引字节较早失配时，剩余位也可沿普通字面量树连续解码。
  if(node<4)return Byte(r.forward<8,1>(p,node));
  if(node<8)return Byte(r.forward<8,2>(p,node));
  if(node<16)return Byte(r.forward<8,3>(p,node));
  while(node<256)node=node*2+r.bit(p[node]);
  return Byte(node);
 }
 void compressed(Size raw,Size packed,bool allowEndMarker){
  require(raw<=left);left-=raw;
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
   match(recent[0],len);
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
 void chunks(bool beforeReset){
  bool needDict=true,needProps=true;
  for(;;){
   Byte control=in.take();
   // 分段时相邻段共享下一个重置控制字。只有真实的重置才可代替中间段的结束符。
   if(beforeReset&&!in.remaining()){require(control==1||control>=224);break;}
   if(control==0){require(!beforeReset);break;}
   if(control==1||control>=224){resetDict();needDict=false;needProps=true;}
   require(!needDict);
   if(control<128){
    require(control==1||control==2);
    unsigned n=in.big16()+1;
    require(n<=left);left-=n;
    while(n){
     size_t count=std::min<size_t>(capacity-cursor,n);
     in.read(dict.get()+cursor,count);advance(count);n-=unsigned(count);
    }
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
 void run(bool lzma2,const Buffer& props,Size capacity,bool beforeReset=false){
  if(!lzma2)properties(props.at(0),false);
  this->capacity=size_t(capacity);
  dict.reset(new Byte[this->capacity]);
  if(lzma2)chunks(beforeReset);else{resetState();compressed(left,in.remaining(),true);}
  require(!left&&!in.remaining());
  flush();
 }
};
#undef PANZIP_INLINE
} // namespace fengzip::seven
