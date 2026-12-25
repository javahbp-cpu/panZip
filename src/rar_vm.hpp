#pragma once
namespace fengzip::rar {
// 旧版 RAR 的过滤器是数据变换指令。只允许访问本次调用的虚拟内存和寄存器。
// 格式说明 https://github.com/bitplane/rar-research/blob/master/doc/RARVM_SPECIFICATION.md
inline Word vmNumber(Bits& b){
 switch(b.get(2)){
 case 0:return b.get(4);
 case 1:{
  Word n=b.get(8);
  return n>=16?n:0xffffff00u|(n<<4)|b.get(4);
 }
 case 2:return b.get(16);
 default:return b.get(32);
 }
}
struct VmProgram{
 Buffer code,saved;
};
struct VmCall{
 std::shared_ptr<VmProgram> program;
 std::array<Word,8> regs{};
 Buffer extra;
};
class FilterVm{
 static constexpr Word extent=1<<18,global=0x3c000,room=8192-64;
 static constexpr Word carry=1,zero=2,sign=1u<<31;
 struct Arg{
  enum Kind{constant,reg,memory} kind=constant;
  unsigned index=8;
  Word offset=0;
  void read(Bits& b,bool small){
   if(b.get(1)){kind=reg;index=b.get(3);}
   else if(!b.get(1))offset=small?b.get(8):vmNumber(b);
   else{
    kind=memory;
    if(!b.get(1))index=b.get(3);
    else{if(!b.get(1))index=b.get(3);offset=vmNumber(b);}
   }
  }
 };
 struct Step{unsigned op;bool small;Arg dst{},src{};};
 std::vector<Step> steps;
 Buffer mem=Buffer(extent);
 Word r[9]{},flags=0;
 Word load(Word addr,bool small=false)const{
  Word x=mem[addr&(extent-1)];
  if(!small)for(unsigned i=1;i<4;++i)x|=Word(mem[(addr+i)&(extent-1)])<<(8*i);
  return x;
 }
 void store(Word addr,Word x,bool small=false){
  for(unsigned i=0;i<(small?1u:4u);++i)mem[(addr+i)&(extent-1)]=Byte(x>>(8*i));
 }
 Word read(const Arg& a,bool small)const{
  if(a.kind==Arg::memory)return load(a.offset+r[a.index],small);
  Word x=a.kind==Arg::reg?r[a.index]:a.offset;
  return small?Byte(x):x;
 }
 void put(const Arg& a,Word x,bool small){
  require(a.kind!=Arg::constant);
  auto& v=r[a.index];
  if(a.kind==Arg::memory)store(v+a.offset,x,small);
  else v=small?(v&~255u)|Byte(x):x;
 }
 void push(Word x){require(r[7]>=4&&r[7]<=extent);r[7]-=4;store(r[7],x);}
 Word pop(){require(r[7]<=extent-4);auto x=load(r[7]);r[7]+=4;return x;}
 void parse(const Buffer& code,size_t used,const Poll& poll){
  require(code.size()>1&&code.size()<=65535);
  size_t at=1;
  Input input([&](Byte* dst,size_t n){std::memcpy(dst,code.data()+at,n);at+=n;},code.size()-1,poll);
  Bits b(input,input.left()*8);
  if(b.get(1)){
   Size count=Size(vmNumber(b))+1;require(count<=room-used);
   for(size_t i=0;i<count;++i)mem[global+64+used+i]=Byte(b.get(8));
  }
  static constexpr unsigned args[]={2,2,2,2,1,1,1,1,1,2,2,2,2,1,1,1,1,1,1,1,
                                    1,1,0,1,2,2,2,1,0,0,0,0,2,2,2,2,2,2,2,0};
  while(b.left>=8){
   unsigned op=b.get(1)?8+b.get(5):b.get(3);
   bool width=op<=3||op==6||op==7||(op>=9&&op<=12)||(op>=23&&op<=27)||(op>=34&&op<=38);
   Step s{op,width&&b.get(1)};
   if(args[op])s.dst.read(b,s.small);
   if(args[op]==2)s.src.read(b,s.small);
   if((op==4||op==5||op==8||(op>=13&&op<=18)||op==21)&&s.dst.kind==Arg::constant){
    Word& v=s.dst.offset;
    if(v>=256)v-=256;
    else v+=Word(steps.size())-(v>=136?264:v>=16?8:v>=8?16:0);
   }
   steps.push_back(s);
  }
  steps.push_back({22,false});
 }
 void interpret(const Poll& poll,Size& budget){
  Word pc=0;
  auto limit=std::min<Size>(budget,25000000);
  for(Size count=0;count<limit;++count){
   if(!(count%16384)&&poll)poll();
   require(pc<steps.size());--budget;
   const auto& s=steps[pc++];
   Word x=read(s.dst,s.small),y=read(s.src,s.small),mask=s.small?255u:~0u;
   auto set=[&](Word v){put(s.dst,v,s.small);};
   auto result=[&](Word v,bool c=false){
    v&=mask;flags=(c?carry:0)|(!v?zero:(v&(s.small?128:sign))?sign:0);
    if(s.op!=1&&s.op!=12)set(v);
   };
   switch(s.op){
   case 0:set(y);break;
   case 1:case 3:case 38:{
    Size sub=Size(y)+(s.op==38&&(flags&carry));result(x-Word(sub),x<sub);break;
   }
   case 2:case 37:{
    Size sum=Size(x)+y+(s.op==37&&(flags&carry));result(Word(sum),sum>mask);break;
   }
   case 4:if(flags&zero)pc=x;break;
   case 5:if(!(flags&zero))pc=x;break;
   case 6:result(x+1);break;
   case 7:result(x-1);break;
   case 8:pc=x;break;
   case 9:result(x^y);break;
   case 10:case 12:result(x&y);break;
   case 11:result(x|y);break;
   case 13:if(flags&sign)pc=x;break;
   case 14:if(!(flags&sign))pc=x;break;
   case 15:if(flags&carry)pc=x;break;
   case 16:if(flags&(zero|carry))pc=x;break;
   case 17:if(!(flags&(zero|carry)))pc=x;break;
   case 18:if(!(flags&carry))pc=x;break;
   case 19:push(x);break;
   case 20:set(pop());break;
   case 21:push(pc);pc=x;break;
   case 22:if(r[7]==extent)return;pc=pop();break;
   case 23:set(~x);break;
   case 24:case 25:case 26:{
    y&=31;if(!y)break;
    if(s.op==24)result(x<<y,((Size(x)<<y)>>(s.small?8:32))&1);
    else{
     if(s.op==26&&(x&(s.small?128:sign)))x|=~mask;
     Word value=x>>y;
     if(s.op==26&&(x&sign))value|=~0u<<(32-y);
     result(value,(x>>(y-1))&1);
    }
    break;
   }
   case 27:result(0-x,x!=0);break;
   case 28:{auto sp=r[7];for(unsigned i=0;i<7;++i)push(r[i]);push(sp);break;}
   case 29:{auto sp=pop();for(int i=6;i>=0;--i)r[i]=pop();r[7]=sp;break;}
   case 30:push(flags);break;
   case 31:flags=pop();break;
   case 32:set(Byte(y));break;
   case 33:set(Word(int8_t(y)));break;
   case 34:put(s.src,x,s.small);set(y);break;
   case 35:set(x*y);break;
   case 36:if(y)set(x/y);break;
   case 39:break;
   default:throw Invalid();
   }
  }
  throw Unsupported("RAR 过滤器超出运行限制。");
 }
public:
 void apply(Buffer& data,Size position,const VmCall& call,const Poll& poll,Size& budget){
  support(data.size()<=global);
  std::copy(data.begin(),data.end(),mem.begin());
  auto& program=*call.program;
  auto& extra=call.extra.empty()?program.saved:call.extra;
  require(extra.size()<=room);
  std::copy(extra.begin(),extra.end(),mem.begin()+global+64);
  std::copy_n(call.regs.begin(),7,r);r[6]=Word(position);r[7]=extent;
  for(unsigned i=0;i<7;++i)store(global+i*4,r[i]);
  store(global+28,Word(data.size()));store(global+36,r[6]);store(global+40,Word(position>>32));store(global+44,r[5]);
  parse(program.code,extra.size(),poll);
  interpret(poll,budget);
  auto bytes=load(global+28),pos=load(global+32),save=load(global+48);
  // 过滤结果可以扩展或缩短，输出区间不得越过虚拟内存。
  require(bytes<extent&&pos<extent&&bytes<=extent-pos&&save<=room);
  data.assign(mem.begin()+pos,mem.begin()+pos+bytes);
  program.saved.assign(mem.begin()+global+64,mem.begin()+global+64+save);
 }
};
} // namespace fengzip::rar
