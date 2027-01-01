#pragma once
namespace volumes {
inline P first(const P& file){
 if(menu::legacyRarPart(file)){P head=file;return head.replace_extension(L".rar");}
 auto part=menu::part(file);
 // part10.rar 可能来自 part01.rar 或 part1.rar，优先采用目录中实际存在的首卷。
 if(!part.tail.empty()&&part.width==1&&part.number>=10){
  auto digits=to_wstring(part.number).size();
  for(unsigned width=1;width<=digits;++width){
   part.width=width;
   auto candidate=file.parent_path()/part.name(1);
   if(GetFileAttributesW(candidate.c_str())!=INVALID_FILE_ATTRIBUTES)return candidate;
  }
  part.width=1;
 }
 return part.number?file.parent_path()/part.name(1):file;
}
inline vector<P> group(const vector<P>& paths){
 set<S> seen;vector<P> result;
 for(auto& path:paths){
  auto file=first(path);
  if(seen.insert(lower(file.wstring())).second)result.push_back(file);
 }
 return result;
}
inline P resolve(const P& file,unsigned* count=nullptr){
 if(menu::legacyRarPart(file))return first(file);
 auto requested=menu::part(file);
 if(!requested.number)return file;
 auto start=first(file);
 auto part=menu::part(start);
 // 只在工作线程检查同一组卷。单次枚举即可找出中间缺卷，末卷截断仍由解码器校验。
 set<unsigned> found;
 auto mask=file.parent_path()/(part.prefix+L"*"+part.tail);
 WIN32_FIND_DATAW entry{};
 struct Find{HANDLE h;~Find(){if(h!=INVALID_HANDLE_VALUE)FindClose(h);}} scan{FindFirstFileW(mask.c_str(),&entry)};
 if(scan.h!=INVALID_HANDLE_VALUE){
  do{
   checkpoint();
   auto other=menu::part(entry.cFileName);
   if(!other.number||lower(part.name(other.number))!=lower(entry.cFileName))continue;
   check(!(entry.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),L"分卷不能是文件夹或链接。");
   found.insert(other.number);
  }while(FindNextFileW(scan.h,&entry));
  check(GetLastError()==ERROR_NO_MORE_FILES,L"无法检查分卷，请检查目录权限。");
 }else check(GetLastError()==ERROR_FILE_NOT_FOUND,L"无法查看分卷所在目录。");
 unsigned expected=1;
 for(auto n:found){if(n!=expected)break;++expected;}
 if(found.empty()||expected<=max(requested.number,*found.rbegin()))
  throw S(tr(L"缺少分卷 "))+part.name(expected)+tr(L"\n请把所有分卷放在同一个文件夹再试。");
 if(count)*count=unsigned(found.size());
 return start;
}
inline S stem(const Archive& a){
 auto part=menu::part(a.file);
 auto name=a.file.stem().wstring();
 if(part.number)name=part.prefix.substr(0,part.prefix.size()-(part.tail.empty()?1:5));
 if(part.number&&part.tail.empty())name=P(name).stem().wstring();
 if((a.inner||a.tar)&&lower(name).ends_with(L".tar"))name.resize(name.size()-4);
 return safePath(name)?name:L"解压结果";
}
} // namespace volumes
