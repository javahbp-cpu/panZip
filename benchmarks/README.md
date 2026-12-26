# panZip 3.1.0 开发版压缩与解压实测

## 20.15 GiB ZIP64 写盘复测

同一台电脑，同一个 ZIP64 包，含 10,695 个文件和 387 个目录。3.0.1 沿用此前的一次实测，当前开发版用同一个 EXE 跑了三次。

| 测试 | 3.0.1 | 开发版第 1 次 | 第 2 次 | 第 3 次 |
| --- | ---: | ---: | ---: | ---: |
| 解压用时 | 157.86 秒 | 153.60 秒 | 149.82 秒 | 158.50 秒 |
| 读盘超过 100 毫秒 | 86 / 1,406 | 42 / 1,399 | 83 / 1,334 | 80 / 1,427 |
| 读盘等待中位数 | 4.50 毫秒 | 3.73 毫秒 | 3.03 毫秒 | 4.76 毫秒 |
| P95 | 112.17 毫秒 | 78.23 毫秒 | 110.48 毫秒 | 102.97 毫秒 |
| P99 | 209.11 毫秒 | 132.77 毫秒 | 190.15 毫秒 | 177.27 毫秒 |
| 最长一次等待 | 325.84 毫秒 | 210.99 毫秒 | 431.72 毫秒 | 299.45 毫秒 |
| 峰值工作集 | 149.43 MiB | 85.20 MiB | 90.46 MiB | 86.29 MiB |

开发版解压用时中位数 **153.60 秒**。三轮合计 4,160 次读盘，4.93% 超过 100 毫秒，最长 431.72 毫秒。每轮退出后再测 20 秒，共 555 次，最长 5.13 毫秒。

队列装不下整份压缩输入时，panZip 可以分块读取，校验完这个文件再写盘。在能获取对齐信息的 SSD 上，程序按物理扇区补齐尾块，写完恢复原文件长度。各轮文件清单、CRC32 和 SHA-256 校验通过。

[3.0.1 读盘记录](./responsiveness-3.0.1.json) · [开发版各轮数据](./zip64-tuning-3.1.0.json)（本版为 `compact`，`post-stall` 是未采用的慢写后限速试验）

## 开发初版与其他软件的同机对比

![创建 ZIP、解压 ZIP、ZIP64 和固实 7Z 的耗时](../assets/benchmark.svg)

Windows 11 x64 · Core Ultra 7 270K Plus · 24 个逻辑处理器 · 两块 NVMe SSD

以下图表和测试使用 3.1.0 开发初版。其他三款软件沿用这台电脑上各自的首次计时。每项取一次，从启动进程计到退出，校验文件另计。20.15 GiB 的 ZIP64 在两块 SSD 之间解压，包含 10,695 个文件和 387 个目录。

## 开发初版解压时，其他程序读盘要等多久？

每隔约 100 毫秒，测试程序从目标盘上另一份文件读取 4 KiB，绕过系统缓存。P95 表示 95% 的读取在这个时间内完成。

| 读取 4 KiB | 中位数 | P95 | 超过 100 毫秒 |
| --- | ---: | ---: | ---: |
| 解压前 10 秒 | 0.29 毫秒 | 0.51 毫秒 | 0 / 92 |
| 解压中 | 2.43 毫秒 | 109.90 毫秒 | 87 / 1,452 |
| 退出后 0–10 秒 | 0.37 毫秒 | 0.72 毫秒 | 0 / 92 |
| 退出后 10–20 秒 | 0.42 毫秒 | 0.71 毫秒 | 0 / 93 |

3.1.0 解压用时 **162.67 秒**，峰值提交内存 **79.77 MiB**，峰值工作集 **86.07 MiB**。最慢一次读盘用了 369.9 毫秒。探测结果反映磁盘响应，桌面流畅度还受其他任务影响。

## 开发初版与 3.0.1 的对比

| 测试 | 3.0.1 | 3.1.0 |
| --- | ---: | ---: |
| 解压 20.15 GiB ZIP64 | 157.86 秒 | 162.67 秒 |
| 解压时的峰值工作集 | 149.43 MiB | 86.07 MiB |
| 解压时读盘等待中位数 | 4.50 毫秒 | 2.43 毫秒 |
| 读盘等待 P95 | 112.17 毫秒 | 109.90 毫秒 |
| 最长一次读盘等待 | 325.84 毫秒 | 369.85 毫秒 |
| 读盘超过 100 毫秒的占比 | 6.1% | 6.0% |
| 解压 ZIP，128 MiB | 84.34 毫秒 | 84.73 毫秒 |
| 解压 7Z，1 个固实组 | 404 毫秒 | 389 毫秒 |
| 解压 7Z，16 个固实组 | 369 毫秒 | 152 毫秒 |

大包每版各测一次。后三项使用相同的 256 个文件，每版预热一次，交替先后顺序跑 6 轮，取中位数。7-Zip 生成单组样本，panZip 3.0.1 生成多组样本。两个版本解压同一份包，逐文件核对 SHA-256。

[6 轮原始记录](./compare-3.1.0.json) · [3.0.1 大包耗时](./large-3.0.1-release.json) · [3.0.1 读盘响应](./responsiveness-3.0.1.json)

<a id="pack"></a>

## 默认设置下的 ZIP 大小

| 128 MiB，256 个文件 | 压缩后 |
| --- | ---: |
| panZip 3.1.0 | 45.30 MiB |
| Bandizip 8.03 Beta | 45.47 MiB |
| 7-Zip 26.06 | 43.21 MiB |
| WinRAR 7.30 | 45.33 MiB |

## 原始记录

| 测试 | panZip 3.1.0 | 同机对照 |
| --- | --- | --- |
| 创建 ZIP | [256 个文件](./pack-3.1.0.json) | [Bandizip、7-Zip](./pack-2.1.0.json) · [WinRAR](./pack-winrar-7.30.json) |
| 解压 ZIP 和固实 7Z | [128 MiB](./results-3.1.0-release.json) | [三款软件](./results-pre-zip64.json) |
| 解压 ZIP64 | [20.15 GiB](./large-3.1.0-release.json) · [读盘延迟与内存](./responsiveness-3.1.0.json) | [三款软件](./large-original.json) |

<details>
<summary>复测方法 / Reproduce</summary>

小样本由固定种子 170 生成，混合随机字节、重复块和文本记录。各项预热一次。解压使用 Deflate ZIP 和单个 LZMA2 固实块的 7Z。压缩时各用默认设置。核对输出的相对路径、文件大小和 SHA-256。大包另核对 CRC32，未强制刷盘。原包不公开，复测时请换成自己的可信 ZIP。

在仓库根目录使用 Python 3.9 或更新版本运行，按实际位置修改工具路径。`--work` 指向有足够空间的本地目标盘。每次请指定新的输出文件。

```powershell
python -B benchmarks/pack.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python -B benchmarks/extract.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python -B benchmarks/large.py "E:/sample.zip" --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
```

要复测上面的 6 轮对比，请将两个版本分别放在对应路径下。

```powershell
python -B benchmarks/extract.py --panzip-only --previous build/v301final/panZip.exe --panzip build/v310final/panZip.exe --rounds 6 --work "$env:TEMP" --output build/compare.json
```

只测 panZip 并记录读盘延迟时，运行下面这条命令。探测文件位于目标卷，大小为 8 MiB。每次向后跨 701 个 4 KiB 块，按文件大小循环。P95 取排序后的第 ⌈0.95 × 样本数⌉ 个值。其他三款软件的历史记录没有附加读盘探测。

```powershell
python -B benchmarks/large.py "E:/sample.zip" --panzip-only --work "$env:TEMP" --output build/panzip-time.json --responsiveness build/panzip-latency.json
```

Run from the repository root with Python 3.9+ on Windows. Replace the program and archive paths with your own. The chart uses each tool's first timed run on the same PC and inputs. Only panZip was rerun for this release. Its large ZIP test includes an uncached 4 KiB read probe on the destination volume roughly every 100 ms. Verification runs separately. The original large archive is private. Cache state and background load may vary between runs.

运行 `python -B benchmarks/chart.py`，可以核对样本、输出清单和发布程序的摘要，并重新生成中英文图表。

</details>

<details>
<summary>主窗口初始化</summary>

在独立的 Win32 桌面中，每个版本预热一次，再交替启动 30 次。计时覆盖进入 `runApp` 到主窗口绘制后退出消息循环，不含加载进程、检查更新或注册右键菜单。两个版本的窗口初始化中位数为 15.86 和 15.02 毫秒，工作集中位数为 14.13 和 13.29 MiB。

[测试入口](./startup.cpp) · [30 轮原始数据](./startup-3.1.0.json)

在两个版本各自构建完成的源码目录里，使用同一份 `startup.cpp`。沿用 [build.ps1](../src/build.ps1) 最后一条编译命令，把源文件换成 `../benchmarks/startup.cpp`，添加 `-I../src` 和 `-lpsapi`，去掉 `-mwindows`，输出为单独的测试程序。运行时依次打印初始化毫秒数、私有字节、工作集字节和 GDI 对象数。

</details>
