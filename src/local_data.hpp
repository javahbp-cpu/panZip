#pragma once
#include <wincrypt.h>

// 仅在当前 Windows 用户下保存，分用途校验。失败不改变原压缩包或输出目录。
namespace localData {
constexpr size_t maxBytes=32u<<20;
inline P folder(){
 PWSTR raw=nullptr;
 check(SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&raw)),L"无法获取本地应用目录。");
 P result(raw);CoTaskMemFree(raw);return result/L"panZip";
}
inline P& storage(){static P base=folder();return base;}
inline void valid(bool ok){check(ok,L"本地记录无效或已变化，请重新操作。");}
struct Writer{
 string data;
 template<class T> void number(T n){
  static_assert(is_integral_v<T>);
  valid(data.size()+sizeof(n)<=maxBytes);
  data.append(reinterpret_cast<const char*>(&n),sizeof(n));
 }
 void text(const S& value){
  valid(value.size()<=32767&&data.size()+value.size()*2+4<=maxBytes);
  number(DWORD(value.size()));data.append(reinterpret_cast<const char*>(value.data()),value.size()*2);
 }
};
struct Reader{
 string_view input;
 template<class T> T number(){
  static_assert(is_integral_v<T>);
  valid(input.size()>=sizeof(T));T n;
  memcpy(&n,input.data(),sizeof(T));input.remove_prefix(sizeof(T));return n;
 }
 S text(){
  auto n=number<DWORD>();valid(n<=32767&&n*2<=input.size());
  S value(n,0);memcpy(value.data(),input.data(),n*2);input.remove_prefix(n*2);
  valid(value.find(L'\0')==S::npos);return value;
 }
};
inline string protect(string_view bytes,bool seal){
 DATA_BLOB input{DWORD(bytes.size()),(BYTE*)bytes.data()},output{};
 BOOL ok=seal?CryptProtectData(&input,L"panZip",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output):
              CryptUnprotectData(&input,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&output);
 valid(ok);
 struct Blob{BYTE* data;~Blob(){LocalFree(data);}} blob{output.pbData};
 valid(output.cbData<=maxBytes+4096);
 return string((char*)output.pbData,output.cbData);
}
// 大量目录前缀会重复。先压缩再交给 Windows 加密，减少磁盘读写和解密成本。
// 不可压缩时直接保存原始记录。反序列化时限制展开大小并要求完整消费。
inline string seal(const string& data){
 valid(data.size()<=maxBytes);
 if(data.size()>=4096){
  unique_ptr<libdeflate_compressor,decltype(&libdeflate_free_compressor)> encoder(
   libdeflate_alloc_compressor(1),libdeflate_free_compressor);
  if(encoder){
   string bytes(data.size(),0);auto n=libdeflate_deflate_compress(encoder.get(),data.data(),data.size(),bytes.data()+8,bytes.size()-8);
   if(n){
    DWORD size=DWORD(data.size());memcpy(bytes.data(),"PZD1",4);memcpy(bytes.data()+4,&size,4);
    bytes.resize(n+8);return protect(bytes,true);
   }
  }
 }
 return protect(data,true);
}
inline string unseal(string bytes){
 if(!bytes.starts_with("PZD1"))return bytes;
 valid(bytes.size()>8);DWORD total=0;memcpy(&total,bytes.data()+4,4);valid(total>=4096&&total<=maxBytes);
 unique_ptr<libdeflate_decompressor,decltype(&libdeflate_free_decompressor)> dec(
  libdeflate_alloc_decompressor(),libdeflate_free_decompressor);
 string result(total,0);size_t used=0;
 valid(dec&&libdeflate_deflate_decompress_ex(dec.get(),bytes.data()+8,bytes.size()-8,result.data(),total,&used,nullptr)==LIBDEFLATE_SUCCESS&&used==bytes.size()-8);
 return result;
}
inline string read(HANDLE h){
 BY_HANDLE_FILE_INFORMATION info{};
 valid(GetFileInformationByHandle(h,&info)&&!info.nFileSizeHigh&&info.nFileSizeLow<=maxBytes+4096&&
       info.nNumberOfLinks==1&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)));
 string bytes(info.nFileSizeLow,0);readExact(h,bytes.data(),info.nFileSizeLow);
 return unseal(protect(bytes,false));
}
inline string load(const P& file){
 Handle h(CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 if(h.h==INVALID_HANDLE_VALUE&&(GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND))return {};
 valid(h.h!=INVALID_HANDLE_VALUE);return read(h);
}
inline void save(const P& file,const string& data,bool cancellable=false){
 auto bytes=seal(data);
 auto dir=file.parent_path();
 fs::create_directories(dir);
 valid(!(GetFileAttributesW(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT));
 Stage stage(dir);auto tmp=stage.path/L"record";
 Handle out(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
 DWORD n=0;
 valid(out.h!=INVALID_HANDLE_VALUE&&WriteFile(out,bytes.data(),DWORD(bytes.size()),&n,nullptr)&&n==bytes.size());
 out.close();if(cancellable)checkpoint();
 valid(MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING));
}
}

namespace fileIdentity {
using localData::valid;
struct Stamp{
 U volume=0,file=0,created=0,written=0,changed=0,size=0,revision=0;
 DWORD attr=0;
 bool directory()const{return (attr&FILE_ATTRIBUTE_DIRECTORY)!=0;}
 bool same(const Stamp& other,bool moved=false)const{
  if(volume!=other.volume||file!=other.file||created!=other.created||attr!=other.attr)return false;
  // 删除已核对的子项会改变目录自身的修改时间。只允许删除仍为空的原目录。
  return directory()||(written==other.written&&size==other.size&&(moved||(changed==other.changed&&revision==other.revision)));
 }
 void encode(localData::Writer& w)const{
  for(auto value:{volume,file,created,written,changed,size,revision})w.number(value);
  w.number(attr);
 }
 void decode(localData::Reader& r){
  for(auto ptr:{&volume,&file,&created,&written,&changed,&size,&revision})*ptr=r.number<U>();
  attr=r.number<DWORD>();valid(file!=0);
 }
};
// 同一个系统时钟周期内，写入后还原时间戳可能使 ChangeTime 也相同。
// 支持变更日志的磁盘直接比较文件修订号，不需要读卷或管理员权限。
inline U revision(HANDLE h){
 alignas(8) unsigned char record[1024]{};DWORD n=0;
 if(!DeviceIoControl(h,FSCTL_READ_FILE_USN_DATA,nullptr,0,record,sizeof(record),&n,nullptr)||n<32)return 0;
 WORD major;memcpy(&major,record+4,2);
 size_t offset=major==2?24:major==3?40:0;
 if(!offset||n<offset+8)return 0;
 U value;memcpy(&value,record+offset,8);return value;
}
inline U checksum(HANDLE h,U left){
 vector<unsigned char> data(size_t(min<U>(left,512u<<10)));DWORD crc=0;
 while(left){
  checkpoint();auto n=DWORD(min<U>(left,data.size()));
  readExact(h,data.data(),n);crc=libdeflate_crc32(crc,data.data(),n);left-=n;
 }
 return (1ull<<63)|crc;
}
inline Stamp info(HANDLE h,bool single=true){
 BY_HANDLE_FILE_INFORMATION id{};FILE_BASIC_INFO basic{};
 valid(GetFileInformationByHandle(h,&id)&&GetFileInformationByHandleEx(h,FileBasicInfo,&basic,sizeof(basic))&&
       !(id.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
       (!single||(id.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||id.nNumberOfLinks==1));
 Stamp s{id.dwVolumeSerialNumber,U(id.nFileIndexHigh)<<32|id.nFileIndexLow,U(basic.CreationTime.QuadPart),
         U(basic.LastWriteTime.QuadPart),U(basic.ChangeTime.QuadPart),U(id.nFileSizeHigh)<<32|id.nFileSizeLow,0,id.dwFileAttributes};
 valid(s.file&&s.created&&s.changed);
 if(!s.directory()){
  s.revision=revision(h);
  // 没有修订号的卷仅在撤销、替换等涉及用户文件的操作中额外核对内容。
  if(!s.revision&&single)s.revision=checksum(h,s.size);
 }
 return s;
}
inline HANDLE open(const P& path,bool removal=false){
 P extended;if(path.native().size()>=MAX_PATH)extended=ioPath(path);
 return CreateFileW((extended.empty()?path:extended).c_str(),GENERIC_READ|(removal?DELETE:0),removal?0:FILE_SHARE_READ,
                    nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
}
inline Stamp snapshot(const P& path){Handle h(open(path));return info(h);}
} // namespace fileIdentity
