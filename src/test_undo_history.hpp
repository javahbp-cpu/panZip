#pragma once
struct IsolatedUndoHistory{
 Stage dir;
 P previous;
 explicit IsolatedUndoHistory(const P& root):dir(root),previous(exchange(localData::storage(),dir.path/L"state")){}
 ~IsolatedUndoHistory(){localData::storage()=std::move(previous);}
};
void testUndoHistory(const P& root){
 IsolatedUndoHistory isolated(root);
 auto here=undo::recordPath(isolated.dir.path);
 auto recent=[](){return localData::load(undo::journal());};
 auto path=[&](int n){return here/(to_wstring(n)+L".txt");};
 auto create=[&](int n){
  auto file=path(n);ofstream(file)<<n;
  undo::Pending pending(file,file);pending.commit();
 };
 // 先写入 3.11 的单条记录，添加新任务再撤销，应原样回到旧记录。
 ofstream(path(0))<<0;
 undo::Record original{L"legacy.zip",{{path(0),undo::snapshot(path(0))}}};
 auto legacy=original.encode();localData::save(undo::journal(),legacy);
 auto add=[&](int n){
  undo::Session log(to_wstring(n)+L".zip");create(n);
  check(log.finish()&&!log.finish(),L"record once");
 };
 add(1);auto first=recent();
 check(undo::history(first).size()==2&&undo::Record::decode(first).archive==L"1.zip",L"history migration");
 auto bad=first;bad.pop_back();
 bool rejected=false;
 try{undo::Record::decode(bad);}catch(const S&){rejected=true;}
 check(rejected,L"reject truncated undo history");
 rejected=false;
 try{undo::apply(legacy);}catch(const S&){rejected=true;}
 check(rejected&&fs::exists(path(0))&&recent()==first,L"stale history confirmation");
 cancelTask=true;bool stopped=false;
 try{undo::apply(first);}catch(const S&){stopped=true;}
 cancelTask=false;
 check(stopped&&recent()==first&&fs::exists(path(1)),L"cancel undo keeps history");
 undo::apply(first,true);
 check(recent()==legacy&&fs::exists(path(1)),L"forget newest preserves old entries and output");
 for(int n=2;n<=6;++n)add(n);
 check(undo::history(recent()).size()==5,L"keep five");
 ofstream(path(4))<<"edited";
 for(int n=6;n>=2;--n){
  auto data=recent();
  check(undo::Record::decode(data).archive==to_wstring(n)+L".zip",L"newest first");
  auto result=undo::apply(data);
  check(n==4?result.kept==1&&fs::exists(path(n)):result.removed==1&&!fs::exists(path(n)),L"history honors edits");
 }
 check(recent().empty()&&fs::exists(path(0)),L"eviction never deletes output");
 undo::Batch batch;batch.record.archive=L"batch";
 for(int n:{7,8}){
  jthread worker([&,n]{undo::Session session(batch);create(n);});
  worker.join();
  check(recent().empty(),L"defer history until all jobs finish");
 }
 check(batch.save()&&!batch.save()&&undo::apply(recent()).removed==2&&recent().empty(),L"group workers in one undo");
 {
  undo::Batch invalid;
  {undo::Session log(invalid);create(9);}
  {undo::Session log(invalid);log.disable();}
  check(!invalid.save()&&recent().empty()&&fs::exists(path(9)),L"unsafe job disables entire group");
 }
 {
  vector<jthread> writers;
  atomic<int> failed=0;
  for(int n=10;n<15;++n)writers.emplace_back([&,n]{try{add(n);}catch(...){++failed;}});
  writers.clear();
  check(!failed&&undo::history(recent()).size()==5,L"concurrent history writers");
 }
 for(int n=10;n<15;++n)check(undo::apply(recent()).removed==1,L"undo concurrent records");
 check(recent().empty(),L"drain history");
 cout<<"Undo history: legacy, five, stale, forgot, cancel, edited, grouped and concurrent PASS"<<endl;
}
