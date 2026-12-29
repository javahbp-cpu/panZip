#pragma once
#include <algorithm>
#include <cstdint>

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
}
