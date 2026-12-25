#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <optional>

namespace fengzip::rar {
using Digest=std::array<std::uint8_t,32>;

// RAR5 的 BLAKE2sp 把 64 字节块轮流分给 8 个叶节点，再对叶摘要做一次归并。
// BLAKE2s 压缩函数按 RFC 7693，树模式在参数块中指定节点偏移、深度和内部摘要长度。
class Blake2sp{
 using B=std::uint8_t;
 using W=std::uint32_t;
 struct Node{
  static constexpr W iv[]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                            0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
  W state[8];
  B block[64]{};
  std::uint64_t count=0;
  size_t used=0;
  void init(unsigned index,unsigned depth){
   std::copy_n(iv,8,state);
   state[0]^=0x02080020;
   state[2]^=index;
   state[3]^=0x20000000|(depth<<16);
  }
  static W rotate(W x,unsigned n){return (x>>n)|(x<<(32-n));}
  static void mix(W& a,W& b,W& c,W& d,W x,W y){
   a+=b+x;d=rotate(a^d,16);c+=d;b=rotate(b^c,12);
   a+=b+y;d=rotate(a^d,8);c+=d;b=rotate(b^c,7);
  }
  void compress(bool final,bool last){
   static constexpr B schedule[10][16]={
    {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15},
    {14,10,4,8,9,15,13,6,1,12,0,2,11,7,5,3},
    {11,8,12,0,5,2,15,13,10,14,3,6,7,1,9,4},
    {7,9,3,1,13,12,11,14,2,6,5,10,4,0,15,8},
    {9,0,5,7,2,4,10,15,14,1,11,12,6,8,3,13},
    {2,12,6,10,0,11,8,3,4,13,7,5,15,14,1,9},
    {12,5,1,15,14,13,4,10,0,7,6,3,9,2,8,11},
    {13,11,7,14,12,1,3,9,5,0,15,4,8,6,2,10},
    {6,15,14,9,11,3,0,8,12,2,13,7,1,4,10,5},
    {10,2,8,4,7,6,1,5,15,11,9,14,3,12,13,0}
   };
   W v[16],m[16]{};
   std::copy_n(state,8,v);std::copy_n(iv,8,v+8);
   count+=used;v[12]^=W(count);v[13]^=W(count>>32);
   if(final)v[14]=~v[14];
   if(last)v[15]=~v[15];
   for(size_t i=0;i<used;++i)m[i/4]|=W(block[i])<<(8*(i%4));
   for(const auto& row:schedule){
    for(unsigned i=0;i<4;++i)mix(v[i],v[4+i],v[8+i],v[12+i],m[row[2*i]],m[row[2*i+1]]);
    for(unsigned i=0;i<4;++i)mix(v[i],v[4+(i+1)%4],v[8+(i+2)%4],v[12+(i+3)%4],m[row[8+2*i]],m[row[9+2*i]]);
   }
   for(unsigned i=0;i<8;++i)state[i]^=v[i]^v[i+8];
   used=0;
  }
  void add(const B* p,size_t n){
   if(used==64)compress(false,false);
   std::memcpy(block+used,p,n);used+=n;
  }
  Digest finish(bool last){
   compress(true,last);Digest out;
   for(unsigned i=0;i<32;++i)out[i]=B(state[i/4]>>(8*(i%4)));
   return out;
  }
 };
 Node leaves[8];
 unsigned lane=0;
public:
 Blake2sp(){for(unsigned i=0;i<8;++i)leaves[i].init(i,0);}
 void add(const B* p,size_t bytes){
  while(bytes){
   auto& leaf=leaves[lane];
   auto n=std::min(bytes,64-leaf.used%64);
   leaf.add(p,n);bytes-=n;p+=n;
   if(leaf.used==64)lane=(lane+1)%8;
  }
 }
 Digest finish(){
  Node root;root.init(0,1);
  for(unsigned i=0;i<8;++i)root.add(leaves[i].finish(i==7).data(),32);
  return root.finish(true);
 }
};
} // namespace fengzip::rar
