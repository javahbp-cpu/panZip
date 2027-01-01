#pragma once
// RAR 1.x～5.x 的 LZ 匹配、规范 Huffman 表和滑动窗口。复用已有 CRC32。
#include "seven_lz.hpp"
#include "rar_blake.hpp"
#include <deque>

namespace fengzip::rar {
using Byte=std::uint8_t;
using Word=std::uint32_t;
using Size=std::uint64_t;
using Buffer=std::vector<Byte>;
using Poll=std::function<void()>;
using Sink=std::function<void(const Byte*,size_t)>;
struct Invalid:std::runtime_error{Invalid():runtime_error("RAR 数据损坏或不完整"){}};
struct Unsupported:std::runtime_error{explicit Unsupported(const char* reason="暂不支持此 RAR 编码或参数。"):runtime_error(reason){}};
inline void require(bool ok){if(!ok)throw Invalid();}
inline void support(bool ok){if(!ok)throw Unsupported();}

struct Cipher{
 std::function<void(Byte*,size_t)> decrypt;
 std::function<Word(Word)> checksum;
 std::function<Digest(const Digest&)> authenticate;
};
using Read=std::function<void(Byte*,size_t)>;
class Input{
 Read read;
 Buffer buf;
 size_t pos=0,end=0;
 Size remaining;
 const Poll& poll;
public:
 Input(Read reader,Size n,const Poll& cb):read(std::move(reader)),buf(size_t(std::min<Size>(65536,n))),remaining(n),poll(cb){}
 Size left()const{return remaining+end-pos;}
 const Byte* data(){
  if(pos==end){
   if(poll)poll();
   require(remaining!=0);
   end=size_t(std::min<Size>(remaining,buf.size()));pos=0;
   read(buf.data(),end);remaining-=end;
  }
  return buf.data()+pos;
 }
 size_t available()const{return end-pos;}
 void consume(size_t n){require(n<=available());pos+=n;}
 Byte next(){Byte x=*data();++pos;return x;}
};
// 位流按高位在前读取。最后一个字节的填充位不参与解码。
class Bits{
 Input& in;
 Size value=0;
 unsigned count=0;
 void refill(unsigned n){
  // 只预读本块内的完整字节，末尾的填充位与下一块头留给原有边界处理。
  if(left-count>=32&&in.available()>=4){
   auto p=in.data();
   value=(value<<32)|(Word(p[0])<<24)|(Word(p[1])<<16)|(Word(p[2])<<8)|p[3];
   count+=32;in.consume(4);return;
  }
  while(count<n){value=(value<<8)|in.next();count+=8;}
 }
public:
 Size left;
 Bits(Input& s,Size n):in(s),left(n){}
 unsigned peek(unsigned n){
  require(n<=32&&n<=left);
  if(count<n)refill(n);
  return unsigned((value>>(count-n))&((Size(1)<<n)-1));
 }
 void drop(unsigned n){require(n<=count&&n<=left);count-=n;left-=n;}
 unsigned get(unsigned n){auto v=peek(n);drop(n);return v;}
 void align(){get(count%8);}
};
} // namespace fengzip::rar
#include "rar_ppm.hpp"
namespace fengzip::rar {
struct Tree{
 static constexpr unsigned width=10;
 std::array<std::uint16_t,1u<<width> prefix{};
 std::array<unsigned,16> first{},base{},count{};
 std::vector<unsigned> symbols;
 void build(const Byte* lengths,unsigned n){
  count.fill(0);symbols.resize(n);
  for(unsigned i=0;i<n;++i)if(lengths[i])++count[lengths[i]];
  unsigned code=0,offset=0;
  for(unsigned i=1;i<=15;++i){
   first[i]=code;base[i]=offset;
   code+=count[i];offset+=count[i];require(code<=(1u<<i));code*=2;
  }
  auto at=base;
  for(unsigned i=0;i<n;++i)if(lengths[i])symbols[at[lengths[i]]++]=i;
  // 短码一次查表，零项交给原来的逐位解析，长码和末尾不足 10 位仍严格检查。
  prefix.fill(0);
  for(unsigned len=1;len<=width;++len){
   unsigned span=1u<<(width-len);
   for(unsigned j=0;j<count[len];++j){
    auto packed=std::uint16_t((symbols[base[len]+j]<<4)|len);
    std::fill_n(prefix.data()+(first[len]+j)*span,span,packed);
   }
  }
 }
 unsigned read(Bits& bits)const{
  if(bits.left>=width){
   auto packed=prefix[bits.peek(width)];
   if(packed){bits.drop(packed&15);return packed>>4;}
  }
  unsigned code=0;
  for(unsigned n=1;n<=15;++n){
   code=code*2+bits.get(1);
   if(code-first[n]<count[n])return symbols[base[n]+code-first[n]];
  }
  throw Invalid();
 }
};
struct Tables{
 Tree main,distance,low,repeat;
 std::array<std::uint16_t,256> bytes{};
 bool byteCodes=false;
 void prepareBytes(){
  byteCodes=main.count[8]>=128;
  if(!byteCodes)return;
  for(unsigned i=0;i<bytes.size();++i){
   auto packed=main.prefix[i<<(Tree::width-8)];
   bytes[i]=(packed&15)==8?packed>>4:256;
  }
 }
 // 新版 RAR5 可以使用 80 个距离符号，旧版为 64 个。
 std::array<Byte,306+80+16+44> lengths{};
 bool valid=false;
 void read(Bits& bits,bool five,bool wide=false){
  const unsigned nc=five?306:299,dc=five?(wide?80:64):60,lc=five?16:17,rc=five?44:28;
  const unsigned total=nc+dc+lc+rc;
  require(total<=lengths.size());
  if(!five){
   if(!bits.get(1))lengths.fill(0);
  }
  Byte alphabet[20]{};
  for(unsigned i=0;i<20;){
   unsigned len=bits.get(4);
   if(len==15){
    unsigned run=bits.get(4);
    if(run){i+=run+2;continue;}
   }
   alphabet[i++]=Byte(len);
  }
  Tree description;description.build(alphabet,20);
  for(unsigned i=0;i<total;){
   unsigned s=description.read(bits);
   if(s<16){
    lengths[i]=Byte((s+(five?0:lengths[i]))&15);++i;
   }else{
    require(s>=18||i);
    unsigned run=(s&1)?11+bits.get(7):3+bits.get(3);
    const Byte v=s>=18?0:lengths[i-1];
    require(run<=total-i);
    std::fill_n(lengths.data()+i,run,v);i+=run;
   }
  }
  auto p=lengths.data();main.build(p,nc);distance.build(p+nc,dc);
  if(five)prepareBytes();
  low.build(p+nc+dc,lc);repeat.build(p+nc+dc+lc,rc);valid=true;
 }
};
} // namespace fengzip::rar
#include "rar_vm.hpp"
#include "rar15.hpp"
#include "rar20.hpp"
namespace fengzip::rar {
inline unsigned length(Bits& bits,unsigned slot){
 if(slot<8)return slot;
 unsigned extra=slot/4-1;
 return ((4+(slot&3))<<extra)+bits.get(extra);
}
struct LegacyProgram{
 unsigned type,size,count=0;
 std::shared_ptr<VmProgram> vm;
};
// 大字典按实际输出逐页申请，开包时只分配页表。环形偏移按真实字典大小计算。
class Window{
 static constexpr size_t page=1u<<20;
 std::vector<std::unique_ptr<Byte[]>> pages;
 size_t capacity=0;
public:
 std::function<void()> beforeGrow;
 void resize(size_t n){
  if(n!=capacity){pages.clear();pages.resize(n/page+(n%page!=0));capacity=n;}
 }
 size_t size()const{return capacity;}
 size_t span(size_t pos)const{return std::min(page-pos%page,capacity-pos);}
 Byte* writable(size_t pos){
  auto& p=pages[pos/page];
  if(!p){
   if(beforeGrow&&capacity>(128u<<20))beforeGrow();
   p.reset(new Byte[std::min(page,capacity-pos/page*page)]);
  }
  return p.get()+pos%page;
 }
 const Byte* data(size_t pos)const{return pages[pos/page].get()+pos%page;}
 void put(size_t pos,Byte x){*writable(pos)=x;}
 Byte get(size_t pos)const{return *data(pos);}
};
struct History{
 std::vector<LegacyProgram> programs;
 unsigned previous=0;
 Size vmBytes=0,vmSteps=0;
 std::unique_ptr<PpmModel> ppm;
 unsigned escape=2;
 Tables code;
 std::unique_ptr<Model15> v15;
 std::unique_ptr<Tables20> v20;
 std::array<Size,4> recent{};
 unsigned last=0,low=0,reuse=0;
 Window window;
 Size head=0;
 void reset(size_t capacity){
  programs.clear();vmBytes=4u<<20;vmSteps=100000000;previous=0;v15.reset();v20.reset();ppm.reset();escape=2;
  recent.fill(0);last=low=reuse=0;head=0;code={};
  window.resize(capacity);
 }
 void remember(Size d,unsigned slot=3){
  for(unsigned i=slot;i>0;--i)recent[i]=recent[i-1];
  recent[0]=d;
 }
 Size distance(Bits& bits,bool five){
  unsigned slot=code.distance.read(bits);
  if(slot<4)return slot+1;
  unsigned n=slot/2-1;
  Size base=Size(2+(slot&1))<<n;
  if(!five&&slot>=34){
   // RAR 3 的长距离分为 14 个 64 KiB 区间和 12 个 256 KiB 区间。
   n=slot<48?16:18;
   base=slot<48?(Size(slot-32)<<16):(Size(slot-44)<<18);
  }
  if(n<4)return base+1+bits.get(n);
  support(n<=36);
  base+=Size(bits.get(n-4))<<4;
  if(!five&&reuse)--reuse;
  else{
   auto v=code.low.read(bits);
   if(!five&&v==16)reuse=15;
   else low=v;
  }
  return base+low+1;
 }
};
// 过滤器只修改输出副本，后续 LZ 引用始终取未过滤的字典。
struct Filter{
 Size start;
 unsigned size,type,channels;
 std::shared_ptr<VmCall> vm{};
 unsigned inputSize=size;
 static Word number(Bits& b){
  unsigned n=b.get(2)+1;
  Word v=0;
  for(unsigned j=0;j<n;++j)v|=Word(b.get(8))<<(8*j);
  return v;
 }
 void apply(Buffer& data)const{
  if(type==0){
   Buffer out(size);size_t p=0;
   for(unsigned c=0;c<channels;++c){
    Byte x=0;
    for(unsigned i=c;i<size;i+=channels){x=Byte(x-data[p++]);out[i]=x;}
   }
   data.swap(out);
  }else if(type==4){
   Buffer out(size);size_t p=0;
   for(unsigned c=0;c<channels;++c){
    AudioPredictor model;int delta=0;
    for(unsigned i=c;i<size;i+=channels)out[i]=model.decode(data[p++],delta,false);
   }
   data.swap(out);
  }else if(type==3){
   for(unsigned i=0;i+3<size;i+=4)if(data[i+3]==0xeb){
    Word v=data[i]|Word(data[i+1])<<8|Word(data[i+2])<<16;
    v-=Word((start+i)/4);
    for(unsigned k=0;k<3;++k)data[i+k]=Byte(v>>(k*8));
   }
  }else{
   for(unsigned i=0;i+4<size;++i)if(data[i]==0xe8||(type==2&&data[i]==0xe9)){
    ++i;
    Word pos=Word((start+i)&0xffffff),v=0;
    for(unsigned k=0;k<4;++k)v|=Word(data[i+k])<<(8*k);
    if(v&0x80000000u){if(!((v+pos)&0x80000000u))v+=1u<<24;}
    else if(v<(1u<<24))v-=pos;
    for(unsigned k=0;k<4;++k)data[i+k]=Byte(v>>(8*k));
    i+=3;
   }
  }
 }
};
class Decoder{
 History& h;
 // produced 是 LZ 字典中的位置，written 是经过整条过滤链后的文件位置。
 Size size,rawLimit,produced=0,written=0;
 bool variable=false;
 Sink write;
 const Poll& poll;
 std::deque<Filter> filters;
 Buffer filtered;
 // 直接借用字典的连续区域。到页尾或回卷前先输出，过滤器仍只改独立副本。
 Byte* raw=nullptr;
 size_t cursor=0,used=0,capacity=0;
 seven::Crc crc;
 std::optional<unsigned> oldSum;
 std::optional<Blake2sp> blake;
 void send(const Byte* data,size_t n){
  require(n<=size-written);
  if(!n)return;
  written+=n;
  if(oldSum){
   for(size_t i=0;i<n;++i){
    unsigned sum=(*oldSum+data[i])&65535;
    *oldSum=((sum<<1)|(sum>>15))&65535;
   }
  }else crc.add(data,n);
  if(blake)blake->add(data,n);
  if(write)write(data,n);
 }
 void flush(){
  if(poll)poll();
  Size at=produced-used;
  const Byte* p=raw;
  while(at<produced){
   if(filters.empty()||at<filters.front().start){
    size_t n=size_t((filters.empty()?produced:std::min(produced,filters.front().start))-at);
    send(p,n);p+=n;at+=n;
   }else{
    auto& f=filters.front();
    size_t n=std::min<size_t>(size_t(produced-at),f.size-filtered.size());
    filtered.insert(filtered.end(),p,p+n);p+=n;at+=n;
    if(filtered.size()==f.size){
     // 同一起点可以串联多个过滤器，下一段输入长度必须匹配上一段输出。
     Size start=f.start;
     do{
      auto step=std::move(filters.front());filters.pop_front();
      require(step.size==filtered.size());
      if(step.vm)FilterVm().apply(filtered,written,*step.vm,poll,h.vmSteps);
      else{step.start=written;step.apply(filtered);}
     }while(!filters.empty()&&filters.front().start==start);
     if(variable){
      require(filtered.size()<=rawLimit-produced);
      rawLimit-=filtered.size();
     }
     send(filtered.data(),filtered.size());filtered.clear();
    }
   }
  }
  used=capacity=0;
 }
 void reserve(){
  require(cursor<h.window.size());
  raw=h.window.writable(cursor);
  capacity=std::min<size_t>(65536,h.window.span(cursor));
 }
 void advance(size_t n){
  used+=n;h.head+=n;produced+=n;cursor+=n;
  if(used==capacity){
   flush();
   if(cursor==h.window.size())cursor=0;
  }
 }
 void emit(Byte x){
  require(produced<rawLimit&&h.head!=UINT64_MAX);
  if(!capacity)reserve();
  raw[used]=x;advance(1);
 }
 void copy(Size d,unsigned n){
  require(d&&d<=h.head&&d<=h.window.size()&&n&&n<=UINT64_MAX-h.head);
  h.last=n;
  while(n){
   // 旧版过滤器可能缩短输出上限，跨 flush 后重新校验。
   require(n<=rawLimit-produced);
   if(!capacity)reserve();
   size_t from=cursor>=d?cursor-size_t(d):h.window.size()-(size_t(d)-cursor);
   auto src=h.window.data(from);
   auto dst=raw+used;
   size_t take=std::min<size_t>(n,capacity-used);
   if(d==1)std::memset(dst,*src,take);
   else{
    auto span=h.window.span(from);
    if(span<d)take=std::min(take,span);
    // 回卷时源和目标可能物理重叠。先取一个周期，之后从刚生成的数据倍增。
    size_t done=std::min(take,size_t(d));
    std::memmove(dst,src,done);
    while(done<take){
     size_t part=std::min(done,take-done);
     std::memcpy(dst+done,dst,part);done+=part;
    }
   }
   advance(take);n-=unsigned(take);
  }
 }
 void filter(Bits& b){
  auto offset=Filter::number(b),n=Filter::number(b);
  auto kind=b.get(3);
  support(kind<=3&&n<=(4u<<20)&&filters.size()<8192);
  require(n&&offset<=size-produced&&n<=size-produced-offset);
  Size start=produced+offset;
  if(!filters.empty())support(start>=filters.back().start+filters.back().size);
  filters.push_back({start,n,kind,kind?1:b.get(5)+1});
 }
 // PPMd 和 LZ 仅过滤器字节来源不同，共用记录边界和参数校验。
 template<class Next>
 void legacyFilter(Next next){
  unsigned flags=next(),bytes=(flags&7)+1;
  if(bytes==7)bytes=next()+7;
  else if(bytes==8){bytes=next()<<8;bytes+=next();}
  require(bytes);
  Input record([&](Byte* p,size_t n){while(n--)*p++=Byte(next());},bytes,poll);
  Bits b(record,Size(bytes)*8);
  auto number=[&](){return vmNumber(b);};
  unsigned id=h.previous;
  if(flags&128){
   unsigned ref=number();
   if(!ref)h.programs.clear();
   id=ref?ref-1:0;
  }
  require(id<=h.programs.size()&&id<1024);
  h.previous=id;
  Size offset=number();if(flags&64)offset+=258;
  bool fresh=id==h.programs.size();
  unsigned n=flags&32?number():fresh?0:h.programs[id].size;
  std::array<Word,8> regs{};
  regs[3]=0x3c000;regs[4]=n;regs[5]=fresh?0:h.programs[id].count;
  if(flags&16){
   unsigned mask=b.get(7);
   for(unsigned i=0;i<7;++i)if(mask&(1u<<i))regs[i]=number();
  }
  if(fresh){
   auto length=number();require(length&&length<=65535&&Size(length)*8<=b.left);
   Buffer code(length);
   Byte check=0;
   for(auto& byte:code){byte=Byte(b.get(8));check^=byte;}
   require(!check);
   seven::Crc signature;signature.add(code.data(),length);
   unsigned type;
   if(length==53&&signature.get()==0xad576887)type=1;
   else if(length==57&&signature.get()==0x3cd7e57e)type=2;
   else if(length==29&&signature.get()==0x0e06077d)type=0;
   else if(length==216&&signature.get()==0xbc85e701)type=4;
   else type=5;
   LegacyProgram program{type,n,0,{}};
   if(type==5){
    support(length<=h.vmBytes);h.vmBytes-=length;
    program.vm=std::make_shared<VmProgram>();program.vm->code=std::move(code);
   }
   h.programs.push_back(std::move(program));
  }
  support(n<=(1u<<18)&&filters.size()<8192);
  auto& program=h.programs[id];program.size=n;
  require(n&&offset<=rawLimit-produced);
  Size start=produced+offset;
  if(filters.empty()||start!=filters.back().start){
   // 只为当前块的原始输入扩展上限，过滤完成后扣除实际写出长度。
   require(n<=UINT64_MAX-rawLimit);
   if(!filters.empty()){
    auto& prev=filters.back();
    require(start>=prev.start&&start-prev.start>=prev.inputSize);
   }
   rawLimit+=n;
  }
  if(!program.type||program.type==4)require(regs[0]&&regs[0]<=256);
  Filter f{start,n,program.type,regs[0]};
  if(!filters.empty()&&start==filters.back().start)f.inputSize=filters.back().inputSize;
  ++program.count;
  if(program.vm){
   f.vm=std::make_shared<VmCall>();
   f.vm->program=program.vm;f.vm->regs=regs;
   if(flags&8){
    auto len=number();support(len<=8128&&len<=h.vmBytes);h.vmBytes-=len;
    f.vm->extra.resize(len);
    for(auto& x:f.vm->extra)x=Byte(b.get(8));
   }
  }else support(!(flags&8));
  require(b.left<8);
  filters.push_back(std::move(f));
 }
 void symbol(Bits& b,unsigned s,bool five){
  if(five&&s==256){filter(b);return;}
  if(!five&&s==257){legacyFilter([&](){return b.get(8);});return;}
  unsigned again=five?257:258;
  if(s==again){copy(h.recent[0],h.last);return;}
  if(s<=again+4){
   unsigned slot=s-again-1;
   h.remember(h.recent[slot],slot);
   copy(h.recent[0],2+length(b,h.code.repeat.read(b)));return;
  }
  if(!five&&s<271){
   static constexpr unsigned width[]={2,2,3,4,5,6,6,6},start[]={1,5,9,17,33,65,129,193};
   unsigned i=s-263;
   h.remember(start[i]+b.get(width[i]));copy(h.recent[0],2);return;
  }
  unsigned n=(five?2:3)+length(b,s-(five?262:271));
  Size d=h.distance(b,five);
  // 旧格式的长度修正在距离恰好达到边界时就生效。
  n+=five?(d>256)+(d>8192)+(d>262144):(d>=8192)+(d>=262144);
  h.remember(d);copy(d,n);
 }
 void modern(Input& in,bool wide,bool padded){
  bool last=false;
  do{
   unsigned flags=in.next(),sum=in.next(),count=1+((flags>>3)&3);
   require(count<=3);
   Word bytes=0;
   for(unsigned i=0;i<count;++i)bytes|=Word(in.next())<<(8*i);
   require(sum==((0x5a^flags^bytes^(bytes>>8)^(bytes>>16))&255));
   last=flags&64;
   require(bytes<=in.left()&&(bytes||last));
   if(!bytes){require(!(flags&128));break;}
   Bits b(in,Size(bytes-1)*8+(flags&7)+1);
   if(flags&128)h.code.read(b,true,wide);
   require(h.code.valid);
   while(b.left){
    // 八位字面量可以并行查表。遇到匹配、其他码长或块尾，原位交回逐符号解码。
    if(h.code.byteCodes&&b.left>=32&&capacity-used>=4&&rawLimit-produced>=4&&h.head<=UINT64_MAX-4){
     auto v=b.peek(32);const auto& table=h.code.bytes;
     auto s0=table[v>>24],s1=table[(v>>16)&255],s2=table[(v>>8)&255],s3=table[v&255];
     if((s0|s1|s2|s3)<256){
      auto out=raw+used;
      out[0]=Byte(s0);out[1]=Byte(s1);out[2]=Byte(s2);out[3]=Byte(s3);
      b.drop(32);advance(4);continue;
     }
    }
    auto s=h.code.main.read(b);
    if(s<256)emit(Byte(s));else symbol(b,s,true);
   }
  }while(!last);
  require(!in.left()||(padded&&in.left()<16));
 }
 bool ppmBlock(Bits& b){
  auto flags=b.get(7);
  if(flags&32){
   auto order=(flags&31)+1;
   if(order>16)order=16+3*(order-16);
   h.ppm=std::make_unique<PpmModel>(order,b.get(8)+1);
  }
  require(bool(h.ppm));
  if(flags&64)h.escape=b.get(8);
  auto& model=*h.ppm;model.start(b);
  auto next=[&](){return unsigned(model.decode(b));};
  for(;;){
   auto x=next();
   if(x!=h.escape){emit(Byte(x));continue;}
   auto cmd=next();
   if(!cmd)return false;
   if(cmd==2)return true;
   if(cmd==3){legacyFilter(next);continue;}
   if(cmd==4){
    unsigned d=0;
    for(unsigned j=0;j<3;++j)d=d*256+next();
    copy(d+2,next()+32);
   }else if(cmd==5)copy(1,next()+4);
   else emit(Byte(x));
  }
 }
 void version20(Input& in){
  require(in.left()<=UINT64_MAX/8);
  Bits b(in,in.left()*8);
  if(!h.v20)h.v20=std::make_unique<Tables20>();
  auto& t=*h.v20;
  if(!t.valid)t.read(b);
  while(produced<size){
   if(t.channels){
    unsigned s=t.audio[t.channel].read(b);
    if(s==256){t.read(b);continue;}
    emit(t.predictor[t.channel].decode(Byte(s),t.change,true));
    t.channel=(t.channel+1)%t.channels;
    continue;
   }
   unsigned s=t.literal.read(b);
   if(s<256){emit(Byte(s));continue;}
   if(s==269){t.read(b);continue;}
   Size d=0;unsigned n=0;
   if(s==256){d=h.recent[0];n=h.last;}
   else if(s<=260){
    d=h.recent[s-257];
    n=2+length(b,t.repeat.read(b))+(d>=257)+(d>=8192)+(d>=262144);
   }else if(s<=268){
    static constexpr unsigned width[]={2,2,3,4,5,6,6,6},start[]={1,5,9,17,33,65,129,193};
    d=start[s-261]+b.get(width[s-261]);n=2;
   }else{
    n=3+length(b,s-270);
    unsigned slot=t.distance.read(b);
    if(slot<4)d=slot+1;
    else{
     unsigned bits=slot/2-1;
     d=1+((2u+(slot&1))<<bits)+b.get(bits);
    }
    n+=(d>=8192)+(d>=262144);
   }
   h.remember(d);copy(d,n);
  }
  if(b.left>=16){
   unsigned s=t.channels?t.audio[t.channel].read(b):t.literal.read(b);
   if(s==(t.channels?256u:269u))t.read(b);
  }
 }
 void legacy(Input& in,bool padded){
  require(in.left()<=UINT64_MAX/8);
  Bits b(in,in.left()*8);
  for(;;){
   if(!h.code.valid){
    h.low=h.reuse=0;
    b.align();
    if(b.get(1)){
     if(ppmBlock(b)){
      // PPMd 的末尾允许编码器预读区及 CBC 填充，仍须验证明文长度和校验值。
      require(b.left<=(padded?31u:16u)*8);
      return;
     }
     continue;
    }
    h.code.read(b,false);
   }
   unsigned s=h.code.main.read(b);
   if(s<256){emit(Byte(s));continue;}
   if(s!=256){symbol(b,s,false);continue;}
   h.code.valid=false;
   if(!b.get(1)){
    h.code.valid=!b.get(1);
    require(b.left<=(padded?127u:7u));return;
   }
  }
 }
public:
 Decoder(History& state,Size expected,Sink sink,const Poll& cb):h(state),size(expected),rawLimit(expected),write(std::move(sink)),poll(cb){
  if(h.window.size())cursor=size_t(h.head%h.window.size());
 }
 void run(Input& in,bool stored,bool five,bool wide,unsigned version,Word expected,const Cipher& cipher,bool hasCrc,const std::optional<Digest>& hash){
  if(version==13&&!hasCrc)oldSum=0;
  if(hash)blake.emplace();
  bool padded=bool(cipher.decrypt);
  if(stored){
   require(in.left()>=size&&in.left()-size<=(padded?15u:0u));
   while(produced<size){
    auto p=in.data();
    size_t n=size_t(std::min<Size>(in.available(),size-produced));
    send(p,n);in.consume(n);produced+=n;
   }
  }else if(size||in.left()){
   if(five)modern(in,wide,padded);
   else if(version==13||version==15){
    require(in.left()<=UINT64_MAX/8);
    Bits b(in,in.left()*8);
    if(!h.v15)h.v15=std::make_unique<Model15>();
    h.v15->decode(b,size,[&](Byte x){emit(x);},[&](unsigned d,unsigned n){
     if(!d||d>h.head){while(n--)emit(0);}
     else copy(d,n);
    });
   }
   else if(version==20||version==26)version20(in);
   else{variable=true;legacy(in,padded);}
   flush();
  }
  require(written==size&&produced==rawLimit&&filters.empty());
  if(oldSum)require(*oldSum==expected);
  else if(hasCrc&&(cipher.checksum?cipher.checksum(crc.get()):crc.get())!=expected)throw std::runtime_error("RAR CRC 校验失败");
  if(hash){
   auto digest=blake->finish();
   if(cipher.authenticate)digest=cipher.authenticate(digest);
   if(digest!=*hash)throw std::runtime_error("RAR BLAKE2sp 校验失败");
  }
 }
};
} // namespace fengzip::rar
