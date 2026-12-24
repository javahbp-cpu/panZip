#include "core.hpp"
#include <iostream>
S failure(){return L"test error";}
#include "update.hpp"
#include "test_registry.hpp"
using namespace updates;
string loadFile(const P& path){
 ifstream f(path,ios::binary);check(f.good(),L"fixture missing");
 return string(istreambuf_iterator<char>(f),{});
}
template<class F>void reject(F fn){
 try{fn();}catch(const S&){return;}
 throw S(L"unexpected acceptance");
}
int wmain(int argc,wchar_t** argv){
 try{
  if(argc!=3)return 2;
  executable=fs::absolute(argv[0]);home=executable.parent_path();
  // 只读网络测试在隔离 HKCU 之前运行，保留系统中实际的用户代理设置。
  if(S(argv[1]).find(L"live.update")!=S::npos){
   auto live=fetch({1,5,0},[](S url,size_t cap){return download(url,cap,{});});
   check(live.data==loadFile(argv[2]),L"live download mismatch");cout<<"GitHub update PASS"<<endl;
  }
  TestRegistry isolated;
  check(enabled(),L"default disabled");enable(false);check(!enabled(),L"disable");enable(true);
  check(parse("1.10.0")>parse("1.9.9"),L"version order");
  for(auto tag:{"1.6","v1.6.0","1.6.0-rc","1.6.00","1.6.0.1"})reject([&]{parse(tag);});
  reject([]{split(L"http://github.com/x");});
  reject([]{split(L"https://github.com.invalid/x");});
  reject([]{split(L"https://github.com:8443/x");});
  if(S(argv[1])==L"--check-asset"){
   auto rel=verify(loadFile(argv[2]));
   Package sample{rel,download(S(releases)+L"v"+decode(rel.tag)+L"/panZip.exe",rel.size,{})};
   sample.validate();cout<<"GitHub asset PASS"<<endl;return 0;
  }
  auto text=loadFile(argv[1]),app=loadFile(argv[2]);auto rel=verify(text);
  auto invalid=text;invalid.back()=invalid.back()=='0'?'1':'0';
  reject([&]{verify(invalid);});reject([&]{verify(text+"extra");});
  invalid=text;invalid[invalid.find('|')+1]='9';reject([&]{verify(invalid);});
  int calls=0;
  auto mock=[&](S url,size_t cap){
   ++calls;if(url==manifestUrl)return text;
   check(cap==app.size()&&url==S(releases)+L"v"+decode(rel.tag)+L"/panZip.exe",L"download route");return app;
  };
  check(fetch(parse(rel.tag),mock).data.empty()&&fetch({99,0,0},mock).data.empty()&&calls==2,L"downgrade");
  auto pkg=fetch({1,5,0},mock);pkg.validate();
  pkg.data.back()^=1;reject([&]{pkg.validate();});pkg.data.pop_back();reject([&]{pkg.validate();});
  cout<<"version, settings, HTTPS, signature, hash, truncation and no downgrade PASS"<<endl;
  checker.manual=false;checker.pkg=fetch({1,5,0},mock);
  enable(false);checker.close();check(!fs::exists(pending(home,rel.sha)),L"disabled update");
  enable(true);checker.close();
  cout<<"handoff started"<<endl;
  return 0;
 }catch(const S& e){cerr<<utf8(e)<<" ("<<GetLastError()<<")"<<endl;return 1;}
}
