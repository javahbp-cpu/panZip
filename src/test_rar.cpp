// 独立校验入口。只消费解码数据，不创建文件，也没有兼容引擎。
#include "rar.hpp"
#include <fstream>
#include <iostream>

int main(int argc,char** argv){
 using namespace fengzip::rar;
 if(argc!=2)return 1;
 try{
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
