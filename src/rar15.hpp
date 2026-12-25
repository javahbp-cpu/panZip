#pragma once
namespace fengzip::rar {
// RAR 1.x 的码字按长度递增排列。表中每项是该长度的符号数，
// 第 257 个符号供连续字面量模式表示序号 255。
// 格式说明 https://github.com/bitplane/rar-research/blob/master/doc/RAR13_FORMAT_SPECIFICATION.md
class Model15{
 struct Ranking{
  Byte order[256]{},weight[256]{};
  unsigned first[256]{};
  void scale(){
   for(unsigned i=0;i<256;++i){
    weight[i]=Byte(7-i/32);
    first[i]=i<7?(7-i)*32:0;
   }
  }
  Byte take(Byte index,unsigned limit=255){
   if(weight[index]>=limit)scale();
   auto target=first[weight[index]]++;
   require(target<=index);
   std::swap(order[target],order[index]);
   std::swap(weight[target],weight[index]);
   ++weight[target];
   return order[target];
  }
 } letters,controls,upper;
 Byte shortDistance[256]{};
 unsigned place=0x3500,farPlace=0,shortAvg=0,longAvg=0,nearAvg=0,bound=8193;
 unsigned litScore=128,lzScore=128,streak=0,lastDistance=0,lastLength=0;
 bool extended=false;
 static unsigned rank(Bits& b,unsigned table){
  static constexpr unsigned counts[7][13]={
   {0,0,0,0,8,8,8,9,0,0,0,0,224},
   {0,0,0,0,0,4,40,16,16,4,0,47,130},
   {0,0,0,0,0,2,5,46,64,116,24},
   {0,0,0,0,0,0,2,14,202,33,6},
   {0,0,0,0,0,0,0,0,255,2},
   {0,0,2,1,2,2,4,5,4,4,8,0,224},
   {0,0,0,5,2,2,4,5,4,4,8,2,220}
  };
  unsigned code=0,base=0;
  for(unsigned n=1;n<=12;++n){
   code=code*2+b.get(1);
   auto num=counts[table][n];
   if(code<num)return base+code;
   code-=num;base+=num;
  }
  throw Invalid();
 }
 static void score(unsigned& a,unsigned& other){
  a+=16;
  if(a>255){a=144;other/=2;}
 }
 static void update(unsigned& mean,unsigned value,unsigned shift){
  mean+=value;mean-=mean>>shift;
 }
 // 短匹配前缀 101 可按流内开关细分为 1010 和 1011。
 unsigned shortCode(Bits& b)const{
  bool high=shortAvg>=37;
  if(!b.get(1)){
   if(!high||!b.get(1))return 0;
   return 1+b.get(1);
  }
  if(!b.get(1)){
   if(b.get(1))return extended&&b.get(1)?14:high?3:1;
   if(!b.get(1))return 10;
   return b.get(1)?12+b.get(1):11;
  }
  if(!b.get(1))return b.get(1)?(high?4:2):9;
  for(unsigned i=high?5:3;i<8;++i)if(!b.get(1))return i;
  return 8;
 }
public:
 Model15(){
  for(unsigned i=0;i<256;++i){
   letters.order[i]=upper.order[i]=shortDistance[i]=Byte(i);
   controls.order[i]=Byte(0u-i);
  }
  upper.scale();
 }
 template<class Emit,class Match>
 void decode(Bits& b,Size left,Emit emit,Match match){
  unsigned control=0,bits=0,repeats=0;
  bool literalRun=false;
  auto flag=[&](){
   if(!bits){control=controls.take(Byte(rank(b,2)));bits=8;}
   return (control>>--bits)&1;
  };
  auto run=[&](unsigned d,unsigned n,bool remember=true){
   require(n&&n<=left);left-=n;
   if(remember){lastDistance=d;lastLength=n;}
   match(d,n);
  };
  while(left){
   bool one=literalRun||flag();
   bool small=!one&&!flag();
   if(!small&&(literalRun||one==(litScore>=lzScore))){
    unsigned table=(place>=0xe00)+(place>=0x3600)+(place>=0x5e00)+(place>=0x7600);
    unsigned i=rank(b,table);
    if(literalRun){
     if(!i){
      if(b.get(1)){literalRun=false;streak=0;continue;}
      unsigned n=3+b.get(1),d=rank(b,2)<<5;d+=b.get(5);
      run(d,n,false);continue;
     }
     --i;
    }else if(streak++>=16&&!bits)literalRun=true;
    i&=255;update(place,i,8);score(litScore,lzScore);
    emit(letters.take(Byte(i),161));--left;
    continue;
   }
   streak=0;
   unsigned n,d;
   if(small){
    if(repeats==2&&b.get(1)){run(lastDistance,lastLength);continue;}
    if(repeats==2)repeats=0;
    auto k=shortCode(b);
    if(k==9){++repeats;run(lastDistance,lastLength);continue;}
    repeats=0;
    if(k==14){
     n=rank(b,6)+5;d=b.get(15)+32768;
     run(d,n);continue;
    }
    if(k>9){
     n=rank(b,5)+2;
     if(k==10&&n==257){extended=!extended;continue;}
     d=recent[k-10];n+=(d>256)+(d>=bound);
    }else{
     update(shortAvg,k,4);n=k+2;
     auto i=Byte(rank(b,2));d=shortDistance[i]+1;
     if(i)std::swap(shortDistance[i],shortDistance[i-1]);
    }
   }else{
    score(lzScore,litScore);
    unsigned old=longAvg;
    if(old>=64)n=rank(b,old>=122?6:5);
    else{
     for(n=0;n<8&&!b.get(1);++n){}
     if(n==8)n=b.get(8);
    }
    update(longAvg,n,5);
    auto i=rank(b,(farPlace>=0x700)+(farPlace>=0x2900));
    update(farPlace,i,8);
    d=unsigned(upper.take(Byte(i)))*128+b.get(7);
    unsigned nextBound=(nearAvg>176||(place>=0x2a00&&old<64))?32512:8193;
    if(n!=1&&n!=4){
     if(!n&&d<=bound)update(nearAvg,1,8);
     else if(nearAvg)--nearAvg;
    }
    n+=3+(d>=bound)+8*(d<=256);bound=nextBound;
   }
   for(unsigned j=3;j;--j)recent[j]=recent[j-1];
   recent[0]=d;run(d,n);
  }
 }
private:
 unsigned recent[4]{};
};
} // namespace fengzip::rar
