#pragma once
#include <algorithm>
#include <cstdint>
#include <mutex>
#include <chrono>

namespace fengzip {
// 条目及完整路径分别计数，空文件和目录也占用目录内存。
struct DirectoryBudget{
 std::uint64_t entries,units;
 bool take(std::uint64_t length){
  if(!entries||length>units)return false;
  --entries;units-=length;return true;
 }
};
constexpr std::uint64_t zipEntries=524288;
constexpr std::uint64_t zipDirectoryBytes=64ull<<20;
// 按可用空间留出 1% 给文件系统和其他应用，最多预留 512 MiB。
constexpr std::uint64_t writableBytes(std::uint64_t available){
 return available-std::min<std::uint64_t>(available/100,512ull<<20);
}

// 同一任务的写线程共用采样进度。按启动时的可用空间固定预留量，避免越写越少。
class SpaceBudget {
 using U=std::uint64_t;
 using Clock=std::chrono::steady_clock;
 std::mutex guard;
 U floor=0,credit=0,spare=0;
 Clock::time_point next{};
 unsigned calls=0;
 void reset(U available){
  spare=available-floor;
  credit=64ull<<20;
  next=Clock::now()+std::chrono::milliseconds(250);
  calls=0;
 }
public:
 void start(U available){
  floor=available-writableBytes(available);
  reset(available);
 }
 template<class Query> bool allow(U bytes,Query query,bool allocated=false,bool force=false){
  std::lock_guard<std::mutex> lock(guard);
  // 为已预分配的文件写数据时只检查预留量，不能再扣一次文件大小。
  if(force||bytes>credit||(!allocated&&bytes>spare)||++calls>=2048||Clock::now()>=next){
   U available=query();
   if(available<floor||(!allocated&&bytes>available-floor))return false;
   reset(available);
  }
  if(!allocated)spare-=bytes;
  credit-=std::min(credit,bytes);
  return true;
 }
};
}
