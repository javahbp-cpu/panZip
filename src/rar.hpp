#pragma once
#include "rar_lz.hpp"
#include <utility>

namespace fengzip::rar {
struct Item{
 std::string name;
 std::u16string unicode;
 Size offset=0,packed=0,size=0,mtime=0;
 Word crc=0,dos=0;
 unsigned method=0;
 size_t dictionary=0;
 bool legacyEncoding=false,directory=false,solid=false,wide=false;
};
struct Archive{
 bool five=false;
 Size total=0;
 std::vector<Item> files;
};
struct Cursor{
 const Byte* p;
 size_t left;
 Cursor take(Size n){
  require(n<=left);auto q=p;p+=size_t(n);left-=size_t(n);return {q,size_t(n)};
 }
 unsigned byte(){return *take(1).p;}
 Word le(unsigned n=4){
  Word v=0;
  for(unsigned i=0;i<n;++i)v|=Word(byte())<<(8*i);
  return v;
 }
 Size vint(){
  Size v=0;
  for(unsigned i=0;i<64;i+=7){
   unsigned b=byte();require(i<63||b<2);
   v|=Size(b&127)<<i;
   if(b<128)return v;
  }
  throw Invalid();
 }
 std::string text(Size n){
  require(n&&n<=65535);
  return std::string(reinterpret_cast<const char*>(take(n).p),size_t(n));
 }
};
inline Size unixTime(Word t){return (Size(t)+11644473600ull)*10000000;}
// RAR 4 的 Unicode 文件名在旧编码名称之后，用两位操作码压缩 UTF-16。
inline void legacyName(Item& file){
 auto& s=file.name;
 auto split=s.find('\0');
 if(split==std::string::npos)return;
 Cursor data{reinterpret_cast<const Byte*>(s.data())+split+1,s.size()-split-1};
 unsigned high=data.byte()<<8;
 auto& out=file.unicode;
 while(data.left){
  unsigned flags=data.byte();
  for(int k=6;k>=0&&data.left;k-=2){
   auto op=(flags>>k)&3;
   if(op==0)out+=char16_t(data.byte());
   else if(op==1)out+=char16_t(high+data.byte());
   else if(op==2)out+=char16_t(data.le(2));
   else{
    unsigned run=data.byte(),correction=run&128?data.byte():0;
    unsigned n=(run&127)+2;
    require(out.size()+n<=split);
    while(n--){
     auto b=Byte(Byte(s[out.size()])+correction);
     out+=char16_t((run&128?high:0)+b);
    }
   }
   require(out.size()<=30000);
  }
 }
 require(!out.empty());s.resize(split);
}
inline void attrs(Size a,bool unixHost,bool dir){
 if(unixHost){
  auto type=a&0170000;
  require(!type||type==(dir?0040000:0100000));
 }else require(!(a&0x400)); // 不提取重解析点。
}
inline void modernFile(Cursor c,Cursor extras,Item& f){
 Size flags=c.vint();support(!(flags&~Size(7)));
 f.directory=flags&1;f.size=c.vint();
 auto attr=c.vint();
 if(flags&2)f.mtime=unixTime(c.le());
 if(flags&4)f.crc=c.le();else support(f.directory);
 Size info=c.vint(),host=c.vint();
 support(host<=1);attrs(attr,host==1,f.directory);
 f.method=unsigned((info>>7)&7);f.solid=info&64;
 auto version=info&63;
 support(version<=1&&f.method<=5);
 f.wide=version==1&&!(info&(1u<<20));
 auto power=(info>>10)&31;
 if(f.method){
  support(power<=10);
  Size dict=(128ull<<10)<<power;
  if(version==1)dict+=dict*((info>>15)&31)/32;
  support(dict<=128ull<<20);f.dictionary=size_t(dict);
 }
 f.name=c.text(c.vint());
 require(!c.left);
 while(extras.left){
  auto field=extras.take(extras.vint());
  auto type=field.vint();
  require(type!=5); // 文件重定向、硬链接、符号链接。
  if(type==1)throw Unsupported("暂不支持加密 RAR。");
  if(type==3){
   auto times=field.vint();
   if(times&2){
    if(times&1)f.mtime=unixTime(field.le());
    else{f.mtime=field.le();f.mtime|=Size(field.le())<<32;}
   }
  }else support(type==6); // 只接受已知的附加记录。
 }
}
inline void legacyFile(Cursor c,Word flags,Item& f){
 if(flags&3)throw Unsupported("暂不支持分卷 RAR。");
 if(flags&4)throw Unsupported("暂不支持加密 RAR。");
 support(!(flags&(8|0x400|0x800)));
 f.directory=(flags&0xe0)==0xe0;f.solid=flags&16;
 f.size=c.le();
 unsigned host=c.byte();
 f.crc=c.le();f.dos=c.le();
 auto version=c.byte();f.method=c.byte()-0x30;
 support(f.method<=5&&(!f.method||(version>=29&&version<=36)));
 auto n=c.le(2);auto attr=c.le();
 support(host<=3);attrs(attr,host==3,f.directory);
 if(flags&0x100){f.packed|=Size(c.le())<<32;f.size|=Size(c.le())<<32;}
 f.name=c.text(n);
 if(flags&0x200)legacyName(f);
 else f.legacyEncoding=true;
 if(f.method)f.dictionary=size_t(65536)<<((flags>>5)&7);
}
inline Archive inspect(std::istream& in,Size bytes,const Poll& poll={}){
 Archive a;
 Byte sig[8];
 support(bytes>=8&&bool(in.read(reinterpret_cast<char*>(sig),8)));
 support(!std::memcmp(sig,"Rar!\x1a\x07",6));
 support(sig[6]==0||(sig[6]==1&&sig[7]==0));
 a.five=sig[6]==1;
 Size pos=a.five?8:7,budget=32ull<<20;
 bool main=false,ended=false;
 while(pos<bytes){
  if(poll)poll();
  require(!ended&&bytes-pos>=7);
  Buffer head(7);
  require(bool(in.seekg(std::streamoff(pos)).read(reinterpret_cast<char*>(head.data()),7)));
  Cursor prefix{head.data(),head.size()};
  auto stored=prefix.le(a.five?4:2);
  size_t skip=0;
  Size size;
  if(a.five){
   auto body=prefix.vint();skip=7-prefix.left;
   size=skip+body;require(body>=2&&size<=(2u<<20));
  }else{prefix.take(3);size=prefix.le(2);skip=2;}
  require(size>=7&&size<=bytes-pos);support(size<=budget);budget-=size;
  head.resize(size_t(size));
  require(bool(in.read(reinterpret_cast<char*>(head.data()+7),size-7)));
  seven::Crc sum;
  unsigned crcSize=a.five?4:2;
  sum.add(head.data()+crcSize,head.size()-crcSize);
  require(stored==(a.five?sum.get():(sum.get()&65535)));
  pos+=size;
  Cursor c{head.data()+skip,head.size()-skip};
  Item f;bool add=false;
  if(a.five){
   Size type=c.vint(),flags=c.vint();
   if(flags&(8|16))throw Unsupported("暂不支持分卷 RAR。");
   if(type==4)throw Unsupported("暂不支持加密 RAR。");
   auto extra=flags&1?c.vint():0;
   if(flags&2)f.packed=c.vint();
   require(extra<=c.left);
   auto fields=c.take(c.left-extra);
   if(type==1){
    require(!main&&!f.packed);if(fields.vint()&3)throw Unsupported("暂不支持分卷 RAR。");
    main=true;
   }else if(type==2){
    require(main);modernFile(fields,c,f);add=true;
   }else if(type==3){
    // 快速打开索引和恢复记录不属于用户文件，目录仍按原始文件头解析。
    require(main);
    Size options=fields.vint();fields.vint();fields.vint();
    if(options&2)fields.le();
    if(options&4)fields.le();
    fields.vint();fields.vint();
    auto name=fields.text(fields.vint());
    support(name=="QO"||name=="RR");
   }else if(type==5){
    require(main&&!f.packed);support(!fields.vint());ended=true;
   }else throw Unsupported();
  }else{
   auto type=c.byte(),flags=c.le(2);
   c.take(2); // HEAD_SIZE 已用于限制本次读取。
   if(flags&0x8000)f.packed=c.le();
   if(type==0x73){
    require(!main&&c.left>=6);
    if(flags&1)throw Unsupported("暂不支持分卷 RAR。");
    if(flags&0x80)throw Unsupported("暂不支持加密 RAR。");
    main=true;
   }else if(type==0x74){
    require(main&&(flags&0x8000));legacyFile(c,flags,f);add=true;
   }else if(type==0x7b){
    require(main);support(!(flags&1));ended=true;
   }else throw Unsupported();
  }
  require(f.packed<=bytes-pos);
  f.offset=pos;pos+=f.packed;
  if(!add)continue;
  require(f.name.find('\0')==std::string::npos);
  if(f.directory)require(!f.size&&!f.packed);
  if(!f.method)require(f.packed==f.size);
  require(f.size<=UINT64_MAX-a.total);a.total+=f.size;
  support(a.files.size()<250000);
  a.files.push_back(std::move(f));
 }
 require(main&&(!a.five||ended));
 return a;
}
using Writer=std::function<void(size_t,const Byte*,size_t)>;
inline void extract(std::istream& in,const Archive& a,const std::vector<bool>& selected,
                    const Writer& write,const Poll& poll={}){
 require(selected.size()==a.files.size());
 // 固实包只回溯到所选文件依赖的第一个字典，跳过未选中的独立组。
 auto needed=selected;
 bool chain=false;
 for(size_t i=a.files.size();i-->0;){
  auto& f=a.files[i];
  if(f.directory)continue;
  needed[i]=needed[i]||chain;
  chain=needed[i]&&f.solid;
 }
 require(!chain);
 History history;
 size_t dictionary=0;
 for(size_t i=0;i<a.files.size();++i){
  const auto& f=a.files[i];
  if(!needed[i]||f.directory)continue;
  if(poll)poll();
  if(!f.solid){
   // 小文件不必分配完整字典。固实组则保留到最后一个所选文件所需的历史。
   dictionary=f.dictionary;
   Size bytes=f.size;
   for(size_t j=i+1;j<a.files.size()&&bytes<dictionary;++j){
    const auto& next=a.files[j];
    if(next.directory)continue;
    if(!needed[j]||!next.solid)break;
    bytes+=next.size;
   }
   history.reset(size_t(std::min<Size>(bytes,dictionary)));
  }else support(f.method&&dictionary==f.dictionary);
  Sink out;
  if(selected[i])out=[&](const Byte* p,size_t n){write(i,p,n);};
  Input source(in,f.offset,f.packed,poll);
  Decoder decode(history,f.size,std::move(out),poll);
  decode.run(source,!f.method,a.five,f.wide,f.crc);
 }
}
} // namespace fengzip::rar
