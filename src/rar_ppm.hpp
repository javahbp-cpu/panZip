#pragma once
// PPMd 变体 H。模型参数参考公有领域的 PPMd7a（D. Shkarin、D. Subbotin、I. Pavlov）。
// 使用有界上下文表，索引代替指针。负索引表示尚未展开的文本后继。
namespace fengzip::rar {
// PPMd 的模型重置时机取决于 12 字节单元何时用完。这里只记录虚拟偏移，
// 真正的状态由 Node 管理，独立限制宿主内存，不按包头大小预分配。
class PpmSpace{
 std::vector<unsigned> free[129];
 unsigned lo,hi,base,delay=0;
 static unsigned units(unsigned count){
  if(count<=1)return 0;
  unsigned n=(count+1)/2;
  unsigned step=n<=4?1:n<=12?2:n<=24?3:4;
  return (n+step-1)/step*step;
 }
 void release(unsigned addr,unsigned n){
  while(n){
   unsigned k=std::min(n,128u);
   while(units(k*2)>k)--k;
   free[k].push_back(addr);addr+=12*k;n-=k;
  }
 }
 void merge(){
  std::vector<std::pair<unsigned,unsigned>> blocks;
  for(unsigned i=1;i<=128;++i){
   for(auto addr:free[i])blocks.emplace_back(addr,i);
   free[i].clear();
  }
  std::sort(blocks.begin(),blocks.end());
  unsigned start=0,count=0;
  for(auto [addr,n]:blocks){
   if(addr!=start+count*12||count+n>65535){release(start,count);start=addr;count=0;}
   count+=n;
  }
  release(start,count);delay=255;
 }
 unsigned take(unsigned n,size_t text){
  if(free[n].empty()){
   if(hi-lo>=12*n){lo+=12*n;return lo-12*n;}
   if(!delay)merge();
  }
  for(unsigned k=n;k<=128;++k)if(!free[k].empty()){
   auto p=free[k].back();free[k].pop_back();release(p+12*n,k-n);return p;
  }
  --delay;
  if(text+12*n>=base)throw Full{};
  base-=12*n;return base;
 }
public:
 struct Full{};
 explicit PpmSpace(unsigned bytes):lo(bytes-bytes/96*84),hi(bytes),base(lo){}
 void check(size_t text)const{if(text>=base)throw Full{};}
 void context(size_t text){
  if(hi>lo)hi-=12;
  else take(1,text);
 }
 void resize(unsigned& address,unsigned old,unsigned now,size_t text){
  auto a=units(old),b=units(now);
  if(a==b)return;
  if(b<a&&(!b||free[b].empty()))release(address+12*b,a-b);
  else{
   auto next=take(b,text);
   release(address,a);address=next;
  }
 }
};
class PpmModel{
 struct State{int next;unsigned short freq;Byte value;};
 struct Node{
  int suffix;
  unsigned total;
  std::vector<State> states;
  unsigned address=0;
  unsigned count()const{return unsigned(states.size());}
  unsigned find(Byte x)const{
   for(unsigned i=0;i<count();++i)if(states[i].value==x)return i;
   throw Invalid();
  }
 };
 struct Escape{
  uint16_t sum;
  unsigned shift,wait;
  unsigned predict(){
   unsigned n=sum>>shift;sum=uint16_t(sum-n);return n?n:1;
  }
  void hit(){
   if(shift<7&&!--wait){sum=uint16_t(2*sum);wait=3u<<shift;++shift;}
  }
 };
 std::deque<Node> nodes;
 Buffer text;
 unsigned short binary[128][64]{};
 Escape see[25][16]{};
 unsigned classes[256]{};
 int top=1;
 unsigned missing,depth,initialEscape=0,success=0,run,initialRun;
 Byte previous=0;
 unsigned capacity;
 PpmSpace space;
 size_t budget;
 Word low=0,span=~Word(0),code=0;
 void charge(size_t n){support(n<=budget);budget-=n;}
 void advance(Bits& b,Word from,Word width){
  require(width&&span&&from<=code/span);
  low+=span*from;code-=span*from;span*=width;
  while((low^(low+span))<(1u<<24)||span<(1u<<15)){
   if((low^(low+span))>=(1u<<24))span=(-low)&32767;
   code=(code<<8)|b.get(8);low<<=8;span<<=8;
  }
 }
 void rescale(Node& node,unsigned& at){
  auto old=node.count();
  auto& v=node.states;
  std::rotate(v.begin(),v.begin()+at,v.begin()+at+1);
  unsigned escape=node.total;
  for(auto& s:v){
   require(escape>=s.freq);escape-=s.freq;
   s.freq=uint16_t((s.freq+(&s==&v.front()?4:0)+(missing!=0))/2);
  }
  std::stable_sort(v.begin(),v.end(),[](const State& x,const State& y){return x.freq>y.freq;});
  while(!v.back().freq){++escape;v.pop_back();}
  if(v.size()==1){
   do{v[0].freq=(v[0].freq+1)/2;escape/=2;}while(escape>1);
  }
  space.resize(node.address,old,node.count(),text.size());
  node.total=(escape+1)/2;
  for(auto& s:v)node.total+=s.freq;
  at=0;
 }
 void reinforce(int suffix,Byte value){
  Node& n=nodes.at(suffix);
  if(n.count()==1){if(n.states[0].freq<32)++n.states[0].freq;return;}
  unsigned i=n.find(value);
  if(i&&n.states[i].freq>=n.states[i-1].freq){std::swap(n.states[i],n.states[i-1]);--i;}
  if(n.states[i].freq<115){n.states[i].freq+=2;n.total+=2;}
 }
 int expand(int context,State& hit){
  int raw=hit.next;
  require(raw<0);
  State* pending[65];unsigned count=0;
  if(missing)pending[count++]=&hit;
  while(nodes.at(context).suffix){
   context=nodes[context].suffix;
   auto& n=nodes.at(context);auto& state=n.states[n.find(hit.value)];
   if(state.next!=raw){context=state.next;require(context>0);break;}
   require(count<65);pending[count++]=&state;
  }
  if(!count)return context;
  require(size_t(-raw)<=text.size());
  Byte x=text[size_t(-raw-1)];
  const auto& parent=nodes.at(context);
  unsigned frequency=parent.states[parent.find(x)].freq;
  if(parent.count()>1){
   unsigned f=frequency-1,rest=parent.total-parent.count()-f;
   require(rest);
   frequency=1+(2*f<=rest?unsigned(5*f>rest):1+(2*f+rest-1)/(2*rest));
  }
  require(frequency<=128);
  while(count){
   space.context(text.size());charge(80);
   nodes.push_back({context,0,{{raw-1,uint16_t(frequency),x}}});
   context=int(nodes.size()-1);
   pending[--count]->next=context;
  }
  return context;
 }
 void learn(int context,State& hit){
  auto& matched=nodes.at(context);
  if(hit.freq<31&&matched.suffix)reinforce(matched.suffix,hit.value);
  if(!missing){
   if(hit.next<0)hit.next=expand(context,hit);
   require(hit.next>0);top=hit.next;return;
  }
  charge(1);text.push_back(hit.value);space.check(text.size());
  int child=-int(text.size()+1),next=hit.next;
  if(next){
   if(next<0)next=expand(context,hit);
   if(!--missing){
    child=next;
    if(top!=context)text.pop_back();
   }
  }else{hit.next=child;next=context;}
  unsigned ns=matched.count();
  unsigned residual=matched.total-ns-hit.freq+1;
  unsigned steps=0;
  for(int p=top;p!=context;p=nodes[p].suffix){
   require(p>0&&++steps<=depth);
   auto& n=nodes.at(p);auto k=n.count();require(k&&k<256);
   if(k==1){
    auto& f=n.states[0].freq;f=uint16_t(f<30?2*f:120);
    n.total=f+initialEscape+(ns>3);
   }else n.total+=(2*k<ns)+2*(4*k<=ns&&n.total<=8*k);
   unsigned weight=2*(n.total+6)*hit.freq,scale=residual+n.total;
   unsigned freq=weight<6*scale?1+(weight>scale)+(weight>=4*scale):
                    4+(weight>=9*scale)+(weight>=12*scale)+(weight>=15*scale);
   n.total+=std::max(freq,3u);
   space.resize(n.address,k,k+1,text.size());
   charge(16);n.states.push_back({child,uint16_t(freq),hit.value});
  }
  top=next;
 }
public:
 PpmModel(unsigned order,unsigned mib):missing(order),depth(order),run(0u-1-std::min(order,12u)),initialRun(run),
  capacity(mib),space(mib<<20),budget(128u<<20){
  support(order>=2&&order<=64&&mib<=128);
  nodes.push_back({});nodes.push_back({0,257,{}});
  space.context(0);space.resize(nodes[1].address,0,256,0);
  for(unsigned i=0;i<256;++i)nodes[1].states.push_back({0,1,Byte(i)});
  unsigned group=0,left=1;
  for(auto& index:classes){
   index=group;if(!--left){++group;left=group<4?1:group-2;}
  }
  for(unsigned i=0;i<25;++i)for(auto& s:see[i])s={uint16_t(8*(5*i+10)),3,4};
  constexpr unsigned priors[]={0x3cdd,0x1f3f,0x59bf,0x48f3,0x64a1,0x5abc,0x6632,0x6051};
  for(unsigned i=0;i<128;++i)for(unsigned j=0;j<64;++j)binary[i][j]=uint16_t(16384-priors[j%8]/(i+2));
 }
 void start(Bits& b){low=0;span=~Word(0);code=b.get(32);require(code<span);}
 Byte decode(Bits& b){
  bool masked[256]{};
  unsigned excluded=0;
  int context=top;
  for(;;){
   auto& node=nodes.at(context);auto& states=node.states;
   unsigned n=node.count(),index=0;
   require(n>excluded&&n<=256);
   if(n==1){
    auto& only=states.front();require(only.freq&&only.freq<=128);
    unsigned count=nodes.at(node.suffix).count();
    unsigned column=(count==1?0:count==2?2:count<12?4:6)+success+
                    (previous>=64?8:0)+(only.value>=64?16:0)+((run>>26)&32);
    auto& p=binary[only.freq-1][column];
    auto cut=p;span>>=14;require(span);
    p-=uint16_t((p+32)>>7);
    success=code<span*cut;
    if(success){
     advance(b,0,cut);p+=128;++run;
     if(only.freq<128)++only.freq;
    }else{
     advance(b,cut,16384-cut);
     constexpr unsigned init[]={25,14,9,7,5,5,4,4,4,3,3,3,2,2,2,2};
     initialEscape=init[p>>10];index=n;
    }
   }else{
    Escape* estimator=nullptr;
    unsigned total=node.total;
    if(excluded){
     total=1;
     if(n<256){
      auto remaining=n-excluded;
      unsigned col=(remaining+n<nodes.at(node.suffix).count())+2*(node.total<11*n)+
                   4*(excluded>remaining)+8*(previous>=64);
      auto bucket=classes[remaining-1];require(bucket<25);
      estimator=&see[bucket][col];total=estimator->predict();
     }
     for(auto& s:states)if(!masked[s.value])total+=s.freq;
    }
    require(total&&span>=total);span/=total;
    unsigned target=code/span,start=0;
    require(target<total);
    for(;index<n;++index){
     auto& s=states[index];if(masked[s.value])continue;
     if(target<start+s.freq)break;
     start+=s.freq;
    }
    success=0;
    if(index==n){
     advance(b,start,total-start);
     if(estimator)estimator->sum=uint16_t(estimator->sum+total);
    }else{
     auto freq=states[index].freq;
     advance(b,start,freq);
     if(estimator)estimator->hit();
     if(excluded)run=initialRun;
     else if(!index){success=2u*freq>total;run+=success;}
     node.total+=4;states[index].freq+=4;
     if(!excluded&&index&&states[index].freq>states[index-1].freq){
      std::swap(states[index],states[index-1]);--index;
     }
     if(states[index].freq>124)rescale(node,index);
    }
   }
   if(index<states.size()){
    auto& hit=states[index];previous=hit.value;
    if(!missing&&hit.next>0)top=hit.next;
    else try{learn(context,hit);}
    catch(const PpmSpace::Full&){
     // 只重建概率模型，算术解码器必须从原区间继续。
     Byte value=previous;
     auto fresh=std::make_unique<PpmModel>(depth,capacity);
     fresh->low=low;fresh->span=span;fresh->code=code;
     *this=std::move(*fresh);return value;
    }
    return previous;
   }
   for(auto& s:states)masked[s.value]=true;
   excluded=n;
   do{
    context=nodes.at(context).suffix;require(context>0&&++missing<=depth);
   }while(nodes.at(context).count()==excluded);
  }
 }
};
} // namespace fengzip::rar
