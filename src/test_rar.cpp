// 独立校验入口。只消费解码数据，不创建文件，也没有兼容引擎。
#include "rar.hpp"
#include <fstream>
#include <iostream>
#include <string_view>

namespace {
using namespace fengzip::rar;
Buffer packBits(std::string_view bits){
 Buffer data((bits.size()+7)/8);
 for(size_t i=0;i<bits.size();++i)if(bits[i]=='1')data[i/8]|=Byte(128u>>(i%8));
 return data;
}
Input source(const Buffer& data,const Poll& poll){
 return Input([&data,pos=size_t{}](Byte* p,size_t n)mutable{
  require(n<=data.size()-pos);std::memcpy(p,data.data()+pos,n);pos+=n;
 },data.size(),poll);
}
void testCodes(){
 Poll poll;
 Tree tree;
 Byte lengths[]={1,2,11,15};
 tree.build(lengths,4);
 // 短码、长码交替，最后两个符号共用三位，不能借用后面的填充位。
 std::string_view text="0" "11000000000" "10" "110000000010000" "10" "0";
 auto data=packBits(text);auto input=source(data,poll);Bits bits(input,text.size());
 for(unsigned symbol:{0u,2u,1u,3u,1u,0u})require(tree.read(bits)==symbol);
 require(!bits.left&&!input.left());
 // 短码可能已经预读下一字节，对齐只丢弃当前字节的剩余位。
 Buffer bytes{0x7f,0xa5,0x5a};auto stream=source(bytes,poll);Bits aligned(stream,24);
 require(tree.read(aligned)==0);aligned.align();
 require(aligned.left==16&&aligned.get(16)==0xa55a);
 for(std::string_view bad:{"111111111111111","1100000000"}){
  auto raw=packBits(bad);auto src=source(raw,poll);Bits truncated(src,bad.size());
  bool rejected=false;
  try{tree.read(truncated);}catch(const Invalid&){rejected=true;}
  require(rejected);
 }
 // 换表后，旧的 2 位短码前缀现在对应 11 位长码。跨 64 KiB 读入边界后再读恰好 10 位。
 Byte replacement[]={11,10,1};
 tree.build(replacement,3);
 Buffer split(65535,0);
 auto tail=packBits("10000000010" "1000000000");
 split.insert(split.end(),tail.begin(),tail.end());
 split.insert(split.end(),{0xa5,0x5a,0x69,0x96});
 auto src=source(split,poll);
 for(size_t i=0;i<65535;++i)require(src.next()==0);
 Bits boundary(src,21);
 require(tree.read(boundary)==0&&boundary.left==10);
 require(tree.read(boundary)==1&&!boundary.left&&src.left()==4&&src.next()==0xa5);
}
void testByteCodes(){
 // 0..252 为 8 位字面量，接着是 8 位匹配符号和三个 9 位字面量。
 Byte codes[306]{};std::fill_n(codes,253,8);codes[257]=8;codes[253]=codes[254]=codes[255]=9;
 Buffer expected;
 std::string bits;
 for(unsigned i=0;i<65549;++i){
  unsigned x=i%101?i%253:253+i%3;
  expected.push_back(Byte(x));
  auto code=x<253?x:508+x-253;
  for(int j=x<253?7:8;j>=0;--j)bits+=char('0'+((code>>j)&1));
 }
 auto body=packBits(bits);
 Byte flags=Byte(0x50|((bits.size()-1)%8)),a=Byte(body.size()),b=Byte(body.size()>>8),c=Byte(body.size()>>16);
 Buffer packed{flags,Byte(0x5a^flags^a^b^c),a,b,c};packed.insert(packed.end(),body.begin(),body.end());
 fengzip::seven::Crc crc;crc.add(expected.data(),expected.size());
 for(bool fast:{false,true}){
  History h;h.reset(8191);h.code.main.build(codes,306);h.code.valid=true;
  if(fast){
   h.code.prepareBytes();
   require(h.code.byteCodes&&h.code.bytes[252]==252&&h.code.bytes[253]>=256&&h.code.bytes[254]>=256);
  }
  Poll poll;Buffer result;auto input=source(packed,poll);
  Decoder d(h,expected.size(),[&](const Byte* p,size_t n){result.insert(result.end(),p,p+n);},poll);
  d.run(input,false,true,false,50,crc.get(),{},true,{});
  require(result==expected);
  Byte shortCodes[]={1,1};
  h.code.main.build(shortCodes,2);h.code.prepareBytes();require(!h.code.byteCodes);
 }
}
void testMatches(){
 // 连续的 RAR5 块共用码表。首块 9 位输出 ABC，末块按距离 3 复制，再切换到距离 1。
 Buffer packed;
 auto block=[&](const std::string& bits,bool last){
  auto bytes=packBits(bits);require(!bytes.empty()&&bytes.size()<256);
  Byte flags=Byte((last?64:0)|((bits.size()-1)%8)),n=Byte(bytes.size());
  packed.insert(packed.end(),{flags,Byte(0x5a^flags^n),n});
  packed.insert(packed.end(),bytes.begin(),bytes.end());
 };
 block("100101110",false);
 constexpr size_t copies=270,length=4097;
 block("011111111111"+std::string((copies-1)*3,'1')+"01111111110",true);
 Buffer expected(3+copies*length);
 for(size_t i=0;i<expected.size();++i)expected[i]=Byte('A'+i%3);
 expected.insert(expected.end(),length,Byte(expected.back()));
 fengzip::seven::Crc crc;crc.add(expected.data(),expected.size());
 constexpr size_t capacity=(1u<<20)+(32u<<10);
 for(bool cancel:{false,true}){
  History h;h.reset(capacity);
  Byte codes[306]{};codes['A']=codes['B']=codes['C']=codes[257]=3;codes[305]=1;
  Byte distances[]={1,2,2};
  h.code.main.build(codes,306);h.code.distance.build(distances,3);h.code.valid=true;
  struct Cancelled{};
  size_t written=0;
  Poll poll=[&]{if(cancel&&written)throw Cancelled{};};
  auto input=source(packed,poll);
  Decoder decoder(h,expected.size(),[&](const Byte* p,size_t n){
   require(n<=expected.size()-written&&!std::memcmp(p,expected.data()+written,n));
   written+=n;
  },poll);
  try{decoder.run(input,false,true,false,0,crc.get(),{},true,{});}
  catch(const Cancelled&){require(cancel&&written==65536);continue;}
  require(!cancel&&written==expected.size()&&h.head==written&&!input.left());
  // 验证跨 1 MiB 页、非二次幂字典回卷后的历史，包括覆盖后的首段。
  for(size_t i=written-capacity;i<written;++i)require(h.window.get(i%capacity)==expected[i]);
 }
}
void testSolid(){
 // 下一个固实成员从上一文件的字典中取数。源比目标靠前 7 字节，先跨页，再回卷。
 constexpr size_t page=1u<<20,capacity=page+123,start=page-23;
 History h;h.reset(capacity);
 auto value=[](size_t i){return Byte((i*31)^(i>>8));};
 for(size_t i=0;i<capacity;++i)h.window.put(i,value(i));
 h.head=capacity+start;h.recent[0]=capacity-7;h.last=4097;
 Byte codes[258]{};codes[257]=1;
 h.code.main.build(codes,258);h.code.valid=true;
 Buffer packed{0x40,0x1b,1,0}; // 单个重复上次匹配的符号
 Buffer expected(h.last);
 for(size_t i=0;i<expected.size();++i)expected[i]=value((start+7+i)%capacity);
 fengzip::seven::Crc crc;crc.add(expected.data(),expected.size());
 Poll poll;auto input=source(packed,poll);
 Decoder decoder(h,expected.size(),{},poll);
 decoder.run(input,false,true,false,0,crc.get(),{},true,{});
 require(h.head==capacity+start+expected.size()&&!input.left());
 for(size_t i=0;i<expected.size();++i)require(h.window.get((start+i)%capacity)==expected[i]);
}
}

int main(int argc,char** argv){
 using namespace fengzip::rar;
 if(argc!=2)return 1;
 try{
  if(std::string_view(argv[1])=="--self-test"){
   testCodes();testByteCodes();testMatches();testSolid();
   std::cout<<"RAR Huffman, block boundaries, history wrap and cancellation PASS\n";
   return 0;
  }
  std::ifstream input(argv[1],std::ios::binary|std::ios::ate);
  auto size=input.tellg();
  if(size<0)return 1;
  input.seekg(0);
  auto index=inspect(input,Size(size));
  std::vector<Size> counts(index.files.size());
  extract(input,index,std::vector<bool>(counts.size(),true),[&](size_t i,const Byte*,size_t n){counts[i]+=n;});
  for(size_t i=0;i<counts.size();++i){
   const auto& file=index.files[i];
   require(counts[i]==file.size);
   if(!file.directory){
    std::cout<<counts[i]<<" ";
    if(file.hasCrc)std::cout<<file.crc;
    else if(file.hash)std::cout<<"BLAKE2sp";
    else std::cout<<"sum16="<<file.crc;
    std::cout<<"\n";
   }
  }
  return 0;
 }catch(const Unsupported& e){std::cerr<<e.what()<<"\n";return 2;}
 catch(const Locked& e){std::cerr<<e.what()<<"\n";return 2;}
 catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 3;}
}
