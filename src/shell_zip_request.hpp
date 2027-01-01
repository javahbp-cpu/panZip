#pragma once
struct ZipDropRequest{
 P file,dir;
 vector<S> paths;
 fileIdentity::Stamp before;
 explicit ZipDropRequest(const vector<P>& files){
  check(menu::zipDropEnabled(),L"已关闭 ZIP 拖放。");
  check(files.size()>=2&&files.front().is_absolute()&&lower(files.front().extension().native())==L".zip",L"请拖到一个 ZIP 文件上。");
  file=files.front();dir=files[1].parent_path();
  for(size_t i=1;i<files.size();++i){
   auto& p=files[i];
   check(p.is_absolute()&&p.parent_path()==dir&&safePath(p.filename().native()),L"请从同一个文件夹拖入要添加的项目。");
   check(lower(p.native())!=lower(file.native()),L"不能把压缩包添加到自身。");
   paths.push_back(p.filename().native());
  }
  // 对话框打开时不锁住原包。确认后再次核对，防止另一个窗口已替换了它。
  Handle h(fileIdentity::open(file));
  try{before=fileIdentity::info(h,false);}
  catch(const S&){throw S(L"无法核对 ZIP 文件，请检查文件是否可读，且不是链接。");}
  check(!before.directory(),L"请拖到 ZIP 文件上。");
 }
 P add()const{
  check(menu::zipDropEnabled(),L"已关闭 ZIP 拖放。");
  auto a=inspect(file);
  check(a.sourceStamp&&before.same(*a.sourceStamp),L"压缩包已变化，请重新拖入。");
  check(a.zipComment.has_value(),L"仅支持拖到普通的单卷 ZIP 文件上。");
  return modify(a,Edit::Add,paths,dir);
 }
};
