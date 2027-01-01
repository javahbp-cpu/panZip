#pragma once
#include "undo.hpp"
#include "motw.hpp"
namespace outputFiles {
// 解码字节数不包含写入来源标记、记录撤销信息和移动结果的时间。
inline atomic<const wchar_t*> phase=nullptr;
struct PhaseGuard{
 const wchar_t* previous=phase.load();
 ~PhaseGuard(){phase=previous;}
};
enum Decision{Cancel,Keep,Skip,Replace};
struct Conflict{
 P path;bool directory,canReplace;
 WIN32_FILE_ATTRIBUTE_DATA existing{},incoming{};
};
using Ask=function<Decision(const Conflict&)>;
inline bool attributes(const P& path,WIN32_FILE_ATTRIBUTE_DATA& info){
 return GetFileAttributesExW(path.c_str(),GetFileExInfoStandard,&info)!=FALSE;
}
inline bool ordinary(const WIN32_FILE_ATTRIBUTE_DATA& info){
 return !(info.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_READONLY));
}
inline U bytes(const WIN32_FILE_ATTRIBUTE_DATA& info){return (U(info.nFileSizeHigh)<<32)|info.nFileSizeLow;}
inline void space(U need,U available){
 auto usable=fengzip::writableBytes(available);
 if(need>usable)throw S(tr(L"磁盘空间不足\n需要 "))+sizeText(need)+tr(L"，扣除预留空间后可用 ")+sizeText(usable)+tr(L"。");
}
// 只折叠顶层连续同名且没有兄弟项的目录。显式指定输出结构或提取选中项时保留原路径。
inline P collapse(P from){
 while(fs::is_directory(from)){
  checkpoint();
  auto it=fs::directory_iterator(from);
  if(it==fs::directory_iterator{})break;
  P child=it->path();
  if(lower(child.filename().wstring())!=lower(from.filename().wstring())||
     ++it!=fs::directory_iterator{}||!fs::is_directory(child))break;
  from=std::move(child);
 }
 return from;
}
inline P save(const Archive& a,const P& from,P dest,const Ask& ask){
 bool folder=fs::is_directory(from);
 Conflict conflict{dest,folder,false};
 auto target=ask?ioPath(dest):P{};
 if(ask&&attributes(target,conflict.existing)){
  error_code ec;
  conflict.canReplace=!folder&&ordinary(conflict.existing)&&attributes(from,conflict.incoming)&&
   !fs::equivalent(target,a.file,ec)&&!ec&&!menu::part(dest).number;
  fileIdentity::Stamp original;
  if(undo::current&&conflict.canReplace){
   try{original=fileIdentity::snapshot(dest);}catch(const S&){conflict.canReplace=false;}
  }
  auto answer=ask(conflict);
  checkpoint();
  if(answer==Skip)return {};
  if(answer==Replace){
   // 确认时目标若已变化就停止，目录、链接和源包始终不允许覆盖。
   WIN32_FILE_ATTRIBUTE_DATA now{};
   check(conflict.canReplace&&attributes(target,now)&&ordinary(now)&&bytes(now)==bytes(conflict.existing)&&
         !CompareFileTime(&now.ftLastWriteTime,&conflict.existing.ftLastWriteTime)&&
         !CompareFileTime(&now.ftCreationTime,&conflict.existing.ftCreationTime)&&!fs::equivalent(target,a.file),
         L"目标文件已改变或不允许覆盖，请重新解压。");
   if(undo::current){
    undo::Pending pending(from,dest);
    auto backup=availableName(dest.parent_path(),dest.filename().native(),L".panZip.bak");
    // 两次移动都禁止覆盖，避免用户确认后新出现的文件被覆盖。
    Handle locked(fileIdentity::open(dest,true));
    check(locked.h!=INVALID_HANDLE_VALUE&&original.same(fileIdentity::info(locked)),L"目标文件已改变或正在使用。");
    check(undo::renameLocked(locked,backup),L"原件无法备份，已停止替换。");
    if(!MoveFileW(from.c_str(),target.c_str())){
     check(undo::renameLocked(locked,dest),L"替换未完成，原件保留在\n"+backup.native());
     throw S(L"替换未完成，原件已还原。");
    }
    locked.close();pending.commit(backup,original.created);
   }else check(MoveFileExW(from.c_str(),target.c_str(),MOVEFILE_REPLACE_EXISTING),L"无法替换文件，请检查文件是否正在使用。");
   return dest;
  }
  if(answer!=Keep){cancelTask=true;checkpoint();}
 }
 dest=uniqueName(dest,folder);
 undo::Pending pending(from,dest);
 check(MoveFileW(from.c_str(),ioPath(dest).c_str()),L"无法保存解压结果，请检查目标目录。");
 pending.commit();return dest;
}
} // namespace outputFiles
inline P publishTree(const Archive& a,const P& parent,const P& temp,string_view mark,menu::Action output,
                     const outputFiles::Ask& ask={},bool full=true){
 // 整棵暂存树（包括续解时复用的文件）先写入来源标记，再记录撤销信息或移动任一结果。
 outputFiles::PhaseGuard publishing;
 if(!mark.empty())outputFiles::phase=L"正在写入 Windows 来源标记…";
 motw::apply(temp,mark);
 outputFiles::phase=L"正在保存解压结果…";
 checkpoint();
 // 多个顶层项目会整体移动暂存目录，先释放目录枚举句柄。
 P from;bool single;
 {
  auto it=fs::directory_iterator(temp);check(it!=fs::directory_iterator{},L"压缩包中没有能提取的内容。");
  from=it->path();single=++it==fs::directory_iterator{};
 }
 if(output==menu::Here){
  vector<P> paths;for(auto& item:fs::directory_iterator(temp))paths.push_back(item.path());
  bool saved=false;
  for(auto& path:paths){
   checkpoint();
   if(!outputFiles::save(a,path,parent/path.filename(),ask).empty())saved=true;
  }
  return saved?parent:P{};
 }
 single=single&&output!=menu::Folder;
 auto name=single?from.filename():P(volumes::stem(a));
 if(!single)from=temp;
 else if(full)from=outputFiles::collapse(from);
 auto dest=outputFiles::save(a,from,parent/name,ask);
 // 续解工作区只允许移除本次产生的空外层目录。
 if(!dest.empty()&&from!=temp)
  for(P p=from.parent_path();p!=temp&&!p.empty();p=p.parent_path())if(!RemoveDirectoryW(p.c_str()))break;
 return dest;
}
