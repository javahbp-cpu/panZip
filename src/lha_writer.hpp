#pragma once
#include <bit>
#include <array>

namespace lha {
using Byte=unsigned char;
using Bytes=vector<Byte>;

// LHA 的 CRC-16/ARC，初始值为零。
uint16_t crc(uint16_t value,const Byte* data,size_t n){
 static const auto table=[]{
  array<uint16_t,256> t{};
  for(unsigned i=0;i<t.size();i++){
   unsigned v=i;
   for(int j=0;j<8;j++)v=(v>>1)^((v&1)?0xa001:0);
   t[i]=uint16_t(v);
  }
  return t;
 }();
 while(n--)value=(value>>8)^table[(value^*data++)&255];
 return value;
}
void put(Bytes& b,size_t pos,unsigned v,int width=2){
 for(int i=0;i<width;i++,v>>=8)b.at(pos+i)=Byte(v);
}
string encodeName(const S& name){
 if(name.empty())return {};
 if(GetACP()==CP_UTF8)return utf8(name);
 BOOL loss=FALSE;
 string result(WideCharToMultiByte(CP_ACP,WC_NO_BEST_FIT_CHARS,name.data(),int(name.size()),nullptr,0,nullptr,&loss),0);
 int n=WideCharToMultiByte(CP_ACP,WC_NO_BEST_FIT_CHARS,name.data(),int(name.size()),result.data(),int(result.size()),nullptr,&loss);
 check(n>0&&!loss&&result.find(char(255))==string::npos,L"此文件名无法用传统 LZH 代码页表示，请改用 ZIP。");
 return result;
}
Bytes header(const P& relative,bool directory,unsigned timestamp){
 Bytes h(29);h[2]='-';h[3]='l';h[4]='h';h[5]=directory?'d':'0';h[6]='-';
 put(h,15,timestamp,4);h[19]=32;h[20]=2;h[23]='M';h[24]=5;
 auto add=[&](int type,const string& s){
  check(s.size()<65530,L"LZH 路径过长。");
  size_t pos=h.size();h.resize(pos+3);put(h,pos,unsigned(s.size()+3));h[pos+2]=Byte(type);
  h.insert(h.end(),s.begin(),s.end());
 };
 add(1,directory?"":encodeName(relative.filename().wstring()));
 string prefix;
 for(const auto& part:directory?relative:relative.parent_path()){
  prefix+=encodeName(part.wstring());prefix.push_back(char(255));
 }
 if(!prefix.empty())add(2,prefix);
 h.resize(h.size()+2);
 if((h.size()&255)==0)h.push_back(0);
 check(h.size()<65536,L"LZH 头部过长。");put(h,0,unsigned(h.size()));return h;
}
class Bits{
 ostream& out;
 unsigned bits=0,used=0;
public:
 explicit Bits(ostream& s):out(s){}
 void emit(unsigned n,unsigned v){
  bits=(bits<<n)|v;used+=n;
  while(used>=8){used-=8;out.put(char(bits>>used));}
 }
 void align(){if(used)emit(8-used,0);}
};

// LH7 的块使用固定的完整规范 Huffman 表。每块独立寻找最长 256 字节匹配。
void block(Bits& writer,const Byte* data,unsigned n){
 struct Token{unsigned symbol,distance;};
 vector<int> last(65536,-1);
 vector<Token> tokens;tokens.reserve(n);
 for(unsigned i=0;i<n;){
  unsigned len=0,dist=0;
  if(n-i>=3){
   unsigned key=(data[i]*251u*251u+data[i+1]*251u+data[i+2])&65535;
   int j=last[key];last[key]=int(i);
   if(j>=0&&i-unsigned(j)<=32768){
    dist=i-unsigned(j)-1;
    while(len<min(256u,n-i)&&data[i+len]==data[j+len])len++;
   }
  }
  if(len>=4){tokens.push_back({len+253,dist});i+=len;}
  else {tokens.push_back({data[i],0});i++;}
 }
 writer.emit(16,unsigned(tokens.size()));
 // 长度符号 10、11 分别表示 8 位、9 位编码。距离前缀使用 4 位。
 writer.emit(5,12);
 for(unsigned i=0;i<12;i++){writer.emit(3,i>=10);if(i==2)writer.emit(2,0);}
 writer.emit(9,510);
 for(unsigned i=0;i<510;i++)writer.emit(1,i>=2);
 writer.emit(5,16);for(int i=0;i<16;i++)writer.emit(3,4);
 for(auto [sym,d]:tokens){
  if(sym<2)writer.emit(8,sym);else writer.emit(9,sym+2);
  if(sym<256)continue;
  unsigned width=bit_width(d);writer.emit(4,width);
  if(width>1)writer.emit(width-1,d-(1u<<(width-1)));
 }
}
void create(const vector<P>& files,const P& target){
 ofstream out(target,ios::binary);out.exceptions(ios::badbit|ios::failbit);
 auto append=[&](const P& file){
  checkpoint();
  WIN32_FILE_ATTRIBUTE_DATA info{};
  check(GetFileAttributesExW(file.c_str(),GetFileExInfoStandard,&info)&&!(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT),L"无法读取文件或文件为链接。");
  bool dir=(info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)!=0;
  U seconds=((U(info.ftLastWriteTime.dwHighDateTime)<<32)|info.ftLastWriteTime.dwLowDateTime)/10000000;
  auto h=header(file.lexically_relative(files.front().parent_path()),dir,unsigned(seconds>11644473600ull?seconds-11644473600ull:0));
  auto start=out.tellp();out.write((char*)h.data(),h.size());
  if(!dir){
   U size=fs::file_size(file);check(size<UINT32_MAX,L"LZH 单文件过大，请使用 ZIP。");
   ifstream src(file,ios::binary);src.exceptions(ios::badbit|ios::failbit);
   Bytes buffer(65535);uint16_t sum=0;U left=size;
   Bits writer(out);bool store=size<100;
   while(left){
    checkpoint();unsigned n=unsigned(min<U>(left,buffer.size()));src.read((char*)buffer.data(),n);
    sum=crc(sum,buffer.data(),n);
    if(!store)block(writer,buffer.data(),n);
    left-=n;
   }
   writer.align();
   U packed=U(out.tellp()-start)-h.size();
   if(store||packed>=size){
    // 不可压缩时重读源文件，避免将大文件整体驻留在内存。
    out.seekp(start+streamoff(h.size()));src.seekg(0);left=size;
    while(left){
     checkpoint();unsigned n=unsigned(min<U>(left,buffer.size()));
     src.read((char*)buffer.data(),n);out.write((char*)buffer.data(),n);left-=n;
    }
    packed=size;
   }else h[5]='7';
   put(h,7,unsigned(packed),4);put(h,11,unsigned(size),4);put(h,21,sum);
  }
  put(h,27,crc(0,h.data(),h.size()));auto end=out.tellp();
  out.seekp(start);out.write((char*)h.data(),h.size());out.seekp(end);
 };
 for(auto& file:files){
  append(file);
  if(fs::is_directory(file))for(auto& item:fs::recursive_directory_iterator(file))append(item.path());
 }
 out.put(0);auto end=out.tellp();out.close();fs::resize_file(target,U(end));
}
} // namespace lha
