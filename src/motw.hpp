#pragma once
#include "file_batch.hpp"
namespace motw {
// 文件本身可能不足 MAX_PATH，追加流名后却超过限制。无需用户开启系统长路径策略。
inline S streamPath(const P& file){
 auto path=file.native()+L":Zone.Identifier";
 if(path.size()<MAX_PATH||path.starts_with(L"\\\\?\\")||path.starts_with(L"\\\\.\\"))return path;
 path=fs::absolute(file).lexically_normal().native()+L":Zone.Identifier";
 return path.starts_with(L"\\\\")?L"\\\\?\\UNC\\"+path.substr(2):L"\\\\?\\"+path;
}

// 读取外层源包的 Windows 来源标记，不从包内文件名或任意附加流推断来源。
// 分卷可能分别下载，取安全区域编号最高的一卷，保留其原始网址等字段。
inline string source(const Archive& a,unsigned parts=1){
 string mark;
 unsigned highest=0;
 auto count=max<size_t>(parts,a.rarVolumes.size());
 for(size_t i=0;i<count;++i){
  checkpoint();
  auto path=streamPath(rarWin::volumeName(a.file,i));
  Handle input(CreateFileW(path.c_str(),GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,
                           nullptr,OPEN_EXISTING,0,nullptr));
  if(input.h==INVALID_HANDLE_VALUE){
   auto error=GetLastError();
   if(error==ERROR_FILE_NOT_FOUND||error==ERROR_INVALID_NAME||error==ERROR_NOT_SUPPORTED)continue;
   throw S(L"无法读取压缩包的 Windows 来源标记，请检查文件权限。");
  }
  LARGE_INTEGER size{};
  check(GetFileSizeEx(input,&size)&&size.QuadPart<=(64<<10),L"压缩包的 Windows 来源标记异常。");
  if(!size.QuadPart)continue;
  auto zone=count==1?0u:GetPrivateProfileIntW(L"ZoneTransfer",L"ZoneId",0,path.c_str());
  if(zone>4)zone=0;
  if(!mark.empty()&&zone<=highest)continue;
  mark.resize(size_t(size.QuadPart));readExact(input,mark.data(),DWORD(mark.size()));
  highest=zone;
  if(highest==4)break;
 }
 return mark;
}

inline void write(const P& file,string_view mark){
 // 写入流会改变文件时间。固定原文件并拒绝链接，写完后恢复时间和只读属性。
 constexpr auto failed=L"无法保存 Windows 来源标记，已停止解压。请检查目标目录的权限和可用空间。";
 Handle base(CreateFileW(file.c_str(),FILE_READ_ATTRIBUTES|FILE_WRITE_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
                         nullptr,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 BY_HANDLE_FILE_INFORMATION info{};
 check(base.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(base,&info)&&info.nNumberOfLinks==1&&
       !(info.dwFileAttributes&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)),failed);
 auto path=streamPath(file);
 bool readonly=info.dwFileAttributes&FILE_ATTRIBUTE_READONLY;
 FILE_BASIC_INFO attrs{};
 if(readonly){
  attrs.FileAttributes=info.dwFileAttributes&~FILE_ATTRIBUTE_READONLY;
  if(!attrs.FileAttributes)attrs.FileAttributes=FILE_ATTRIBUTE_NORMAL;
  check(SetFileInformationByHandle(base,FileBasicInfo,&attrs,sizeof(attrs)),failed);
 }
 Handle out(CreateFileW(path.c_str(),GENERIC_WRITE,FILE_SHARE_READ,nullptr,OPEN_ALWAYS,FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 DWORD n=0;
 bool written=out.h!=INVALID_HANDLE_VALUE&&WriteFile(out,mark.data(),DWORD(mark.size()),&n,nullptr)&&
              n==mark.size()&&SetEndOfFile(out);
 out.close();
 if(readonly)attrs.FileAttributes=info.dwFileAttributes;
 memcpy(&attrs.LastWriteTime,&info.ftLastWriteTime,sizeof(FILETIME));
 check(SetFileInformationByHandle(base,FileBasicInfo,&attrs,sizeof(attrs))&&written,failed);
}

inline void apply(const P& root,string_view mark){
 if(mark.empty())return;
 Handle folder(CreateFileW(root.c_str(),FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,
                           OPEN_EXISTING,FILE_FLAG_BACKUP_SEMANTICS|FILE_FLAG_OPEN_REPARSE_POINT,nullptr));
 BY_HANDLE_FILE_INFORMATION info{};
 check(folder.h!=INVALID_HANDLE_VALUE&&GetFileInformationByHandle(folder,&info)&&
       (info.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&!(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT),
       L"解压临时目录异常。");
 DWORD flags=0;
 // FAT/exFAT 等不支持命名流。支持命名流的卷上，写入失败不能发布无标记的文件。
 if(GetVolumeInformationByHandleW(folder,nullptr,0,nullptr,nullptr,&flags,nullptr,0)&&!(flags&FILE_NAMED_STREAMS))return;
 // 本地低寻道开销的磁盘才并行写入，保留小目录和未知设备的串行路径。
 vector<P> files;
 unsigned count=0;
 auto flush=[&]{
  if(!count)count=files.size()>=256&&zipFastSeek(root)?
    min(4u,fengzip::workerCount(files.size(),1,requestedThreads)):1u;
  fileBatch(files,count,[&](const P& file){checkpoint();write(file,mark);});
  files.clear();
 };
 for(auto& entry:fs::recursive_directory_iterator(root)){
  checkpoint();
  auto attr=GetFileAttributesW(entry.path().c_str());
  check(attr!=INVALID_FILE_ATTRIBUTES&&!(attr&FILE_ATTRIBUTE_REPARSE_POINT),L"无法标记文件或发现链接。");
  if(attr&FILE_ATTRIBUTE_DIRECTORY)continue;
  files.push_back(entry.path());
  if(files.size()==2048)flush();
 }
 if(!files.empty())flush();
}
} // namespace motw
