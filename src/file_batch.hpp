#pragma once
// 只并行处理一个有界批次，返回或抛出异常前，所有线程都已退出。
// 调用方拥有路径和结果数组，每个索引最多交给一个线程处理。
template<class File,class Process>
inline void fileBatch(const vector<File>& files,unsigned count,Process process){
 if(count<2||files.size()<256){
  for(const auto& file:files)process(file);
  return;
 }
 atomic_size_t next=0;atomic_bool failed=false;exception_ptr failure;
 auto worker=[&]{
  try{
   ZipBackground background(true);
   while(!failed){
    auto i=next++;if(i>=files.size())break;
    process(files[i]);
   }
  }catch(...){if(!failed.exchange(true))failure=current_exception();}
 };
 vector<jthread> threads;
 for(unsigned i=1;i<count;++i)threads.emplace_back(worker);
 worker();threads.clear();
 if(failure)rethrow_exception(failure);
}
