#pragma once
// 仅用于用已知密码读取早期归档。格式参数见 bitplane/rar-research
// RAR13_FORMAT_SPECIFICATION §7 与 RAR15_40_FORMAT_SPECIFICATION §14。
namespace rarCrypto {
struct OldCipher{
 using Half=uint16_t;
 unsigned version;
 Byte stream[3]{};
 Half state[4]{};
 Word keys[4]{0xd3a3b879,0x3f6d12f7,0x7515a235,0xa4e7f123};
 Byte box[256]{
   215,19,149,35,73,197,192,205,249,28,16,119,48,221,2,42,
   232,1,177,233,14,88,219,25,223,195,244,90,87,239,153,137,
   255,199,147,70,92,66,246,13,216,40,62,29,217,230,86,6,
   71,24,171,196,101,113,218,123,93,91,163,178,202,67,44,235,
   107,250,75,234,49,167,125,211,83,114,157,144,32,193,143,36,
   158,124,247,187,89,214,141,47,121,228,61,130,213,194,174,251,
   97,110,54,229,115,57,152,94,105,243,212,55,209,245,63,11,
   164,200,31,156,81,176,227,21,76,99,139,188,127,17,248,51,
   207,120,189,210,8,226,41,72,183,203,135,165,166,60,98,7,
   122,38,155,170,69,172,252,238,39,134,59,128,236,27,240,80,
   131,3,85,206,145,79,154,142,159,220,201,133,74,64,20,129,
   224,185,138,103,173,182,43,34,254,82,198,151,231,180,58,10,
   118,26,102,12,50,132,22,191,136,111,162,179,45,4,148,108,
   161,56,78,126,242,222,15,175,146,23,33,241,181,190,77,225,
   0,46,169,186,68,95,237,65,53,208,253,168,9,18,100,52,
   116,184,160,96,109,37,30,106,140,104,150,5,204,117,112,84,
 };
 static Word crc(Byte i){
  static const auto table=[]{
   std::array<Word,256> values{};
   for(unsigned j=0;j<256;++j){
    fengzip::seven::Crc c;c.value=j;
    Byte zero=0;c.add(&zero,1);values[j]=c.value;
   }
   return values;
  }();
  return table[i];
 }
 Word substitute(Word x)const{
  Word out=0;
  for(unsigned j=0;j<32;j+=8)out|=Word(box[Byte(x>>j)])<<j;
  return out;
 }
 void block(Byte* data,bool setup){
  // 格式按小端存放，Windows 目标均为小端。每轮用原密文更新下一块状态。
  Word v[4],next[4]{};
  std::memcpy(v,data,16);
  for(unsigned i=0;i<4;++i)v[i]^=keys[i];
  for(unsigned i=0;i<32;++i){
   auto key=keys[(setup?i:31-i)%4];
   auto x=v[2],y=v[3];
   v[2]=v[0]^substitute((x+((y<<11)|(y>>21)))^key);
   v[3]=v[1]^substitute((y^((x<<17)|(x>>15)))+key);
   v[0]=x;v[1]=y;
  }
  for(unsigned i=0;i<4;++i)next[i]=keys[i]^v[i^2];
  if(setup)std::memcpy(data,next,16);
  for(unsigned j=0;j<16;++j)keys[j%4]^=crc(data[j]);
  if(!setup)std::memcpy(data,next,16);
  SecureZeroMemory(v,sizeof(v));SecureZeroMemory(next,sizeof(next));
 }
 void init(const S& password){
  SecretBytes<256> bytes;
  BOOL replaced=FALSE;
  UINT encoding=decodeIO::channel?panZipLocale::resolve(CP_OEMCP):GetOEMCP();
  int len=WideCharToMultiByte(encoding,0,password.data(),int(password.size()),
         reinterpret_cast<char*>(bytes.data),255,nullptr,encoding==CP_UTF8?nullptr:&replaced);
  check(len>0&&!replaced,L"旧版 RAR 密码超长或含当前系统无法表示的字符。");
  auto p=bytes.data;
  if(version==20){
   for(unsigned step=0;step<256;++step){
    if(!(step%32))checkpoint();
    for(int j=0;j<len;j+=2){
     Byte start=Byte(crc(Byte(p[j]-step))),end=Byte(crc(Byte(p[j+1]+step)));
     for(unsigned k=1;start!=end;++k,++start)std::swap(box[start],box[Byte(start+j+k)]);
    }
   }
   for(int i=0;i<len;i+=16)block(p+i,true);
   return;
  }
  if(version==15){
   fengzip::seven::Crc sum;sum.add(p,len);
   state[0]=Half(sum.value);state[1]=Half(sum.value>>16);
   for(int i=0;i<len;++i){
    auto c=crc(p[i]);
    state[2]^=Half(p[i]^c);state[3]+=Half(p[i]+(c>>16));
   }
  }else{
   require(version==13);
   for(int i=0;i<len;++i){
    stream[0]+=p[i];stream[1]^=p[i];stream[2]+=p[i];
    stream[2]=Byte((stream[2]<<1)|(stream[2]>>7));
   }
  }
 }
 explicit OldCipher(unsigned v):version(v){}
 ~OldCipher(){SecureZeroMemory(this,sizeof(*this));}
 void decrypt(Byte* data,size_t n){
  if(version==20){
   require(n%16==0);
   for(size_t i=0;i<n;i+=16)block(data+i,false);
  }else if(version==15){
   auto rotate=[](Half x){return Half((x>>1)|(x<<15));};
   for(size_t i=0;i<n;++i){
    state[0]+=0x1234;
    auto c=crc(Byte(state[0]>>1));
    state[1]^=Half(c);state[2]-=Half(c>>16);
    state[3]=rotate(rotate(state[3])^state[1]);
    state[0]^=state[2]^state[3];data[i]^=Byte(state[0]>>8);
   }
  }else{
   for(size_t i=0;i<n;++i){stream[1]+=stream[2];stream[0]+=stream[1];data[i]-=stream[0];}
  }
 }
};
} // namespace rarCrypto
