#pragma once
#include "name_safety.hpp"

namespace nestedExtract {
constexpr unsigned maxLayers=8;
constexpr U maxBytes=32ull<<30;
inline auto unsafe(){return tr(L"内层压缩包无法安全打开，请先单独解压。");}

// 仅允许内包本身和它的父目录。独立空目录、说明文件、同名项都属于用户内容。
inline const Entry* child(const Archive& a){
 if(a.nameClashes||a.folderClashes)return nullptr;
 const Entry* only=nullptr;
 for(auto& e:a.files)if(!e.dir){
  if(only)return nullptr;
  only=&e;
 }
 if(!only)return nullptr;
 P name=only->name;
 auto ext=lower(name.extension().native());
 if((ext!=L".zip"&&ext!=L".7z"&&ext!=L".rar")||menu::part(name).number)return nullptr;
 for(auto& e:a.files)if(e.dir&&(!only->name.starts_with(e.name)||only->name.size()<=e.name.size()||
                               only->name[e.name.size()]!=L'\\'))return nullptr;
 return only;
}
inline void checkDirectory(const P& dir,bool allowMissing=false){
 auto path=undo::recordPath(dir.lexically_normal());
 check(path.is_absolute(),unsafe());
 auto cursor=path.root_path();
 for(const auto& part:path.relative_path()){
  cursor/=part;
  auto flags=GetFileAttributesW(ioPath(cursor).c_str());
  if(flags==INVALID_FILE_ATTRIBUTES&&allowMissing){
   auto err=GetLastError();
   if(err==ERROR_FILE_NOT_FOUND||err==ERROR_PATH_NOT_FOUND)return;
  }
  check(flags!=INVALID_FILE_ATTRIBUTES&&(flags&FILE_ATTRIBUTE_DIRECTORY)&&!(flags&FILE_ATTRIBUTE_REPARSE_POINT),unsafe());
 }
}
inline Archive openChild(const P& path,U size){
 checkDirectory(path.parent_path());
 Handle input(CreateFileW(path.c_str(),GENERIC_READ|FILE_WRITE_ATTRIBUTES,FILE_SHARE_READ,nullptr,
                          OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 BY_HANDLE_FILE_INFORMATION info{};
 check(input.h!=INVALID_HANDLE_VALUE&&GetFileType(input)==FILE_TYPE_DISK&&GetFileInformationByHandle(input,&info)&&
       info.nNumberOfLinks==1&&!(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),unsafe());
 // 兼容引擎可能保留只读属性，Windows 无法直接移除这样的文件。只改私有目录中的单链接副本。
 if(info.dwFileAttributes&FILE_ATTRIBUTE_READONLY){
  FILE_BASIC_INFO attrs{};attrs.FileAttributes=FILE_ATTRIBUTE_NORMAL;
  check(SetFileInformationByHandle(input,FileBasicInfo,&attrs,sizeof(attrs)),unsafe());
 }
 check(((U(info.nFileSizeHigh)<<32)|info.nFileSizeLow)==size,unsafe());
 // 兼容引擎可以按内容识别其他格式。自动进入下一层前，先确认名称与实际格式一致。
 char magic[8]{};DWORD n=0;
 check(ReadFile(input,magic,sizeof(magic),&n,nullptr)&&n==sizeof(magic),unsafe());
 auto ext=lower(path.extension().native());
 bool zip=ext==L".zip"&&(!memcmp(magic,"PK\3\4",4)||!memcmp(magic,"PK\5\6",4)||!memcmp(magic,"PK\6\6",4));
 bool seven=ext==L".7z"&&!memcmp(magic,"7z\xbc\xaf\x27\x1c",6);
 bool rar=ext==L".rar"&&(!memcmp(magic,"Rar!\x1a\7\0",7)||!memcmp(magic,"Rar!\x1a\7\1\0",8)||!memcmp(magic,"RE~^",4));
 check(zip||seven||rar,unsafe());
 return inspect(path);
}
inline P run(const Archive& outer,const P& parent,const outputFiles::Ask& ask={}){
 checkpoint();
 checkDirectory(parent,true);
 checkDirectory(outer.file.parent_path());
 check(!(GetFileAttributesW(outer.file.c_str())&FILE_ATTRIBUTE_REPARSE_POINT),unsafe());
 ArchiveLock keepOriginal(outer);
 const Archive* current=&outer;
 Archive opened;
 unique_ptr<Stage> scratch;
 U remaining=maxBytes;
 for(unsigned layer=1;;++layer){
  checkpoint();
  // 隐藏文件名的加密包只有解锁后才知道实际输出大小，必须先解锁再计入限额。
  if(!current->key&&(current->locked||any_of(current->files.begin(),current->files.end(),[](auto& e){return e.enc;}))){
   check(bool(requestArchiveKey),tr(L"加密文件请在图形界面中输入密码。"));
   auto key=requestArchiveKey(current->file);
   check(bool(key),tr(L"操作已取消"));
   opened=inspect(current->file,current->cp,key);current=&opened;
  }
  check(!current->locked,tr(L"密码不正确或目录不可读取。"));
  for(auto& e:current->files){
   checkpoint();
   check(!e.link&&safePath(e.name),unsafe());
   if(current!=&outer)check(!nameSafety::suspicious(e.name,e.dir),tr(L"内层压缩包包含易混淆的文件名，请单独打开后确认。"));
   check(e.size<=remaining,tr(L"逐层解压的累计大小超过 32 GiB，请分次解压。"));
   remaining-=e.size;
  }
  auto entry=child(*current);
  if(!entry)break;
  check(layer<maxLayers,tr(L"逐层解压最多支持 8 层，请分次解压。"));
  auto temp=fs::temp_directory_path();
  checkDirectory(temp);
  auto next=make_unique<Stage>(temp,entry->name.size()+64,true);
  {
   // 复用原解码、沙箱、来源标记和磁盘空间检查。中间层绝不能进入用户的撤销清单。
   undo::Session silent({},false);
   unpack(*current,next->path,false,{},false,true,{},menu::Here);
  }
  auto inner=openChild(next->path/entry->name,entry->size);
  unsigned parts=1;
  if(menu::part(current->file).number)volumes::resolve(current->file,&parts);
  check(motw::source(inner)==motw::source(*current,parts),unsafe());
  opened=std::move(inner);current=&opened;
  scratch=std::move(next);
 }
 outputFiles::Ask confirm;
 if(ask)confirm=[&](outputFiles::Conflict conflict){
  error_code ec;
  if(conflict.canReplace&&(menu::legacyRarPart(conflict.path)||fs::equivalent(ioPath(conflict.path),outer.file,ec)||ec))conflict.canReplace=false;
  auto choice=ask(conflict);
  return choice==outputFiles::Replace&&!conflict.canReplace?outputFiles::Keep:choice;
 };
 checkDirectory(parent,true);
 return unpack(*current,parent,false,{},false,true,{},menu::Smart,confirm);
}
}
