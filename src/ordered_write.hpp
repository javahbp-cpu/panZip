#pragma once
#include <condition_variable>

// 每个工作线程独享编码器。提交、按序写盘和取消统一在调用线程处理。
namespace orderedWrite {
using Byte=unsigned char;
using Buffer=vector<Byte>;
using Sink=deflateStream::Sink;
constexpr unsigned chunk=1u<<20;
template<class Codec,bool checksum=true> class Stream{
 struct Job{Buffer raw,packed;bool last=false,ready=false;};
 unsigned level,parallelism;
 Sink write;
 Buffer incoming;
 vector<Job> queue;
 mutex guard;condition_variable work,done;
 size_t sent=0,taken=0,written=0;
 bool stopping=false,finished=false;exception_ptr error;
 vector<jthread> threads;
 void worker(){
  try{
   Codec enc(level);
   for(;;){
    unique_lock lock(guard);
    work.wait(lock,[&]{return stopping||taken<sent;});
    if(stopping)return;
    auto& job=queue[taken++%queue.size()];lock.unlock();
    enc.encode(job.raw,job.last,job.packed);
    lock.lock();job.ready=true;lock.unlock();done.notify_one();
   }
  }catch(...){
   lock_guard lock(guard);if(!error)error=current_exception();
   stopping=true;work.notify_all();done.notify_all();
  }
 }
 void drain(){
  auto& job=queue[written%queue.size()];
  unique_lock lock(guard);done.wait(lock,[&]{return job.ready||error;});
  if(error)rethrow_exception(error);
  lock.unlock();checkpoint();write(job.packed.data(),DWORD(job.packed.size()));++written;
 }
 void submit(bool last){
  checkpoint();if constexpr(checksum)if(!incoming.empty())crc=libdeflate_crc32(crc,incoming.data(),incoming.size());
  if(!sent&&last){
   Codec enc(level);Buffer out;enc.encode(incoming,true,out);write(out.data(),DWORD(out.size()));return;
  }
  if(threads.empty()){
   // 固定数量的缓冲槽使内存与输入文件的大小无关。
   queue.resize(parallelism*2);
   for(unsigned i=0;i<parallelism;i++)threads.emplace_back([this]{worker();});
  }
  if(sent-written==queue.size())drain();
  unique_lock lock(guard);if(error)rethrow_exception(error);
  auto& job=queue[sent++%queue.size()];
  job.raw.swap(incoming);incoming.clear();job.last=last;job.ready=false;
  lock.unlock();work.notify_one();
 }
public:
 DWORD crc=0;U size=0;
 Stream(unsigned quality,Sink sink):level(quality),parallelism(quality?clamp(thread::hardware_concurrency()/2,1u,4u):1u),write(std::move(sink)){}
 Stream(const Stream&)=delete;
 ~Stream(){
  {lock_guard lock(guard);stopping=true;}
  work.notify_all();threads.clear();
 }
 void feed(const void* bytes,size_t n){
  check(!finished,L"压缩流已经关闭。");
  auto data=static_cast<const Byte*>(bytes);
  while(n){
   if(incoming.size()==chunk)submit(false);
   auto amount=min<size_t>(n,chunk-incoming.size());
   if(incoming.capacity()<chunk)incoming.reserve(chunk);
   incoming.insert(incoming.end(),data,data+amount);size+=amount;data+=amount;n-=amount;
  }
 }
 void finish(){
  check(!finished,L"压缩流已经关闭。");finished=true;submit(true);
  while(written<sent)drain();
 }
};
} // namespace orderedWrite
