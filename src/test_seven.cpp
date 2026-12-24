// 独立回归入口，只链接 C++ 标准库。逐文件向测试端返回长度和 CRC。
#include "seven.hpp"
#include <fstream>
#include <iostream>

int main(int argc,char** argv){
 using namespace fengzip::seven;
 if(argc<2)return 1;
 try{
  std::ifstream file(argv[1],std::ios::binary);
  Limits limits;
  if(argc>=3)limits.dictionary=std::stoull(argv[2]);
  auto a=inspect(file,limits);
  std::vector<bool> pick(a.files.size(),true);
  std::vector<Crc> sums(a.files.size());
  std::vector<Size> sizes(a.files.size());
  extract(file,a,pick,[&](size_t i,const Byte* p,size_t n){
   sizes[i]+=n;sums[i].add(p,n);
  });
  for(size_t i=0;i<a.files.size();i++){
   require(sizes[i]==a.files[i].size);
   if(!a.files[i].directory)std::cout<<sizes[i]<<" "<<sums[i].get()<<"\n";
  }
  return 0;
 }catch(const Unsupported& e){std::cerr<<e.what()<<"\n";return 2;}
 catch(const std::exception& e){std::cerr<<e.what()<<"\n";return 3;}
}
