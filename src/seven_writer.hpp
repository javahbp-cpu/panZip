#pragma once
#include "seven_encode.hpp"

namespace sevenWrite {
using Byte=unsigned char;
using Buffer=vector<Byte>;
using File=zipWriter::File;
struct Codec{
 fengzip::seven::Lzma2Encoder enc;
 explicit Codec(unsigned level):enc(level){}
 void encode(const Buffer& raw,bool last,Buffer& packed){enc.encode(raw,last,packed,checkpoint);}
};
struct Header{
 Buffer data;
 void add(Byte byte){data.push_back(byte);}
 void word(DWORD n){for(int i=0;i<4;i++)add(Byte(n>>(8*i)));}
 void wide(U n){word(DWORD(n));word(DWORD(n>>32));}
 void number(U n){
  unsigned extra=0;
  while(extra<8&&n>=(1ull<<(7*(extra+1))))++extra;
  add(extra==8?255:Byte((255u<<(8-extra))|(n>>(extra*8))));
  for(unsigned j=0;j<extra;j++)add(Byte(n>>(8*j)));
 }
 void property(Byte kind,const Header& body){
  add(kind);number(body.data.size());data.insert(data.end(),body.data.begin(),body.data.end());
 }
 void flags(Byte kind,const vector<bool>& mask){
  add(kind);number((mask.size()+7)/8);
  for(size_t i=0;i<mask.size();i+=8){
   Byte v=0;for(unsigned j=0;j<8&&i+j<mask.size();j++)if(mask[i+j])v|=Byte(128>>j);
   add(v);
  }
 }
 DWORD crc()const{return libdeflate_crc32(0,data.data(),data.size());}
 void write(ostream& out)const{out.write(reinterpret_cast<const char*>(data.data()),data.size());}
};
struct Group{
 size_t first=0,count=0;
 U raw=0,packed=0;
};
inline void streams(Header& h,const vector<File*>& members,const vector<Group>& groups,bool compressed){
 h.add(4);h.add(6);h.number(0);h.number(groups.size());h.add(9);
 for(auto& group:groups)h.number(group.packed);
 h.add(0);h.add(7);h.add(11);h.number(groups.size());h.add(0);
 for(size_t i=0;i<groups.size();++i){
  h.number(1);
  if(compressed){
   h.add(0x21);h.add(0x21);h.number(1);h.add(16); // LZMA2，1 MiB 字典
  }else{h.add(1);h.add(0);}
 }
 h.add(12);for(auto& group:groups)h.number(group.raw);
 h.add(0);
 // 一个独立流里可以包含多个小文件。每个文件分别保存校验值和长度。
 h.add(8);h.add(13);for(auto& group:groups)h.number(group.count);
 h.add(9);
 for(auto& group:groups)
  for(size_t j=0;j+1<group.count;j++)h.number(members[group.first+j]->size);
 h.add(10);h.add(1);for(auto f:members)h.word(f->crc);
 h.add(0);h.add(0);
}
inline void directory(Header& h,const vector<File>& files){
 h.add(5);h.number(files.size());
 vector<bool> empty,regular;
 Header names,times,attributes;
 names.add(0);times.add(1);times.add(0);attributes.add(1);attributes.add(0);
 for(auto& f:files){
  checkpoint();
  bool dir=(f.attr&FILE_ATTRIBUTE_DIRECTORY)!=0;
  empty.push_back(!f.size);if(!f.size)regular.push_back(!dir);
  auto name=decode(f.name);if(dir)name.pop_back();
  for(auto c:name){names.add(Byte(c));names.add(Byte(c>>8));}
  names.add(0);names.add(0);
  times.wide((U(f.stamp.dwHighDateTime)<<32)|f.stamp.dwLowDateTime);
  attributes.word(f.attr&0x37u);
 }
 if(!regular.empty()){h.flags(14,empty);h.flags(15,regular);}
 h.property(17,names);h.property(20,times);h.property(21,attributes);h.add(0);
}
// 文件名、时间和校验值在小文件包里可能占绝大部分空间。
// 用同一个 LZMA2 编码器压缩目录，只有真正节省空间才替换原目录。
inline void compressHeader(Header& plain,U& packed,ostream& out,unsigned level){
 if(!level||plain.data.size()<1024)return;
 Buffer bytes;
 orderedWrite::Stream<Codec,false> stream(level,[&](auto p,DWORD n){bytes.insert(bytes.end(),p,p+n);});
 stream.feed(plain.data.data(),plain.data.size());stream.finish();
 if(bytes.size()+64>=plain.data.size())return;
 Header encoded;
 encoded.add(23);encoded.add(6);encoded.number(packed);encoded.number(1);
 encoded.add(9);encoded.number(bytes.size());encoded.add(0);
 encoded.add(7);encoded.add(11);encoded.number(1);encoded.add(0);
 encoded.number(1);encoded.add(0x21);encoded.add(0x21);encoded.number(1);encoded.add(16);
 encoded.add(12);encoded.number(plain.data.size());encoded.add(10);encoded.add(1);encoded.word(plain.crc());
 encoded.add(0);encoded.add(0);
 out.write(reinterpret_cast<const char*>(bytes.data()),bytes.size());packed+=bytes.size();
 plain=std::move(encoded);
}
inline bool create(const vector<P>& paths,const P& target,unsigned level){
 vector<File> files;
 if(!zipWriter::collect(paths,files)||files.size()>fengzip::seven::Limits{}.entries)return false;
 vector<File*> members;U headerBound=256;
 for(auto& file:files){
  headerBound+=file.name.size()*2+64;
  if(file.size)members.push_back(&file);
  else if(!(file.attr&FILE_ATTRIBUTE_DIRECTORY)){Handle in;zipWriter::open(in,file);}
 }
 if(headerBound>fengzip::seven::Limits{}.header)return false;
 ofstream out(target,ios::binary);out.exceptions(ios::badbit|ios::failbit);
 out.write("7z\xbc\xaf\x27\x1c\x00\x04",8);
 array<char,24> placeholder{};out.write(placeholder.data(),placeholder.size());
 vector<Group> groups;U packed=0;
 for(size_t i=0;i<members.size();){
  checkpoint();
  Group group{i,1,members[i]->size,0};++i;
  // 小文件合并为有界固实组。大文件单独成组，提取其他文件时可以跳过。
  if(level)while(i<members.size()&&group.count<256&&group.raw+members[i]->size<=(8u<<20)){
   group.raw+=members[i++]->size;++group.count;
  }
  auto sink=[&](const Byte* data,DWORD n){out.write(reinterpret_cast<const char*>(data),n);group.packed+=n;};
  orderedWrite::Stream<Codec,false> stream(level,sink);
  for(size_t j=group.first;j<i;++j){
   File& f=*members[j];
   zipWriter::stream(f,[&](const Byte* bytes,DWORD n){
    f.crc=libdeflate_crc32(f.crc,bytes,n);
    if(level)stream.feed(bytes,n);else sink(bytes,n);
   });
  }
  if(level)stream.finish();
  packed+=group.packed;groups.push_back(group);
 }
 Header header;header.add(1);
 if(!groups.empty())streams(header,members,groups,level!=0);
 directory(header,files);header.add(0);compressHeader(header,packed,out,level);
 header.write(out);
 Header location;location.wide(packed);location.wide(header.data.size());location.word(header.crc());
 Header start;start.word(location.crc());
 out.seekp(8);start.write(out);location.write(out);out.close();return true;
}
} // namespace sevenWrite
