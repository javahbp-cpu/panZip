#pragma once
#include "nested_extract.hpp"
inline void testNestedExtract(const P& root){
 Stage stage(root);
 auto dir=stage.path,out=dir/L"解压",note=dir/L"说明.txt",wrapped=dir/L"仅有内包";
 fs::create_directory(wrapped);
 ofstream(note)<<"hello";
 auto first=pack({note},dir/L"资料.zip");
 pack({first},wrapped/L"资料.7z");
 auto outer=pack({wrapped},dir/L"外层.zip");
 string mark="[ZoneTransfer]\r\nZoneId=3\r\n";
 motw::write(outer,mark);
 auto source=inspect(outer);
 auto same=[&]{ArchiveLock lock(source);};
 P saved;
 {
  undo::Session session(outer.filename().native());
  saved=nestedExtract::run(source,out);
  check(saved==out/note.filename()&&fs::file_size(saved)==5,L"ZIP / directory / 7Z / ZIP / file");
  ifstream origin(P(motw::streamPath(saved)),ios::binary);
  check(string(istreambuf_iterator<char>(origin),{})==mark,L"nested source mark");
  check(session.record.items.size()==1&&session.record.items[0].dest==saved,L"only final result can be undone");
 }
 auto undone=undo::apply(localData::load(undo::journal()));
 check(undone.removed==1&&!fs::exists(saved),L"undo final file");
 same();
 {
  Stage temporary(dir,32,true);
  auto copy=temporary.path/first.filename();
  fs::copy_file(first,copy);
  check(SetFileAttributesW(copy.c_str(),FILE_ATTRIBUTE_READONLY),L"set readonly on private copy");
  nestedExtract::openChild(copy,fs::file_size(first));
  check(!(GetFileAttributesW(copy.c_str())&FILE_ATTRIBUTE_READONLY),L"private stage can remove readonly child");
 }
 auto collision=wrapped/L"原包.zipx";
 ofstream(collision)<<"saved";
 auto payload=pack({collision},dir/L"单文件.zip");
 auto original=inspect(pack({payload},dir/collision.filename()));
 bool warned=false;
 auto renamed=nestedExtract::run(original,dir,[&](const outputFiles::Conflict& c){
  warned=!c.canReplace&&c.path==original.file;
  return outputFiles::Replace;
 });
 check(warned&&renamed!=original.file&&fs::file_size(renamed)==5,L"keep original even on replace");
 {ArchiveLock lock(original);}
 auto mixed=pack({first,note},dir/L"混合.zip");
 auto folder=nestedExtract::run(inspect(mixed),out);
 check(fs::file_size(folder/first.filename())==fs::file_size(first)&&fs::file_size(folder/note.filename())==5,L"preserve mixed content");
 auto rar=home/L"v11/test_read_format_rar5_stored.rar";
 auto result=nestedExtract::run(inspect(pack({rar},dir/L"含 RAR.zip")),out);
 check(fs::is_regular_file(result)&&result.filename()==P(inspect(rar).files.at(0).name).filename(),L"nested RAR");
 auto reject=[&](const Archive& a){
  bool failed=false;
  try{nestedExtract::run(a,dir/L"未发布");}catch(const S&){failed=true;}catch(const exception&){failed=true;}
  check(failed&&!fs::exists(dir/L"未发布"),L"unsafe chain left output");
 };
 auto invalid=inspect(first);
 invalid.files.at(0).size=nestedExtract::maxBytes+1;reject(invalid);
 invalid.files.at(0).size=5;invalid.files.at(0).link=true;reject(invalid);
 invalid.files.at(0).link=false;invalid.files.at(0).name=L"..\\escape.zip";reject(invalid);
 invalid.files.at(0).name=L"part.part02.rar";
 check(!nestedExtract::child(invalid),L"never follow a volume");
 invalid.files.at(0).name=L"one.zip";
 invalid.files.emplace_back().name=L"empty";invalid.files.back().dir=true;
 check(!nestedExtract::child(invalid),L"preserve unrelated empty folder");
 auto fake=dir/L"伪装.zip";ofstream(fake)<<"not an archive";
 reject(inspect(pack({fake},dir/L"伪装文件.zip")));
 auto suspect=dir/L"照片.jpg.exe";ofstream(suspect)<<"text";
 auto tricky=pack({suspect},dir/L"核对.zip");
 reject(inspect(pack({tricky},dir/L"含可疑名称.zip")));
 auto chain=first;
 for(unsigned i=2;i<=nestedExtract::maxLayers;++i)chain=pack({chain},dir/(to_wstring(i)+L".zip"));
 check(fs::file_size(nestedExtract::run(inspect(chain),out))==5,L"exact depth limit");
 reject(inspect(pack({chain},dir/L"太多层.zip")));
 auto key=make_shared<Secret>();key->value=L"Nested-test-1";
 auto locked=pack({note},dir/L"有密码.7z",false,key);
 auto sealed=inspect(pack({locked},dir/L"密码外层.zip"));
 struct Restore{decltype(requestArchiveKey) saved=requestArchiveKey;~Restore(){requestArchiveKey=std::move(saved);}} restore;
 P prompt;
 requestArchiveKey=[&](const P& path){prompt=path;return Key{};};
 reject(sealed);
 check(prompt.filename()==locked.filename()&&!fs::exists(prompt.parent_path()),L"cancel inner password and clean stage");
 requestArchiveKey=[&](const P& path){prompt=path;return key;};
 auto opened=nestedExtract::run(sealed,dir/L"解锁后");
 check(fs::file_size(opened)==5&&prompt.filename()==locked.filename()&&!fs::exists(prompt.parent_path()),L"unlock inner archive");
 same();
 cout<<"Nested ZIP, 7Z, RAR, password, origin, undo, mixed content and limits PASS"<<endl;
}
