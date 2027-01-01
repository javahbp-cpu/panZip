#pragma once
struct Recovery{P path;size_t good=0,failed=0;};
inline void recoverEntries(const Archive& a,const P& root,Recovery& r){
 totalBytes=a.bytes;doneBytes=0;workers=1;
 // 只传入支持独立校验的条目。沙箱只写编号暂存文件，主进程给校验成功者分配名称。
 archiveNames::Names names;
 bool clashes=a.nameClashes||a.folderClashes;
 vector<const Entry*> list;
 for(auto& e:a.files){
  checkpoint();if(e.dir)continue;
  if(!zipSelection::byOffset(e)){++r.failed;continue;}
  if(clashes)names.reserve(e);
  list.push_back(&e);
 }
 if(list.empty())return;
 Stage pending(root.parent_path());
 vector<BYTE> state;
 decodeJob::run(a,list,pending.path,false,nullptr,nullptr,{decodeJob::Mode::Repair,nullptr,nullptr,&state});
 for(size_t i=0;i<list.size();++i){
  checkpoint();
  if(state[i]!=decodeJob::Hit){++r.failed;continue;}
  auto& e=*list[i];
  auto file=pending.path/to_wstring(&e-a.files.data());
  auto output=root/(clashes?names.assign(e):e.name);
  fs::create_directories(output.parent_path());
  check(fs::file_size(file)==e.size&&MoveFileW(file.c_str(),output.c_str()),L"无法保存已校验的文件。");
  ++r.good;
 }
}

Recovery repairZip(P file,P parent){
 check(lower(file.extension().wstring())==L".zip",L"仅处理 ZIP 文件。");
 // 中央目录损坏时，7-Zip 仍可能返回完整的本地文件头。仅接受逐文件校验成功的数据。
 file=ioPath(std::move(file));ArchiveLock source(file);
 // 编号后最长路径可能增加。暂存、遍历和清理始终使用同一种扩展路径。
 Recovery r;fs::create_directories(ioPath(parent));Stage scratch(extendedPath(parent));
 P root=scratch.path/L"recovered";fs::create_directory(root);
 string mark;
 {
  Archive a=inspectRaw(file,0,{},true);
  mark=motw::source(a);
  recoverEntries(a,root,r);
 } // 打包前释放目录、重名表和解码缓冲。
 check(r.good,L"没有找到能通过 CRC 校验的文件。");
 // 仅给要保存的修复包继承来源，不重复标记用来重新打包的临时文件。
 P result=scratch.path/L"result"/L"checked.zip";fs::create_directory(result.parent_path());
 // 过长的目录不能作为子进程工作目录。内置写入器使用绝对路径，再由独立引擎校验结果。
 vector<P> files;
 for(auto& item:fs::directory_iterator(root)){checkpoint();files.push_back(item.path());}
 check(!files.empty()&&zipWriter::create(files,result,3),L"无法创建修复包，请检查恢复文件的路径长度。");
 success(engine({L"t",L"-bso0",L"--",result.wstring()}));
 motw::apply(result.parent_path(),mark);
 r.path=availableName(parent,file.stem().native(),L".recover.zip");
 check(MoveFileW(result.c_str(),ioPath(r.path).c_str()),L"无法保存修复结果。");return r;
}
S archiveComment(const Archive& a){
 ArchiveLock source(a);
 if(a.zipComment)return *a.zipComment;
 if(a.native||a.tar||a.seven||a.rar)return {};
 // ZIPX 的文件列表由兼容引擎读取。直接读取尾部可保留 UTF-8 注释及原有换行。
 if(archiveNames::zipContainer(lower(a.file.extension().wstring()))&&a.diskSize>=22){
  decodeIO::Stream in(a.file);unsigned char end[22];U at=a.diskSize-22;S text;
  if(zipDirectory::readEnd(in,at,end,text)&&!text.empty())return text;
 }
 auto r=engine({L"l",L"-slt",L"-sccUTF-8",L"--",a.src().wstring()},false,{},96ull<<20,a.key);success(r);
 string text=r.data;erase(text,'\r');auto at=text.find("\nComment = ");auto past=text.find("\n----------\n");
 if(at==string::npos||at>past)return {};
 at+=11;if(text.substr(at,3)=="\n{\n"){at+=3;past=text.find("\n}\n",at);}else past=text.find('\n',at);
 return decode(text.substr(at,min<size_t>(past-at,65535)));
}
inline bool acceptsAddition(const Archive& a){
 auto ext=lower(a.file.extension().wstring());
 return (ext==L".zip"||ext==L".zipx"||ext==L".7z")&&!a.nameClashes&&a.cp==0&&!a.locked&&
         none_of(a.files.begin(),a.files.end(),[](auto& f){return f.enc;});
}
void editable(const Archive& a){
 S e=lower(a.file.extension().wstring());
 check(e==L".zip"||e==L".7z"||e==L".zipx",L"仅支持编辑 ZIP、ZIPX 或 7Z。");
 check(!a.nameClashes,L"压缩包中存在重名项，不能安全修改。请先提取需要的文件。");
 check(a.cp==0&&!a.locked&&none_of(a.files.begin(),a.files.end(),[](auto& x){return x.enc;}),L"仅支持自动编码下的未加密压缩包。");
 check(!a.files.empty()||!a.locked,L"请先打开压缩包。");
 check(fs::is_regular_file(a.file)&&!(GetFileAttributesW(a.file.c_str())&FILE_ATTRIBUTE_REPARSE_POINT),L"无法编辑链接。");
 check(a.diskSize==fs::file_size(a.file)&&a.modified==fs::last_write_time(a.file),L"压缩包已变化，请重新打开。");
}
enum class Edit{Add,Delete,Rename,Replace};
// 先逐项核对工作副本，再允许替换原包。不能只看用户点选的名称是否消失。
void verifyEdit(const Archive& before,const Archive& after,Edit op,const vector<S>& paths,
                const vector<zipWriter::File>* added=nullptr){
 constexpr auto mismatch=L"修改结果与预期不符，原文件未变。";
 map<wstring_view,const Entry*> remaining;
 for(auto& e:after.files){
  checkpoint();check(remaining.emplace(e.name,&e).second,mismatch);
 }
 auto consume=[&](wstring_view name,const Entry* original){
  auto it=remaining.find(name);check(it!=remaining.end(),mismatch);
  auto& item=*it->second;
  if(original)check(item.dir==original->dir&&item.size==original->size&&
    (!item.hasCrc||!original->hasCrc||item.crc==original->crc),mismatch);
  else check(!item.dir,mismatch);
  remaining.erase(it);
 };
 set<wstring_view> selected(paths.begin(),op==Edit::Rename?paths.begin()+1:paths.end()),folders;
 if(op==Edit::Delete||op==Edit::Rename)
  for(auto& e:before.files)if(e.dir&&selected.contains(e.name))folders.insert(e.name);
 for(auto& e:before.files){
  checkpoint();
  wstring_view name=e.name;
  bool chosen=selected.contains(name);
  if(!folders.empty())
   for(size_t i=0;!chosen&&(i=name.find(L'\\',i))!=S::npos;++i)chosen=folders.contains(name.substr(0,i));
  if(chosen&&op==Edit::Delete)continue;
  if(chosen&&op==Edit::Rename)consume(paths[1]+e.name.substr(paths[0].size()),&e);
  else consume(name,chosen&&op==Edit::Replace?nullptr:&e);
 }
 if(added){
  for(auto& item:*added){
   checkpoint();
   auto name=decode(item.name);bool dir=(item.attr&FILE_ATTRIBUTE_DIRECTORY)!=0;
   if(dir)name.pop_back();
   replace(name.begin(),name.end(),L'/',L'\\');
   auto pos=remaining.find(name);
   check(pos!=remaining.end()&&pos->second->dir==dir&&pos->second->size==item.size,mismatch);
   remaining.erase(pos);
  }
 }else if(op==Edit::Add)for(auto& path:paths)consume(path,nullptr);
 check(remaining.empty(),mismatch);
}
// 兼容引擎按工作目录下的相对路径添加文件。仅在进入包内子目录后才需要准备这棵目录树。
inline void stageAddition(const P& root,const vector<zipWriter::File>& items){
 U size=0;
 for(auto& item:items){
  check(item.size<=UINT64_MAX-size,L"文件总大小过大。");
  size+=item.size;
 }
 outputFiles::space(size,fs::space(root).available);
 totalBytes=size;doneBytes=0;workers=1;
 for(auto& item:items){
  checkpoint();
  auto file=ioPath(root/P(decode(item.name)).make_preferred());
  if(item.attr&FILE_ATTRIBUTE_DIRECTORY){fs::create_directories(file);continue;}
  fs::create_directories(file.parent_path());
  Handle out(CreateFileW(file.c_str(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_FLAG_SEQUENTIAL_SCAN,nullptr));
  check(out.h!=INVALID_HANDLE_VALUE,L"无法准备要添加的文件。");
  zipWriter::stream(item,[&](const unsigned char* data,DWORD n){
   DWORD written=0;
   check(WriteFile(out,data,n,&written,nullptr)&&written==n,L"临时文件写入失败，请检查可用空间。");
   doneBytes+=n;
  });
  check(SetFileTime(out,nullptr,nullptr,&item.stamp),L"无法保留文件的修改时间。");
 }
 workers=0;
}
P modify(const Archive& a,Edit op,vector<S> paths,P cwd={},const S& folder={}){
 ArchiveLock source(a);
 editable(a);check(!paths.empty(),L"未选择文件。");check(op!=Edit::Rename||paths.size()==2,L"重命名需要源文件和目标名。");
 const bool rename=op==Edit::Rename;
 if(!folder.empty()){
  auto name=folder.substr(0,folder.size()-1);
  check(op==Edit::Add&&folder.back()==L'\\'&&safePath(name)&&
        any_of(a.files.begin(),a.files.end(),[&](auto& e){return (e.dir&&e.name==name)||e.name.starts_with(folder);}),
        L"找不到要添加到的文件夹，请重新打开压缩包。");
 }
 const S oldDir=rename?paths[0]+L"\\":S{},newDir=rename?lower(paths[1])+L"\\":S{};
 set<S> names;
 for(auto& e:a.files){
  checkpoint();auto key=lower(e.name);
  // 即使没有单独的目录条目，也不能把另一个目录的内容合并到改名后的路径中。
  if(rename&&key.starts_with(newDir))check(e.name.starts_with(oldDir),L"包中已有同名目录。");
  check(names.insert(std::move(key)).second,L"压缩包中存在重名项，不能安全修改。");
 }
 for(size_t i=0;i<paths.size();i++){
  auto& path=paths[i];check(safePath(path),L"无效名称。");auto key=lower(folder+path);bool exists=names.contains(key);
  if(op==Edit::Add){
   auto prefix=key+L"\\";auto it=names.lower_bound(prefix);
   check(!exists&&(it==names.end()||!it->starts_with(prefix)),L"包中已有同名文件或目录。");
  }
  else if(rename&&i==1)check(!exists||key==lower(paths[0]),L"包中已有同名文件。");
  else check(exists,L"所选文件不存在。");
  if(op==Edit::Replace)check(fs::is_regular_file(cwd/path)&&!fs::equivalent(cwd/path,a.file),L"请选择普通文件。");
 }
 names.clear();
 vector<zipWriter::File> added;
 unique_ptr<Stage> nested;
 if(op==Edit::Add){
  vector<P> sources;
  for(auto& path:paths){
   check(P(path).filename()==P(path),L"请选择同一目录中的文件。");
   sources.push_back(cwd/path);
  }
  // 复用打包时的目录与链接检查，先取得整棵树的预期清单，再创建工作副本。
  fengzip::DirectoryBudget budget{fengzip::zipEntries,fengzip::zipDirectoryBytes/sizeof(wchar_t)};
  check(zipWriter::collect(sources,added,&budget),L"添加的项目路径过长。");
  auto prefix=utf8(folder);replace(prefix.begin(),prefix.end(),'\\','/');
  for(auto& f:added){
   checkpoint();
   if(!(f.attr&FILE_ATTRIBUTE_DIRECTORY))check(!fs::equivalent(f.path,a.file),L"不能把压缩包添加到自身。");
   if(!folder.empty()){
    check(folder.size()<=budget.units&&prefix.size()+f.name.size()<=65535,L"添加后的路径过长。");
    budget.units-=folder.size();f.name=prefix+f.name;
   }
  }
  if(!folder.empty()){
   nested=make_unique<Stage>(fs::temp_directory_path(),folder.size()+256,true);
   stageAddition(nested->path,added);cwd=nested->path;
  }
 }
 P parent=a.file.parent_path();
 // 兼容引擎还会给工作副本追加临时后缀。不要让原包的长文件名挤占这段空间。
 Stage stage(parent,32);P copy=stage.path/(L"work"+a.file.extension().wstring());
 check(fs::copy_file(a.file,copy),L"无法创建工作副本。");checkpoint();
 // 没有文件修订号时，修改前还需核对副本中即将被删除或覆盖的条目。
 if(!a.sourceStamp||!a.sourceStamp->revision)verifyEdit(a,inspect(copy),Edit::Add,{});
 S command=op==Edit::Rename?L"rn":op==Edit::Delete?L"d":L"a";
 vector<S> args={command,L"-spd",L"-ssc",L"-bso0",L"-bsp0"};
 // 仅给已核对的相对路径保留父目录，否则引擎默认把最后一级放到根目录。
 if(nested)args.push_back(L"-spf2");
 args.insert(args.end(),{L"--",copy.wstring()});
 for(auto& s:paths)args.push_back(nested?folder+s:op==Edit::Add?L".\\"+s:s);
 success(engine(std::move(args),false,cwd));checkpoint();
 nested.reset();
 auto verify=inspect(copy);
 success(engine({L"t",L"-bso0",L"--",copy.wstring()}));
 verifyEdit(a,verify,op,paths,op==Edit::Add?&added:nullptr);
 // 写回前再次核对版本，原文件以独立备份保留。
 checkpoint();editable(a);
 P backup=availableName(parent,a.file.filename().native(),L".bak");
 source.file.close(); // ReplaceFileW 需要删除原文件的权限。
 check(ReplaceFileW(a.file.c_str(),copy.c_str(),ioPath(backup).c_str(),0,nullptr,nullptr),L"未能替换原包，请检查文件占用。\n"+backup.wstring());
 return backup;
}
P replaceText(const Archive& a,S name,const string& data){
 editable(a);check(safePath(name),L"文件名非法");Stage edit(fs::temp_directory_path(),name.size(),true);auto file=edit.path/name;
 fs::create_directories(file.parent_path());ofstream out(file,ios::binary);out.write(data.data(),data.size());out.close();
 check(out.good(),L"无法保存临时文本。");return modify(a,Edit::Replace,{name},edit.path);
}
