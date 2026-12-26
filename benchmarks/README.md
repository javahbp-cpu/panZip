# panZip 3.0.0 压缩与解压实测

![创建 ZIP、解压 ZIP、ZIP64 和固实 7Z 的耗时](../assets/benchmark.svg)

Windows 11 x64 · Core Ultra 7 270K Plus · 24 个逻辑处理器 · 两块 NVMe SSD

3.0.0 用同一批样本复测。其他三款软件沿用这台电脑上各自的首次计时。每项取一次，从启动进程计到退出，校验文件另计。20.15 GiB 的 ZIP64 在两块 SSD 之间解压，包含 10,695 个文件和 387 个目录。

## 解压时，别的程序读盘要等多久？

每隔约 100 毫秒，测试程序从目标盘上另一份文件读取 4 KiB，绕过系统缓存。P95 表示 95% 的读取在这个时间内完成。

| 读取 4 KiB | 中位数 | P95 | 超过 100 毫秒 |
| --- | ---: | ---: | ---: |
| 解压前 10 秒 | 0.39 毫秒 | 0.67 毫秒 | 0 / 93 |
| 解压中 | 2.54 毫秒 | 27.17 毫秒 | 21 / 1,234 |
| 退出后 0–10 秒 | 0.45 毫秒 | 0.83 毫秒 | 0 / 92 |
| 退出后 10–20 秒 | 0.46 毫秒 | 0.78 毫秒 | 0 / 93 |

panZip 解压用时 **138.78 秒**，峰值提交内存 **140.93 MiB**，峰值工作集 **147.55 MiB**。解压中最长一次读取等待 1.13 秒。这里测的是磁盘响应，桌面操作还受后台任务等因素影响。

<a id="pack"></a>

## 默认设置下的 ZIP 大小

| 128 MiB，256 个文件 | 压缩后 |
| --- | ---: |
| panZip 3.0.0 | 45.30 MiB |
| Bandizip 8.03 Beta | 45.47 MiB |
| 7-Zip 26.06 | 43.21 MiB |
| WinRAR 7.30 | 45.33 MiB |

## 原始记录

| 测试 | panZip 3.0.0 | 同机对照 |
| --- | --- | --- |
| 创建 ZIP | [256 个文件](./pack-3.0.0.json) | [Bandizip、7-Zip](./pack-2.1.0.json) · [WinRAR](./pack-winrar-7.30.json) |
| 解压 ZIP 和固实 7Z | [128 MiB](./results-3.0.0-release.json) | [三款软件](./results-pre-zip64.json) |
| 解压 ZIP64 | [20.15 GiB](./large-3.0.0-release.json) · [读盘延迟与内存](./responsiveness-3.0.0.json) | [三款软件](./large-original.json) |

<details>
<summary>复测方法 / Reproduce</summary>

小样本由固定种子 170 生成，混合随机字节、重复块和文本记录。各项预热一次。解压使用 Deflate ZIP 和单个 LZMA2 固实块的 7Z。压缩时各用默认设置。核对输出的相对路径、文件大小和 SHA-256。大包另核对 CRC32，未强制刷盘。原包不公开，复测时请换成自己的可信 ZIP。

在仓库根目录使用 Python 3.9 或更新版本运行，按实际位置修改工具路径。`--work` 指向有足够空间的本地目标盘。每次请指定新的输出文件。

```powershell
python -B benchmarks/pack.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python -B benchmarks/extract.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python -B benchmarks/large.py "E:/sample.zip" --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
```

只测 panZip 并记录读盘延迟时，运行下面这条命令。探测文件位于目标卷，大小为 8 MiB。每次向后跨 701 个 4 KiB 块，按文件大小循环。P95 取排序后的第 ⌈0.95 × 样本数⌉ 个值。其他三款软件的历史记录没有附加读盘探测。

```powershell
python -B benchmarks/large.py "E:/sample.zip" --panzip-only --work "$env:TEMP" --output build/panzip-time.json --responsiveness build/panzip-latency.json
```

Run from the repository root with Python 3.9+ on Windows. Replace the program and archive paths with your own. The chart uses each tool's first timed run on the same PC and inputs. Only panZip was rerun for this release. Its large ZIP test includes an uncached 4 KiB read probe on the destination volume roughly every 100 ms. Verification runs separately. The original large archive is private. Cache state and background load may vary between runs.

运行 `python -B benchmarks/chart.py`，可以核对样本、输出清单和发布程序的摘要，并重新生成中英文图表。

</details>
