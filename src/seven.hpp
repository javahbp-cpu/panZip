#pragma once
#include "seven_lz.hpp"
#include <optional>
#include <sstream>
#include <set>
#include <utility>

namespace fengzip::seven {
using Checksum=std::optional<Word>;
inline void verify(Checksum expected,const Crc& sum){
 if(expected&&*expected!=sum.get())throw Invalid("7Z CRC 校验失败");
}
inline Word le32(const Byte* p){
 return Word(p[0])|(Word(p[1])<<8)|(Word(p[2])<<16)|(Word(p[3])<<24);
}
inline void store32(Byte* p,Word v){
 for(int j=0;j<4;j++){p[j]=Byte(v);v>>=8;}
}
struct Limits{
 Size dictionary=128ull<<20;
 Size header=32ull<<20;
 size_t entries=250000;
};
// 资源超限必须停止。只有编码尚未实现时，才允许上层改用兼容引擎。
struct LimitExceeded:std::runtime_error{using std::runtime_error::runtime_error;};
inline void checkDictionary(Size bytes,Size limit){
 if(bytes>limit||bytes>SIZE_MAX)throw LimitExceeded("7Z 解码内存需求超过限制");
}
struct Cursor{
 const Byte* p;
 size_t left;
 Cursor take(Size n){
  require(n<=left);
  auto start=p;p+=size_t(n);left-=size_t(n);
  return {start,size_t(n)};
 }
 Byte one(){return *take(1).p;}
 Word word(){return le32(take(4).p);}
 Size wide(){Size lo=word();return lo|(Size(word())<<32);}
 Size number(){
  unsigned first=one(),mask=128;
  Size n=0;
  // 首字节开头连续的 1 表示跟随的低位字节数。
  for(unsigned i=0;i<8;i++,mask>>=1){
   if(!(first&mask))return n|(Size(first&(mask-1))<<(8*i));
   n|=Size(one())<<(8*i);
  }
  return n;
 }
 size_t count(size_t max){
  auto n=number();support(n<=max);return size_t(n);
 }
 size_t entries(size_t max){
  auto n=number();
  if(n>max)throw LimitExceeded("7Z 条目过多");
  return size_t(n);
 }
 std::vector<bool> flags(size_t n,bool optional=false){
  if(optional&&one())return std::vector<bool>(n,true);
  std::vector<bool> v(n);
  Byte b=0;
  for(size_t i=0;i<n;i++){
   if(i%8==0)b=one();
   v[i]=(b&(128>>(i%8)))!=0;
  }
  return v;
 }
 std::vector<Checksum> sums(size_t n){
  auto defined=flags(n,true);
  std::vector<Checksum> v(n);
  for(size_t i=0;i<n;++i)if(defined[i])v[i]=word();
  return v;
 }
};
enum :Word { Copy=0,Delta=3,Lzma=0x030101,Lzma2=0x21,X86=0x03030103,Arm=0x03030501,Thumb=0x03030701,Arm64=10,Bcj2=0x0303011b };
struct Codec{Word id=0;Buffer props;};
struct Part{Size size=0;Checksum crc;size_t file=0;};
struct Stream{
 Codec codec;
 Size offset=0,packed=0,raw=0;
 Checksum packedCrc;
 size_t index=4;
 bool assigned=false,beforeReset=false;
};
struct Folder:Stream{
 Codec filter;
 std::vector<Stream> branches;
 Checksum crc;
 std::vector<Part> parts;
};
struct Item{
 std::u16string name;
 bool directory=false;
 Size size=0,packed=0,mtime=0;
 Word codec=Copy;
 Checksum crc;
};
struct Archive{
 std::vector<Folder> folders;
 std::vector<Item> files;
 Size total=0;
 Limits limits;
};

// 过滤器在固实块范围内连续运行，保留跨越输出缓冲边界的指令尾部。
class Filter {
 const Sink& sink;
 Word method,pc=0;
 unsigned distance=0,mask=0;
 Size position=0,previous=0;
 std::array<Byte,256> history{};
 Buffer data;
 static bool sign(Byte b){return b==0||b==255;}
 size_t x86(){
  size_t i=0;
  static constexpr unsigned look[]={0,1,2,2,3,3,3,3};
  while(i+5<=data.size()){
   Byte* p=data.data()+i;
   if((*p&254)!=232){++i;continue;}
   Size here=position+i;
   if(mask){
    auto gap=here-previous;
    mask=gap>3?0:(mask<<(gap-1))&7;
   }
   previous=here;
   if(mask&&((mask&(mask-1))||sign(p[4-look[mask]]))){
    mask=((mask<<1)|1)&7;++i;continue;
   }
   if(!sign(p[4])){mask=((mask<<1)|1)&7;++i;continue;}
   Word address=le32(p+1),ip=pc+Word(here)+5,result;
   for(;;){
    result=address-ip;
    if(!mask)break;
    unsigned shift=8*look[mask];
    if(!sign(Byte(result>>(24-shift))))break;
    address=result^((Word(1)<<(32-shift))-1);
   }
   store32(p+1,result);p[4]=(p[4]&1)?255:0;
   mask=0;i+=5;
  }
  return i;
 }
 size_t thumb(){
  size_t i=0;
  while(i+4<=data.size()){
   auto p=data.data()+i;
   if((p[1]&248)!=240||(p[3]&248)!=248){i+=2;continue;}
   Word offset=((p[1]&7u)<<19)|(Word(p[0])<<11)|((p[3]&7u)<<8)|p[2];
   offset-=(pc+Word(position+i)+4)>>1;
   p[1]=Byte(240|((offset>>19)&7));p[0]=Byte(offset>>11);
   p[3]=Byte(248|((offset>>8)&7));p[2]=Byte(offset);
   i+=4;
  }
  return i;
 }
 void arm64(Byte* p,Word ip){
  Word ins=le32(p);
  if((ins>>26)==0x25){
   store32(p,0x94000000u|((ins-(ip>>2))&0x03ffffffu));
  }else if((ins&0x9f000000u)==0x90000000u){
   // ADRP 把页偏移拆在两个字段里，过滤器只转换小范围页偏移。
   Word pages=((ins>>29)&3)|((ins>>3)&0x1ffffcu);
   if((pages+0x20000u)&0x1c0000u)return;
   pages=(pages-(ip>>12))&0x3ffff;
   if(pages&0x20000)pages|=0x1c0000;
   store32(p,(ins&0x9000001fu)|((pages&3)<<29)|((pages&0x1ffffc)<<3));
  }
 }
public:
 Filter(const Codec& filter,const Sink& write):sink(write),method(filter.id){
  if(method==Delta)distance=unsigned(filter.props[0])+1;
  else if(filter.props.size()==4)pc=le32(filter.props.data());
 }
 void push(const Byte* src,size_t n){
  if(!method){sink(src,n);return;}
  data.insert(data.end(),src,src+n);
  size_t consumed=data.size();
  if(method==Delta){
   for(auto& b:data){
    b=Byte(b+history[(position-distance)&255]);history[position&255]=b;++position;
   }
  }else{
   if(method==X86)consumed=x86();
   else if(method==Thumb)consumed=thumb();
   else{
    consumed-=consumed%4;
    for(size_t i=0;i<consumed;i+=4){
     if(method==Arm64){arm64(data.data()+i,pc+Word(position+i));continue;}
     if(data[i+3]!=235)continue;
     auto p=data.data()+i;Word v=le32(p)-((pc+Word(position+i)+8)>>2);
     store32(p,v);p[3]=235;
    }
   }
   position+=consumed;
  }
  if(consumed)sink(data.data(),consumed);
  data.erase(data.begin(),data.begin()+consumed);
 }
 void finish(){if(!data.empty())sink(data.data(),data.size());}
};

inline Size dictionarySize(const Codec& codec){
 if(codec.id==Lzma2){
  require(codec.props.size()==1&&codec.props[0]<=40);
  unsigned p=codec.props[0];return p==40?UINT32_MAX:Size(2+(p&1))<<(11+p/2);
 }
 if(codec.id==Lzma){
  require(codec.props.size()==5&&codec.props[0]<225);
  return std::max<Word>(4096,le32(codec.props.data()+1));
 }
 return 0;
}
inline void decodeStream(std::istream& file,const Stream& f,const Limits& limits,const Sink& sink){
 Input input(file,f.offset,f.packed,f.packedCrc.has_value());
 if(f.codec.id==Copy)input.copy(sink);
 else{
  Size capacity=std::min(f.raw,dictionarySize(f.codec));
  checkDictionary(capacity,limits.dictionary);
  Lz(input,f.raw,sink).run(f.codec.id==Lzma2,f.codec.props,capacity,f.beforeReset);
 }
 verify(f.packedCrc,input.crc);
}
// BCJ2：先解开体积较小的 CALL、JUMP 和选择位流，主数据仍按块解码。
inline void decodeBcj2(std::istream& file,const Folder& f,const Limits& limits,const Sink& output,
                       const std::function<void()>& poll){
 std::array<Buffer,3> extra;
 for(int j=0;j<3;j++){
  const auto& stream=f.branches[j+1];
  extra[j].reserve(size_t(stream.raw));
  decodeStream(file,stream,limits,[&](const Byte* p,size_t n){
   if(poll)poll();
   extra[j].insert(extra[j].end(),p,p+n);
  });
  require(extra[j].size()==stream.raw);
 }
 std::istringstream bits(std::string(extra[2].begin(),extra[2].end()),std::ios::binary);
 Input input(bits,0,extra[2].size());Range range(input,extra[2].size());
 std::array<Prob,258> models;models.fill(1024);
 size_t used[2]={};
 Byte previous=0;
 Word pc=0;
 Buffer out;out.reserve(65540);
 decodeStream(file,f.branches[0],limits,[&](const Byte* p,size_t n){
  for(size_t i=0;i<n;i++){
   Byte b=p[i];out.push_back(b);++pc;
   bool branch=b==232||b==233||(previous==15&&(b&240)==128);
   if(branch&&range.bit(models[b==232?unsigned(previous)+2:b==233?1:0])){
    unsigned side=b==232?0:1;
    auto& data=extra[side];auto& pos=used[side];
    require(data.size()-pos>=4);
    Word address=0;
    for(int k=0;k<4;k++)address=(address<<8)|data[pos++];
    pc+=4;out.resize(out.size()+4);
    store32(out.data()+out.size()-4,address-pc);
   }
   previous=out.back();
   if(out.size()>=65536){output(out.data(),out.size());out.clear();}
  }
 });
 require(used[0]==extra[0].size()&&used[1]==extra[1].size()&&range.finished());
 if(!out.empty())output(out.data(),out.size());
}

inline void decodeFolder(std::istream& file,const Folder& f,const Limits& limits,const Sink& write,
                         const std::function<void()>& poll={}){
 Size left=f.raw;
 Crc crc;
 Sink output=[&](const Byte* p,size_t n){require(n<=left);left-=n;if(f.crc)crc.add(p,n);write(p,n);};
 Filter filter(f.filter,output);
 Sink decoded=[&](const Byte* p,size_t n){filter.push(p,n);};
 if(f.codec.id==Bcj2)decodeBcj2(file,f,limits,decoded,poll);
 else decodeStream(file,f,limits,decoded);
 filter.finish();require(left==0);verify(f.crc,crc);
}

class Parser{
 std::istream& source;
 Limits limits;
 std::function<void()> poll;
 Size dataEnd=0;
 void checkHeader(Size bytes)const{
  if(bytes>limits.header||bytes>SIZE_MAX)throw LimitExceeded("7Z 目录超过内存限制");
 }
 using Groups=std::vector<Folder>;
 Codec codec(Cursor& c){
  unsigned bits=c.one();support((bits&0xc0)==0);
  unsigned n=bits&15;require(n>0);support(n<=4);
  Codec result;
  while(n--)result.id=(result.id<<8)+c.one();
  if(bits&16)support(c.number()==(result.id==Bcj2?4u:1u)&&c.number()==1);
  else require(result.id!=Bcj2);
  if(bits&32){
   auto len=c.count(64);auto props=c.take(len);
   result.props.assign(props.p,props.p+len);
  }
  return result;
 }
 void folder(Cursor& c,Folder& f,const std::vector<Stream>& packs,size_t& next){
  size_t n=c.count(4);require(n!=0&&next<packs.size());
  static_cast<Stream&>(f)=packs[next++];
  std::array<Codec,4> coders;
  for(size_t i=0;i<n;i++)coders[i]=codec(c);
  if(coders[n-1].id==Bcj2){
   support(coders[n-1].props.empty()&&packs.size()-next>=3);
   f.codec.id=Bcj2;f.branches.resize(4);
   // 前 n-1 个单输入编码器的输出连接到 BCJ2 的四个输入之一。
   size_t first=n-1;
   std::array<size_t,4> mapping{4,4,4,4};
   for(size_t i=0;i<first;i++){
    auto in=c.number(),out=c.number();
    support(in>=first&&in<first+4&&out<first);
    require(mapping[out]==4&&f.branches[in-first].index==4);
    mapping[out]=size_t(in-first);f.branches[in-first].index=size_t(out);
   }
   for(size_t j=0;j<4;j++){
    auto in=c.number();require(in<first+4);
    size_t side=in<first?mapping[in]:size_t(in-first);
    require(side<4);
    Stream& s=f.branches[side];
    require(!s.assigned&&(in<first||s.index==4));
    auto index=s.index;s=packs[next-1+j];s.index=index;s.assigned=true;
    if(in<first)s.codec=std::move(coders[in]);
   }
   next+=3;f.packed=0;
   for(const auto& s:f.branches)f.packed+=s.packed;
   f.packedCrc.reset();return;
  }
  support(n<=2);
  f.codec=std::move(coders[0]);
  if(n==2){
   f.filter=std::move(coders[1]);
   auto in=c.number();auto out=c.number();
   require(in<2&&out<2&&in!=out);
   if(in==0)std::swap(f.codec,f.filter);
   if(f.filter.id==Delta)require(f.filter.props.size()==1);
   else{
    support(f.filter.id==X86||f.filter.id==Arm||f.filter.id==Thumb||f.filter.id==Arm64);
    require(f.filter.props.empty()||f.filter.props.size()==4);
   }
  }
 }
 void validate(const Stream& s){
  support(s.codec.id==Copy||s.codec.id==Lzma||s.codec.id==Lzma2);
  if(s.codec.id==Copy)require(s.codec.props.empty()&&s.raw==s.packed);
  checkDictionary(std::min(s.raw,dictionarySize(s.codec)),limits.dictionary);
 }
 void sizes(Cursor& c,Folder& f){
  if(f.branches.empty()){
   f.raw=c.number();if(f.filter.id)require(c.number()==f.raw);
   validate(f);return;
  }
  size_t count=0;
  for(auto& s:f.branches)if(s.index!=4)++count;
  Size raw[4]={};
  for(size_t i=0;i<count;i++)raw[i]=c.number();
  f.raw=c.number();Size rest=f.raw,budget=std::min<Size>(limits.dictionary,64ull<<20);
  for(size_t j=0;j<4;j++){
   auto& s=f.branches[j];require(s.assigned);
   s.raw=s.index==4?s.packed:raw[s.index];validate(s);
   if(j<3){require(s.raw<=rest);rest-=s.raw;}
   if(j==1||j==2)require(s.raw%4==0);
   if(j){checkDictionary(s.raw,budget);budget-=s.raw;}
  }
  require(!rest);
 }
 void substreams(Cursor& c,Groups& groups,bool present){
  unsigned id=present?c.one():0;
  bool counts=id==13;
  size_t total=0,digests=0;
  for(auto& f:groups){
   size_t n=counts?c.entries(limits.entries-total):1;
   require(n||f.raw==0);f.parts.resize(n);total+=n;
   if(n!=1||!f.crc)digests+=n;
  }
  if(counts)id=c.one();
  for(auto& f:groups){
   Size rest=f.raw;
   for(size_t i=0;i<f.parts.size();i++){
    bool last=i+1==f.parts.size();require(last||id==9);
    Size n=last?rest:c.number();require(n<=rest);rest-=n;f.parts[i].size=n;
   }
  }
  if(id==9)id=c.one();
  std::vector<Checksum> checks(digests);
  if(id==10){checks=c.sums(digests);id=c.one();}
  require(id==0);
  size_t i=0;
  for(auto& f:groups)for(auto& part:f.parts)
   part.crc=f.parts.size()==1&&f.crc?f.crc:checks[i++];
 }
 Groups streams(Cursor& c){
  unsigned id=c.one();
  if(!id)return {};
  require(id==6);
  Size pos=c.number();require(pos<=dataEnd-32);pos+=32;
  size_t n=c.entries(limits.entries);
  require(n>0&&c.one()==9&&n<=c.left);
  std::vector<Stream> packs(n);
  for(auto& f:packs){
   f.offset=pos;f.packed=c.number();require(f.packed<=dataEnd-pos);pos+=f.packed;
  }
  id=c.one();
  if(id==10){
   auto sums=c.sums(n);for(size_t i=0;i<n;i++)packs[i].packedCrc=sums[i];id=c.one();
  }
  require(id==0&&c.one()==7&&c.one()==11);
  size_t num=c.count(n);require(num>0);
  support(c.one()==0);
  Groups groups(num);size_t next=0;
  for(auto& f:groups){if(poll)poll();folder(c,f,packs,next);}
  require(next==n&&c.one()==12);
  for(auto& f:groups)sizes(c,f);
  n=num;
  id=c.one();
  if(id==10){
   auto sums=c.sums(n);for(size_t i=0;i<n;i++)groups[i].crc=sums[i];id=c.one();
  }
  require(id==0);id=c.one();
  substreams(c,groups,id==8);
  if(id==8)id=c.one();
  require(id==0);return groups;
 }
 void readNames(Cursor& c,std::vector<Item>& items){
  support(c.one()==0);
  std::set<std::u16string> paths;
  for(auto& item:items){
   if(poll)poll();
   auto& s=item.name;
   for(;;){
    auto lo=c.one();auto ch=char16_t(lo+(unsigned(c.one())<<8));
    if(!ch)break;
    require(s.size()<30000);
    s+=ch==u'\\'?u'/':ch;
   }
   // 只交给调用方相对路径，禁止绝对路径、父目录和同名成员。
   size_t begin=0;
   for(size_t i=0;i<=s.size();i++){
    if(i==s.size()||s[i]=='/'){
     require(i>begin&&!(i-begin==1&&s[begin]=='.')&&
             !(i-begin==2&&s[begin]=='.'&&s[begin+1]=='.'));
     begin=i+1;
    }else{
     require(s[i]>=32&&s[i]!=':');
     if(s[i]>=0xd800&&s[i]<=0xdfff){
      require(s[i]<0xdc00&&i+1<s.size());++i;
      require(s[i]>=0xdc00&&s[i]<=0xdfff);
     }
    }
   }
   require(paths.insert(s).second);
  }
 }
 void files(Cursor& c,Archive& a){
  size_t n=c.entries(limits.entries);
  a.files.resize(n);
  std::vector<bool> empty(n),regular;
  bool named=false;
  for(unsigned id=c.one();id;id=c.one()){
   Cursor prop=c.take(c.number());
   switch(id){
    case 14:
     empty=prop.flags(n);regular.assign(std::count(empty.begin(),empty.end(),true),false);break;
    case 15:regular=prop.flags(regular.size());break;
    case 16:{
     auto removed=prop.flags(regular.size());
     support(std::find(removed.begin(),removed.end(),true)==removed.end());break;
    }
    case 17:require(!named);readNames(prop,a.files);named=true;break;
    case 20:case 21:{
     auto defined=prop.flags(n,true);support(prop.one()==0);
     for(size_t i=0;i<n;i++)if(defined[i]){
      if(id==20)a.files[i].mtime=prop.wide();
      else{
       Word attr=prop.word();unsigned kind=(attr>>16)&0170000;
       require(!(attr&0x400)&&(!(attr&0x8000)||!kind||kind==0100000||kind==0040000));
      }
     }
     break;
    }
    case 18:case 19:case 24:case 25:continue;
    default:throw Unsupported("不支持的 7Z 文件属性");
   }
   require(!prop.left);
  }
  support(named||!n);
  size_t e=0,g=0,j=0;
  for(size_t i=0;i<n;i++){
   auto& item=a.files[i];
   if(empty[i]){item.directory=!regular[e++];continue;}
   while(g<a.folders.size()&&j==a.folders[g].parts.size()){++g;j=0;}
   require(g<a.folders.size());
   auto& f=a.folders[g];auto& part=f.parts[j];
   part.file=i;item.size=part.size;item.crc=part.crc;
   item.codec=f.codec.id;item.packed=j==0?f.packed:0;++j;
   require(item.size<=Size(INT64_MAX)-a.total);a.total+=item.size;
  }
  while(g<a.folders.size()&&j==a.folders[g].parts.size()){++g;j=0;}
  require(g==a.folders.size());
 }
public:
 Parser(std::istream& input,Limits budget,std::function<void()> check={}):source(input),limits(budget),poll(std::move(check)){}
 Archive read(){
  Archive a;a.limits=limits;
  source.seekg(0,std::ios::end);auto len=source.tellg();require(len>=32);
  Byte start[32];
  require(bool(source.seekg(0).read(reinterpret_cast<char*>(start),32)));
  constexpr Byte magic[]={55,122,188,175,39,28};
  support(std::memcmp(start,magic,6)==0&&start[6]==0);
  Cursor prefix{start+8,24};Crc crc;crc.add(start+12,20);verify(prefix.word(),crc);
  auto offset=prefix.wide();Size bytes=prefix.wide();
  require(offset<=Size(len)-32);dataEnd=offset+32;
  require(bytes<=Size(len)-dataEnd);
  checkHeader(bytes);
  if(!bytes){require(!offset&&prefix.word()==0);return a;}
  Buffer header(static_cast<size_t>(bytes));
  require(bool(source.seekg(std::streamoff(dataEnd)).read(reinterpret_cast<char*>(header.data()),std::streamsize(bytes))));
  crc={};crc.add(header.data(),header.size());verify(prefix.word(),crc);
  Cursor c{header.data(),header.size()};
  unsigned id=c.one();
  if(id==23){
   auto encoded=streams(c);
   require(!c.left&&encoded.size()==1&&encoded[0].parts.size()==1);
   auto& f=encoded.front();checkHeader(f.raw);
   dataEnd=f.offset;header.clear();header.reserve(size_t(f.raw));
   decodeFolder(source,f,limits,[&](const Byte* p,size_t n){
    if(poll)poll();
    header.insert(header.end(),p,p+n);
   },poll);
   if(f.parts[0].crc){Crc sum;sum.add(header.data(),header.size());verify(f.parts[0].crc,sum);}
   c={header.data(),header.size()};id=c.one();
  }
  require(id==1);id=c.one();
  if(id==2){
   while(c.one())c.take(c.number());
   id=c.one();
  }
  support(id!=3);
  if(id==4){a.folders=streams(c);id=c.one();}
  if(id==5){files(c,a);id=c.one();}else require(a.folders.empty());
  require(id==0&&!c.left);
  return a;
 }
};
inline Archive inspect(std::istream& source,Limits limits={},std::function<void()> poll={}){
 return Parser(source,limits,std::move(poll)).read();
}

// 每个固实块仅解码一次。write 收到的是单个文件的连续片段，校验通过后才可发布。
// 目录和零长度文件由上层按 files 创建。未选中的文件也要参与同一块的 CRC 计算。
using Writer=std::function<void(size_t,const Byte*,size_t)>;
using Producer=std::function<void(const Sink&)>;
using Pipeline=std::function<void(const Producer&,const Sink&)>;
inline bool wanted(const Folder& f,const std::vector<bool>& selected){
 return std::any_of(f.parts.begin(),f.parts.end(),[&](const Part& p){return selected[p.file];});
}
// 只在文件边界恰好重置字典时切开。跨段的过滤器或整组校验仍交给原来的串行路径。
inline std::vector<Folder> splitResets(std::istream& file,const Folder& f,unsigned workers,const std::function<void()>& poll){
 if(workers<2||f.codec.id!=Lzma2||f.filter.id||f.crc||f.packedCrc||f.parts.size()<2||
    !std::all_of(f.parts.begin(),f.parts.end(),[](const Part& p){return p.crc.has_value();}))return {};
 Input in(file,f.offset,f.packed);
 std::vector<Folder> result;
 struct Cut{Size raw=0,packed=0;size_t part=0;};
 Cut start,candidate;
 auto emit=[&](Cut end,bool more){
  Folder segment;segment.codec=f.codec;segment.raw=end.raw-start.raw;
  segment.offset=f.offset+start.packed;segment.packed=end.packed-start.packed+more;segment.beforeReset=more;
  segment.parts.assign(f.parts.begin()+start.part,f.parts.begin()+end.part);
  result.push_back(std::move(segment));
  start=end;candidate={};
 };
 // 没有独立片段的固实包尽早回到顺序解码，避免为找切点再读半个大包。
 const auto probe=std::clamp<Size>(4*dictionarySize(f.codec),32u<<20,256u<<20);
 bool found=false;
 Size raw=0,boundary=0;
 size_t part=0;
 for(;;){
  if(poll)poll();
  Size at=f.packed-in.remaining();
  unsigned control=in.take();
  if(!control)break;
  while(part<f.parts.size()&&boundary<raw)boundary+=f.parts[part++].size;
  // 文件大小通常不相等，取目标前后最近的可用重置点。剩余部分过于悬殊时不再分割。
  Size share=(f.raw-start.raw)/(workers-result.size());
  Size target=start.raw+share;
  auto distance=[&](Size n){return std::max(n,target)-std::min(n,target);};
  if(raw>target+share/4&&!candidate.raw)break;
  if(raw>start.raw&&raw==boundary&&raw<f.raw&&(control==1||control>=224)){
   found=true;
   if(distance(raw)<=share/4&&(!candidate.raw||distance(raw)<distance(candidate.raw)))
    candidate={raw,at,part};
  }
  if(!found&&raw>=probe)return {};
  if(candidate.raw&&raw>=target){
   emit(candidate,true);
   if(result.size()+1==workers)break;
  }
  unsigned n=in.big16()+1,packed=n;
  if(control>=128){
   n+=(control&31u)<<16;
   packed=in.big16()+1+(control>=192);
  }else require(control==1||control==2);
  require(n<=f.raw-raw);raw+=n;in.skip(packed);
 }
 if(candidate.raw)emit(candidate,true);
 if(result.empty())return {};
 emit({f.raw,f.packed,f.parts.size()},false);
 return result;
}
inline void extractFolder(std::istream& source,const Archive& archive,const Folder& f,
                          const std::vector<bool>& selected,const Writer& write,
                          const std::function<void()>& poll,const Pipeline& pipe={}){
 const bool sharedCrc=f.parts.size()==1&&f.crc&&f.parts[0].crc==f.crc;
 size_t index=0;Size offset=0;Crc fileCrc;
 auto finish=[&]{
  while(index<f.parts.size()&&offset==f.parts[index].size){
   if(!sharedCrc)verify(f.parts[index].crc,fileCrc);
   ++index;offset=0;fileCrc={};
  }
 };
 Sink consume=[&](const Byte* data,size_t n){
  if(poll)poll();
  while(n){
   finish();require(index<f.parts.size());
   auto& part=f.parts[index];
   size_t count=size_t(std::min<Size>(n,part.size-offset));
   if(part.crc&&!sharedCrc)fileCrc.add(data,count);
   if(selected[part.file])write(part.file,data,count);
   offset+=count;data+=count;n-=count;
  }
 };
 if(pipe&&f.raw>=(4u<<20)){
  pipe([&](const Sink& send){decodeFolder(source,f,archive.limits,send,poll);},consume);
 }else decodeFolder(source,f,archive.limits,consume,poll);
 finish();require(index==f.parts.size());
}
inline void extract(std::istream& source,const Archive& archive,const std::vector<bool>& selected,
                    const Writer& write,const std::function<void()>& poll={},const Pipeline& pipe={}){
 require(selected.size()==archive.files.size());
 for(const auto& f:archive.folders){
  if(poll)poll();
  if(wanted(f,selected))extractFolder(source,archive,f,selected,write,poll,pipe);
 }
}
} // namespace fengzip::seven
