// 与目标版本的 core.hpp 和 codecs-msvcrt.a 一起编译。只计时生成撤销清单，不移动或删除样本。
#include "core.hpp"
#include <iostream>
string_view resource(int){throw S(L"resource");}
int wmain(int argc,wchar_t** argv){
 if(argc!=3)return 2;
 try{
  P root=argv[1];
  auto start=chrono::steady_clock::now();
  undo::Session session(L"test.zip");
  undo::Pending pending(root,root.parent_path()/L"mock");
  const auto& items=session.record.items;
  double seconds=chrono::duration<double>(chrono::steady_clock::now()-start).count();
  if(session.disabled||items.size()!=stoull(argv[2]))return 3;
  U files=0,bytes=0;
  for(auto& item:items)if(!item.stamp.directory()){++files;bytes+=item.stamp.size;}
  cout<<seconds<<" "<<files<<" "<<bytes<<endl;
  session.disable();return 0;
 }catch(...){return 4;}
}
