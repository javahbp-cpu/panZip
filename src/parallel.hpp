#pragma once
#include <algorithm>
#include <cstdint>
#include <thread>

namespace fengzip {
constexpr unsigned maxThreads=64;
inline unsigned workerCount(uint64_t files,uint64_t perWorker,unsigned requested=0,
                            unsigned cpus=std::thread::hardware_concurrency()){
 // 自动模式按逻辑处理器数调度，手工指定仍受文件数量和 2 GiB 总缓冲预算限制。
 uint64_t target=requested?requested:std::max(1u,cpus);
 uint64_t budget=(2048ull<<20)/std::max<uint64_t>(1,perWorker);
 return unsigned(std::min<uint64_t>({maxThreads,target,files,std::max<uint64_t>(1,budget)}));
}
}
