#pragma once
#include "rar_lz.hpp"
#include <utility>

namespace fengzip::rar {
struct Locked:std::runtime_error{Locked():runtime_error("请先输入 RAR 密码。"){}};
struct Encryption{
 bool enabled=false,modern=false,mac=false,verify=false,salted=true;
 unsigned power=0,old=0;
 std::array<Byte,16> salt{},iv{};
 std::array<Byte,12> check{};
};
using Open=std::function<Cipher(const Encryption&)>;
struct Slice{size_t volume;Size offset,packed;Word crc;bool partial,hasCrc;std::optional<Digest> hash;};
struct Item{
 size_t volume=0;
 std::vector<Slice> parts;
 Encryption crypt;
 std::string name;
 std::u16string unicode;
 Size offset=0,packed=0,size=0,mtime=0;
 Word crc=0,dos=0;
 bool hasCrc=true;
 std::optional<Digest> hash;
 unsigned method=0,version=0;
 size_t dictionary=0;
 bool legacyEncoding=false,directory=false,solid=false,wide=false;
};
struct Archive{
 bool early=false,five=false,more=false,continuing=false,headerEncrypted=false;
 size_t volumes=0;
 Size budget=32ull<<20;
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
inline Encryption encryption(Cursor c,bool header){
 Encryption e;e.enabled=e.modern=true;
 support(c.vint()==0);
 auto flags=c.vint();support(flags<=(header?1u:3u));
 e.verify=flags&1;e.mac=flags&2;
 e.power=c.byte();support(e.power<=20);
 std::memcpy(e.salt.data(),c.take(16).p,16);
 if(!header)std::memcpy(e.iv.data(),c.take(16).p,16);
 if(e.verify)std::memcpy(e.check.data(),c.take(12).p,12);
 require(!c.left);
 return e;
}
inline void modernFile(Cursor c,Cursor extras,Item& f){
 Size flags=c.vint();support(!(flags&~Size(7)));
 f.directory=flags&1;f.size=c.vint();
 auto attr=c.vint();
 if(flags&2)f.mtime=unixTime(c.le());
 f.hasCrc=flags&4;
 if(f.hasCrc)f.crc=c.le();
 Size info=c.vint(),host=c.vint();
 support(host<=1);attrs(attr,host==1,f.directory);
 f.method=unsigned((info>>7)&7);f.solid=info&64;
 auto version=info&63;
 support(version<=1&&f.method<=5);
 f.wide=version==1&&!(info&(1u<<20));
 auto power=(info>>10)&31;
 if(f.method){
  support(power<=(version?19u:15u));
  Size dict=(128ull<<10)<<power;
  if(version==1)dict+=dict*((info>>15)&31)/32;
  support(dict<=(64ull<<30)&&dict<=SIZE_MAX);f.dictionary=size_t(dict);
 }
 f.name=c.text(c.vint());
 require(!c.left);
 while(extras.left){
  auto field=extras.take(extras.vint());
  auto type=field.vint();
  require(type!=5); // 文件重定向、硬链接、符号链接。
  if(type==1){require(!f.crypt.enabled);f.crypt=encryption(field,false);continue;}
  if(type==2){
   support(field.vint()==0);require(!f.hash&&field.left==32);
   std::memcpy(f.hash.emplace().data(),field.p,32);
  }else if(type==3){
   auto times=field.vint();
   if(times&2){
    if(times&1)f.mtime=unixTime(field.le());
    else{f.mtime=field.le();f.mtime|=Size(field.le())<<32;}
   }
  }else support(type==6); // 只接受已知的附加记录。
 }
}
inline void legacyFile(Cursor c,Word flags,Item& f){
 support(!(flags&0x800));
 f.directory=(flags&0xe0)==0xe0;f.solid=flags&16;
 f.size=c.le();
 unsigned host=c.byte();
 f.crc=c.le();f.dos=c.le();
 auto version=c.byte();f.version=version;f.method=c.byte()-0x30;
 support(f.method<=5&&(!f.method||version==15||version==20||version==26||(version>=29&&version<=36)));
 auto n=c.le(2);auto attr=c.le();
 support(host<=3);attrs(attr,host==3,f.directory);
 if(flags&0x100){f.packed|=Size(c.le())<<32;f.size|=Size(c.le())<<32;}
 f.name=c.text(n);
 if(flags&4){
  support(version==15||version==20||version==26||(version>=29&&version<=36));
  if(version<29)f.crypt.old=version==15?15:20;
  f.crypt.enabled=true;f.crypt.salted=flags&0x400;
  if(f.crypt.salted)std::memcpy(f.crypt.salt.data(),c.take(8).p,8);
 }
 if(flags&0x200)legacyName(f);
 else f.legacyEncoding=true;
 if(f.method)f.dictionary=size_t(65536)<<((flags>>5)&7);
}
inline void appendMember(Archive& a,Item f,bool before,bool after,bool& first){
 require(f.name.find('\0')==std::string::npos);
 if(f.directory)require(!f.size&&!f.packed&&!before&&!after);
 require(before==a.continuing&&(!before||first));
 first=false;
 // 文件最终校验不能省略。分卷中间块可只带压缩数据的校验值。
 support(f.directory||after||f.hasCrc||f.hash||a.early);
 Slice slice{a.volumes,f.offset,f.packed,f.crc,after,f.hasCrc,f.hash};
 if(before){
  auto& old=a.files.back();
  require(old.name==f.name&&old.unicode==f.unicode&&old.size==f.size&&
          old.method==f.method&&old.version==f.version&&old.dictionary==f.dictionary&&old.wide==f.wide&&
          old.crypt.enabled==f.crypt.enabled&&old.crypt.salt==f.crypt.salt);
  require(f.packed<=UINT64_MAX-old.packed);
  old.parts.push_back(slice);old.packed+=f.packed;old.crc=f.crc;old.hasCrc=f.hasCrc;old.hash=f.hash;
 }else{
  require(f.size<=UINT64_MAX-a.total);a.total+=f.size;
  support(a.files.size()<250000);
  f.volume=a.volumes;
  if(after)f.parts.push_back(slice);
  a.files.push_back(std::move(f));
 }
 a.continuing=after;
 const auto& entry=a.files.back();
 if(!after){
  bool padded=entry.crypt.enabled&&entry.crypt.old!=13&&entry.crypt.old!=15;
  if(padded)require(entry.packed%16==0);
  if(!entry.method)require(entry.packed>=entry.size&&entry.packed-entry.size<=(padded?15u:0u));
 }
}
// RAR 1.3/1.4 使用独立的 DOS 头和逐文件 16 位滚动校验。
inline void readEarly(Archive& a,std::istream& in,Size bytes,const Byte* sig,const Poll& poll){
 bool split=sig[6]&1,first=true;
 require(!a.volumes||(a.early&&split));
 a.early=true;
 Size pos=sig[4]+256u*sig[5];
 require(pos>=7&&pos<=bytes);
 bool solid=(sig[6]&8)&&a.total;
 while(pos<bytes){
  if(poll)poll();
  Byte head[21];
  require(bytes-pos>=sizeof(head)&&bool(in.seekg(std::streamoff(pos)))&&
          bool(in.read(reinterpret_cast<char*>(head),sizeof(head))));
  Cursor c{head,sizeof(head)};
  Item f;f.version=13;f.legacyEncoding=true;f.hasCrc=false;
  f.packed=c.le();f.size=c.le();f.crc=c.le(2);
  unsigned n=c.le(2);f.dos=c.le();f.directory=c.byte()&16;
  unsigned flags=c.byte();
  require(split||!(flags&3));
  if(flags&4){f.crypt.enabled=true;f.crypt.old=13;}
  unsigned codec=c.byte(),name=c.byte();f.method=c.byte();
  support(f.method<=5&&(!f.method||codec==2));
  require(name&&n>=sizeof(head)+name&&n<=bytes-pos&&f.packed<=bytes-pos-n);
  support(n<=a.budget&&a.files.size()<250000);a.budget-=n;
  f.name.resize(name);
  require(bool(in.read(f.name.data(),name))&&f.name.find('\0')==std::string::npos);
  if(!f.directory&&f.method){f.dictionary=65536;f.solid=solid;solid=sig[6]&8;}
  f.offset=pos+n;pos=f.offset+f.packed;
  bool after=flags&2;
  require(!after||(pos==bytes&&f.packed));
  appendMember(a,std::move(f),flags&1,after,first);
 }
 require(!a.volumes||!first);
 a.more=a.continuing;++a.volumes;
}
// 每卷单独校验目录和卷号，跨卷条目只累计数据区间，不在硬盘上拼临时包。
inline void appendVolume(Archive& a,std::istream& in,Size bytes,const Poll& poll,const Open& open){
 const size_t volume=a.volumes;
 require(!volume||a.more);
 support(volume<10000);
 Byte sig[8];
 require(bytes>=7&&bool(in.read(reinterpret_cast<char*>(sig),7)));
 if(!std::memcmp(sig,"RE~^",4))return readEarly(a,in,bytes,sig,poll);
 require(!a.early&&bytes>=8&&bool(in.read(reinterpret_cast<char*>(sig+7),1)));
 require(!std::memcmp(sig,"Rar!\x1a\x07",6));
 support(sig[6]==0||(sig[6]==1&&sig[7]==0));
 if(volume)require(a.five==(sig[6]==1));
 a.five=sig[6]==1;
 Size pos=a.five?8:7;
 bool main=false,ended=false,more=false,split=false,first=true,solid15=false;
 Encryption headers;
 while(pos<bytes){
  if(poll)poll();
  if(ended){
   // 等长分卷的尾部可能有零填充。
   require(split&&bytes-pos<=65536);
   while(pos++<bytes)require(in.get()==0);
   break;
  }
  require(bool(in.seekg(std::streamoff(pos))));
  auto read=[&](Byte* p,size_t n){
   require(n<=bytes-pos&&bool(in.read(reinterpret_cast<char*>(p),n)));pos+=n;
  };
  Cipher cipher;
  if(headers.enabled){
   if(!open)throw Locked();
   if(a.five)read(headers.iv.data(),16);
   else read(headers.salt.data(),8);
   cipher=open(headers);
  }
  Buffer head(headers.enabled?16:7);
  read(head.data(),head.size());
  if(cipher.decrypt)cipher.decrypt(head.data(),head.size());
  Cursor prefix{head.data(),7};
  auto stored=prefix.le(a.five?4:2);
  size_t skip;
  Size size;
  if(a.five){
   auto body=prefix.vint();skip=7-prefix.left;
   size=skip+body;require(body>=2&&size<=(2u<<20));
  }else{prefix.take(3);size=prefix.le(2);skip=2;}
  require(size>=7);support(size<=a.budget);a.budget-=size;
  size_t used=head.size();
  head.resize(headers.enabled?size_t((size+15)&~Size(15)):size_t(size));
  read(head.data()+used,head.size()-used);
  if(cipher.decrypt&&head.size()>used)cipher.decrypt(head.data()+used,head.size()-used);
  head.resize(size_t(size));
  seven::Crc sum;
  unsigned crcSize=a.five?4:2;
  size_t checked=head.size();
  // RAR 2.x 内嵌注释拥有独立头校验值。
  if(!a.five&&(head[2]==0x75||(head[2]==0x73&&(head[3]&2))))checked=13;
  if(!a.five&&head[2]==0x74&&(head[3]&8)){
   require(size>=32);checked=32+(head[4]&1?8:0)+head[26]+256u*head[27];
  }
  require(checked<=size);
  sum.add(head.data()+crcSize,checked-crcSize);
  require(stored==(a.five?sum.get():(sum.get()&65535)));
  Cursor c{head.data()+skip,head.size()-skip};
  Item f;bool add=false,before=false,after=false;
  if(a.five){
   Size type=c.vint(),flags=c.vint();
   auto extra=flags&1?c.vint():0;
   if(flags&2)f.packed=c.vint();
   require(extra<=c.left);
   auto fields=c.take(c.left-extra);
   if(type==1){
    require(!main&&!f.packed);
    auto options=fields.vint();split=options&1;
    require(!(options&2)||split);
    require((options&2?fields.vint():0)==volume);
    main=true;
   }else if(type==2){
    require(main);modernFile(fields,c,f);add=true;
    before=flags&8;after=flags&16;
   }else if(type==3){
    require(main);
    Size options=fields.vint();fields.vint();fields.vint();
    if(options&2)fields.le();
    if(options&4)fields.le();
    fields.vint();fields.vint();
    auto name=fields.text(fields.vint());
    support(name=="QO"||name=="RR"||name=="CMT");
   }else if(type==4){
    require(!main&&!headers.enabled&&!f.packed);
    headers=encryption(fields,true);a.headerEncrypted=true;
    if(!open)throw Locked();
   }else if(type==5){
    require(main&&!f.packed);auto options=fields.vint();support(options<=1);
    more=options&1;ended=true;
   }else throw Unsupported();
  }else{
   auto type=c.byte(),flags=c.le(2);
   c.take(2);
   if(flags&0x8000)f.packed=c.le();
   if(type==0x73){
    require(!main&&c.left>=6);
    split=flags&1;solid15=flags&8;
    if(volume)require(!(flags&0x100));
    if(flags&0x80){
     headers.enabled=true;a.headerEncrypted=true;
     if(!open)throw Locked();
    }
    main=true;
   }else if(type==0x74){
    require(main&&(flags&0x8000));legacyFile(c,flags,f);add=true;
    before=flags&1;after=flags&2;
    if(f.version==15&&f.method&&!f.directory)f.solid=solid15&&a.total!=0;
   }else if(type>=0x75&&type<=0x79){
    // 早期注释、附属属性、恢复记录和签名不生成文件，按校验过的长度跳过。
    require(main&&size>=13);
   }else if(type==0x7a){
    require(main&&(flags&0x8000));c.take(15);auto n=c.le(2);c.take(4);
    auto name=c.text(n);support(name=="CMT"||name=="RR"||name=="QO");
   }else if(type==0x7b){
    require(main);more=flags&1;ended=true;
    if(flags&2)c.le();
    if(flags&8)require(c.le(2)==volume);
   }else throw Unsupported();
  }
  require(f.packed<=bytes-pos);
  f.offset=pos;pos+=f.packed;
  if(!add)continue;
  require(split||(!before&&!after));
  appendMember(a,std::move(f),before,after,first);
 }
 require(main&&(!a.five||ended)&&(!volume||split));
 if(!ended&&split)more=a.continuing;
 require((!more||split)&&(!a.continuing||more)&&(!a.continuing||!first));
 a.more=more;++a.volumes;
}
inline Archive inspect(std::istream& in,Size bytes,const Poll& poll={}){
 Archive a;appendVolume(a,in,bytes,poll,{});support(!a.more);return a;
}
using Writer=std::function<void(size_t,const Byte*,size_t)>;
inline void extract(std::istream& in,const Archive& a,const std::vector<bool>& selected,
                    const Writer& write,const Poll& poll={},const Open& open={},
                    const std::function<std::istream&(size_t)>& selectVolume={},const Poll& beforeGrow={}){
 require(!a.more&&!a.continuing);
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
 History history;history.window.beforeGrow=beforeGrow;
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
   // 3.x 的过滤器可以缩短输出，文件长度不一定能覆盖 LZ 的回溯距离。
   history.reset(f.version>=29?dictionary:size_t(std::min<Size>(bytes,dictionary)));
  }else support(f.method&&dictionary==f.dictionary);
  Sink out;
  if(selected[i])out=[&](const Byte* p,size_t n){write(i,p,n);};
  Cipher cipher;
  if(f.crypt.enabled){
   if(!open)throw Locked();
   cipher=open(f.crypt);
  }
  size_t part=0;Size consumed=0;
  seven::Crc piece;
  std::optional<Blake2sp> packedHash;
  std::istream* current=nullptr;
  // 跨卷的压缩流和 CBC 链均连续，只有输入文件句柄在卷边界切换。
  Input source([&](Byte* dst,size_t count){
   Byte* begin=dst;size_t bytes=count;
   while(count){
    Slice slice{f.volume,f.offset,f.packed,f.crc,false,f.hasCrc,f.hash};
    if(!f.parts.empty()){require(part<f.parts.size());slice=f.parts[part];}
    if(!consumed){
     if(poll)poll();
     if(slice.partial&&slice.hash)packedHash.emplace();
     require(!slice.volume||selectVolume);
     current=selectVolume?&selectVolume(slice.volume):&in;
     require(bool(current->seekg(std::streamoff(slice.offset))));
    }
    size_t n=size_t(std::min<Size>(count,slice.packed-consumed));
    require(n&&bool(current->read(reinterpret_cast<char*>(dst),n)));
    if(slice.partial&&slice.hasCrc)piece.add(dst,n);
    if(packedHash)packedHash->add(dst,n);
    dst+=n;count-=n;consumed+=n;
    if(consumed==slice.packed){
     if(slice.partial&&slice.hasCrc&&(a.five||slice.crc!=0xffffffffu))require(piece.get()==slice.crc);
     if(packedHash){require(packedHash->finish()==*slice.hash);packedHash.reset();}
     consumed=0;++part;piece={};
    }
   }
   if(cipher.decrypt)cipher.decrypt(begin,bytes);
  },f.packed,poll);
  Decoder decode(history,f.size,std::move(out),poll);
  decode.run(source,!f.method,a.five,f.wide,f.version,f.crc,cipher,f.hasCrc,f.hash);
 }
}
} // namespace fengzip::rar
