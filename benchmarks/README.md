# 解压实测

Windows 11 x64 · Core Ultra 7 270K Plus · 31.3 GiB 可用物理内存。

![ZIP64、ZIP 和 7Z 解压用时对比](../assets/benchmark.svg)

下表统一用秒表示。

| Windows x64 | ZIP · 128 MiB | 7Z · 128 MiB | ZIP64 · 20.15 GiB |
| --- | ---: | ---: | ---: |
| panZip 1.8.2 | 0.074 s | 0.407 s | 58.65 s |
| Bandizip 8.03 Beta | 0.114 s | 0.530 s | 140.80 s |
| 7-Zip 26.06 | 0.346 s | 0.410 s | 167.10 s |
| WinRAR 7.30 | 0.324 s | 1.058 s | 202.95 s |

**2.0.0 单独复测**　同一大包用普通解压命令跑一轮，用时 **37.67 秒**，未使用断点续解。10,695 个文件的校验结果与原表一致。其中 8,297 个文件小于 1 MiB，合计只占解压后数据量的 3.8%。缓存和后台写盘会影响计时，前后两轮的差值不能直接当作版本提速幅度。[原始记录](./large-2.0.0.json)

同机同包，其他三款取首轮正式成绩，panZip 更新后单独跑一次。计时到进程退出，未强制刷盘。Windows 可能继续回写缓存。文件路径、大小与 SHA-256 均已核对，复核和清理不计时。

- **大包**含 10,695 个文件，源盘和目标盘是两块独立的 NVMe SSD。无解压预热。panZip 1.8.0 用时 152.78 秒，改用文件映射后为 120.75 秒，优先处理小文件后为 58.65 秒。[基准](./large-original.json) · [1.8.0](./large-1.8.0.json) · [中间版本](./large-mapped.json) · [1.8.2](./large.json)
- **小包**来自 256 个合成文件，ZIP 用 Deflate，7Z 用单个 LZMA2 固实块。在同一块 SATA 机械硬盘上测试，每项预热一次。[基准](./results-pre-zip64.json) · [1.8.0](./results-1.8.0.json) · [1.8.2](./results.json)

<details>
<summary>复测命令 / Reproduce</summary>

在仓库根目录准备 panZip.exe 和 build/7zip-26.06/7z.exe。大包未公开，请换成自己的可信 ZIP。只测 panZip 时，使用 `--panzip-only` 替代 Bandizip 和 WinRAR 的路径。

```powershell
python benchmarks/extract.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python benchmarks/large.py "E:/sample.zip" --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
```

First timed run on the same PC and archives. panZip was measured separately after optimization. Timing stops at process exit without forcing a disk flush. Output verification is separate. The large ZIP is private. Use your own trusted archive.

运行 `python benchmarks/chart.py` 可根据仓库中的计时记录重新生成中英文对比图。

</details>
