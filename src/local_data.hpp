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
inline string read(HANDLE h){
 BY_HANDLE_FILE_INFORMATION info{};
 valid(GetFileInformationByHandle(h,&info)&&!info.nFileSizeHigh&&info.nFileSizeLow<=maxBytes+4096&&
       info.nNumberOfLinks==1&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)));
 string bytes(info.nFileSizeLow,0);readExact(h,bytes.data(),info.nFileSizeLow);
 return protect(bytes,false);
}
inline string load(const P& file){
 Handle h(CreateFileW(file.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 if(h.h==INVALID_HANDLE_VALUE&&(GetLastError()==ERROR_FILE_NOT_FOUND||GetLastError()==ERROR_PATH_NOT_FOUND))return {};
 valid(h.h!=INVALID_HANDLE_VALUE);return read(h);
}
inline void save(const P& file,const string& data){
 auto bytes=protect(data,true);
 auto dir=file.parent_path();
 fs::create_directories(dir);
 valid(!(GetFileAttributesW(dir.c_str())&FILE_ATTRIBUTE_REPARSE_POINT));
 Stage stage(dir);auto tmp=stage.path/L"record";
 Handle out(CreateFileW(tmp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr));
 DWORD n=0;
 valid(out.h!=INVALID_HANDLE_VALUE&&WriteFile(out,bytes.data(),DWORD(bytes.size()),&n,nullptr)&&n==bytes.size());
 out.close();
 valid(MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING));
}
}

namespace fileIdentity {
using localData::valid;
struct Stamp{
 U volume=0,file=0,created=0,written=0,changed=0,size=0;
 DWORD attr=0;
 bool directory()const{return (attr&FILE_ATTRIBUTE_DIRECTORY)!=0;}
 bool same(const Stamp& other,bool moved=false)const{
  if(volume!=other.volume||file!=other.file||created!=other.created||attr!=other.attr)return false;
  // 删除已核对的子项会改变目录自身的修改时间。只允许删除仍为空的原目录。
  return directory()||(written==other.written&&size==other.size&&(moved||changed==other.changed));
 }
 void encode(localData::Writer& w)const{
  for(auto value:{volume,file,created,written,changed,size})w.number(value);
  w.number(attr);
 }
 void decode(localData::Reader& r){
  for(auto ptr:{&volume,&file,&created,&written,&changed,&size})*ptr=r.number<U>();
  attr=r.number<DWORD>();valid(file!=0);
 }
};
inline Stamp info(HANDLE h,bool single=true){
 BY_HANDLE_FILE_INFORMATION id{};FILE_BASIC_INFO basic{};
 valid(GetFileInformationByHandle(h,&id)&&GetFileInformationByHandleEx(h,FileBasicInfo,&basic,sizeof(basic))&&
       !(id.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&
       (!single||(id.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)||id.nNumberOfLinks==1));
 Stamp s{id.dwVolumeSerialNumber,U(id.nFileIndexHigh)<<32|id.nFileIndexLow,U(basic.CreationTime.QuadPart),
         U(basic.LastWriteTime.QuadPart),U(basic.ChangeTime.QuadPart),U(id.nFileSizeHigh)<<32|id.nFileSizeLow,id.dwFileAttributes};
 valid(s.file&&s.created&&s.changed);return s;
}
inline HANDLE open(const P& path,bool removal=false){
 return CreateFileW(path.c_str(),FILE_READ_ATTRIBUTES|(removal?DELETE:0),removal?0:FILE_SHARE_READ,
                    nullptr,OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr);
}
inline Stamp snapshot(const P& path){Handle h(open(path));return info(h);}
} // namespace fileIdentity
