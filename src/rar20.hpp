#pragma once
namespace fengzip::rar {
// 2.x 的多声道音频预测保留上一个声道的差分。3.x 的音频过滤器逐声道还原。
struct AudioPredictor{
 int last=0,delta=0,steps[5]{},weights[5]{},errors[11]{};
 unsigned count=0;
 Byte decode(Byte value,int& channel,bool old){
  steps[4]=channel;steps[3]=steps[2];steps[2]=steps[1];
  steps[1]=delta-steps[0];steps[0]=delta;
  int estimate=last*8;
  int terms=old?5:3;
  for(int i=0;i<terms;++i)estimate+=steps[i]*weights[i];
  Byte x=Byte(((estimate+65536)/8)-value);
  int change=int(int8_t(value))*8;
  errors[0]+=std::abs(change);
  for(int i=0;i<terms;++i){
   errors[2*i+1]+=std::abs(change-steps[i]);
   errors[2*i+2]+=std::abs(change+steps[i]);
  }
  channel=delta=int8_t(x-last);last=x;
  if(((count++ + unsigned(old))&31)==0){
   unsigned best=unsigned(std::min_element(errors,errors+2*terms+1)-errors);
   if(best){
    auto& weight=weights[(best-1)/2];
    if(best&1){if(weight>=-16)--weight;}
    else if(weight<16)++weight;
   }
   std::fill_n(errors,11,0);
  }
  return x;
 }
};
struct Tables20{
 std::array<Byte,4*257> lengths{};
 Tree literal,distance,repeat,audio[4];
 AudioPredictor predictor[4];
 unsigned channels=0,channel=0;
 int change=0;
 bool valid=false;
 void read(Bits& b){
  bool sound=b.get(1);
  if(!b.get(1))lengths.fill(0);
  channels=sound?b.get(2)+1:0;
  if(channel>=channels)channel=0;
  Byte alphabet[19];
  for(auto& x:alphabet)x=Byte(b.get(4));
  Tree meta;meta.build(alphabet,19);
  unsigned total=sound?channels*257:298+48+28;
  for(unsigned i=0;i<total;){
   auto code=meta.read(b);
   if(code<16){lengths[i]=Byte((lengths[i]+code)&15);++i;continue;}
   unsigned n=code==18?11+b.get(7):3+b.get(code==16?2:3);
   require((i||code!=16)&&n<=total-i);
   Byte v=code==16?lengths[i-1]:0;
   std::fill_n(lengths.data()+i,n,v);i+=n;
  }
  auto p=lengths.data();
  if(sound)for(unsigned i=0;i<channels;++i)audio[i].build(p+i*257,257);
  else{literal.build(p,298);distance.build(p+298,48);repeat.build(p+346,28);}
  valid=true;
 }
};
} // namespace fengzip::rar
