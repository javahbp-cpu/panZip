#pragma once
// 用可重复的可用空间序列模拟其他程序抢占磁盘，不在真盘制造空间不足。
inline void testSpaceGuard(){
 // 压缩包里一个长文件名就会让整棵暂存树切换到扩展路径，不能因此失去卷监测。
 auto here=fs::current_path(),extended=ioPath(here,MAX_PATH);
 wchar_t ordinary[MAX_PATH]{},prefixed[MAX_PATH]{};
 check(volumeRoot(here,ordinary)&&volumeRoot(extended,prefixed),L"query ZIP output volume");
 if(wcslen(ordinary)==3){
  check(!wcscmp(ordinary,prefixed)&&diskTasks::target(here)==diskTasks::target(extended),L"extended volume identity");
  ZipWritePacer normal,longPath;
  normal.start(here);longPath.start(extended);
  check(normal.monitored()==longPath.monitored()&&normal.fast==longPath.fast&&normal.sector==longPath.sector&&
        bool(normal.page)==bool(longPath.page),L"extended paths keep device type, alignment and monitoring");
 }
 constexpr U mib=1ull<<20;
 fengzip::SpaceBudget budget;
 U available=100*mib;
 unsigned samples=0;
 auto query=[&]{++samples;return available;};
 budget.start(available);
 for(int i=0;i<64;i++)check(budget.allow(mib,query),L"disk initial credit");
 available=mib-1;
 check(!budget.allow(1,query),L"disk dropped after 64 MiB");
 available=mib;
 check(budget.allow(mib,query,true,true),L"already allocated bytes");
 check(!budget.allow(1,query),L"reserve retained after allocation");
 check(budget.allow(0,query,false,true),L"exact disk reserve");
 --available;
 check(!budget.allow(0,query,false,true),L"final reserve check");
 available=100*mib;budget.start(available);samples=0;
 atomic_bool ok=true;
 vector<jthread> pool;
 for(int i=0;i<4;++i)pool.emplace_back([&]{
  for(int j=0;j<1024;++j)if(!budget.allow(4096,query))ok=false;
 });
 pool.clear();
 check(ok&&samples>=2&&samples<64,L"shared disk sampling");
 cout<<"Runtime disk checks, preallocation, concurrent samples and reserve PASS"<<endl;
}
