#pragma once
#include <condition_variable>

// 大包解压时给前台应用留出 CPU 时间，离开工作线程时恢复优先级。
struct ZipBackground {
 int previous;
 bool active;
 explicit ZipBackground(bool enable):previous(enable?GetThreadPriority(GetCurrentThread()):THREAD_PRIORITY_IDLE),
  active(previous!=THREAD_PRIORITY_ERROR_RETURN&&previous>THREAD_PRIORITY_BELOW_NORMAL&&
         SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL)){}
 ~ZipBackground(){if(active)SetThreadPriority(GetCurrentThread(),previous);}
};
// 解码和写盘各用一个线程。写线程确认完成后才复用相应缓冲区。
template<size_t chunk,class Produce,class Consume>
void streamFilePipeline(const Produce& produce,const Consume& consume,bool background,
                        const auto& poll,const auto& fail){
 constexpr size_t slots=(2u<<20)/chunk;
 static_assert(slots>=2);
 // 同步直写可以直接使用页对齐的整块，不再经写线程中转。
 constexpr size_t alignment=4096;
 auto storage=make_unique_for_overwrite<unsigned char[]>(chunk*slots+alignment-1);
 void* start=storage.get();size_t available=chunk*slots+alignment-1;
 auto buffer=static_cast<unsigned char*>(std::align(alignment,chunk*slots,start,available));
 array<size_t,slots> sizes{},files{};
 mutex guard;condition_variable ready,space;
 size_t sent=0,taken=0;bool finished=false;exception_ptr error;
 jthread writer([&]{
  ZipBackground priority(background);
  try{
   for(;;){
    unique_lock lock(guard);
    ready.wait(lock,[&]{return finished||taken!=sent;});
    if(taken==sent)return;
    size_t slot=taken%slots;
    lock.unlock();
    consume(files[slot],buffer+slot*chunk,sizes[slot]);
    lock.lock();++taken;lock.unlock();space.notify_one();
   }
  }catch(...){
   auto cause=current_exception();fail(cause);
   lock_guard lock(guard);error=cause;space.notify_one();
  }
 });
 size_t used=0;
 auto publish=[&]{
  {lock_guard lock(guard);sizes[sent%slots]=used;++sent;used=0;}
  ready.notify_one();
 };
 auto stop=[&]{
  {lock_guard lock(guard);finished=true;}
  ready.notify_one();writer.join();
 };
 try{
  produce([&](size_t file,const unsigned char* data,size_t n){
   poll();
   // 连续解压多个文件时，换文件前必须交出前一个文件的尾块。
   if(used&&files[sent%slots]!=file)publish();
   while(n){
    if(!used){
     unique_lock lock(guard);space.wait(lock,[&]{return error||sent-taken<slots;});
     if(error)rethrow_exception(error);
     files[sent%slots]=file;
    }
    size_t len=min(n,chunk-used);
    memcpy(buffer+sent%slots*chunk+used,data,len);
    used+=len;data+=len;n-=len;
    if(used==chunk)publish();
   }
  });
  if(used)publish();
 }catch(...){fail(current_exception());stop();throw;}
 stop();if(error)rethrow_exception(error);
}
template<size_t chunk,class Produce,class Consume>
void streamPipeline(const Produce& produce,const Consume& consume,bool background){
 streamFilePipeline<chunk>([&](const auto& send){
  produce([&](const unsigned char* data,size_t n){send(0,data,n);});
 },[&](size_t,const unsigned char* data,size_t n){consume(data,n);},background,checkpoint,[](exception_ptr){});
}
