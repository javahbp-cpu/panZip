# panZip 2.4.3 性能实测

![压缩与解压用时](https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.4.3/assets/benchmark.svg)

Windows 11 x64 · Core Ultra 7 270K Plus · 24 个逻辑处理器

同一台电脑、同一批样本。仅重测 panZip 2.4.3，其他软件沿用首次计时结果。每项计时一次，从启动到进程退出，未强制刷盘。另行核对文件路径、大小和 SHA-256。

## 解压时，其他程序读盘要等多久？

解压同一个 20.15 GiB ZIP64 时，每隔约 100 毫秒读取目标盘上的另一份文件。每次读取 4 KiB，绕过系统缓存。

| 20.15 GiB ZIP64 | [2.3.1 历史记录](./responsiveness-2.3.1.json) | [2.4.3](./responsiveness-2.4.3.json) |
| --- | ---: | ---: |
| 解压用时 | 144.16 秒 | 167.98 秒 |
| 峰值提交内存 | 762.55 MiB | 439.36 MiB |
| 解压中读取中位数 | 0.35 毫秒 | 3.64 毫秒 |
| 解压中读取 P95 | 103.33 毫秒 | 96.56 毫秒 |
| 解压中超过 100 毫秒的读取 | 70 / 1,290（5.43%） | 68 / 1,511（4.50%） |
| 退出后 10 秒内读取 P95 | 36.46 毫秒 | 0.56 毫秒 |
| 退出后 10 秒内超过 100 毫秒的读取 | 2 / 91 | 0 / 92 |

峰值提交内存是 Windows 为 panZip 进程承诺提供的最大内存量，和实际占用的物理内存有区别。P95 表示 95% 的读取在这个时间内完成。两次测试各跑一轮，测试时间不同，磁盘缓存状态和后台负载可能不同。这里测的是读盘等待时间，桌面操作还受其他因素影响。

<a id="pack"></a>

## ZIP 压缩包大小

| 默认设置 | 压缩后 |
| --- | ---: |
| panZip 2.4.3 | 45.30 MiB |
| Bandizip 8.03 Beta | 45.47 MiB |
| 7-Zip 26.06 | 43.21 MiB |
| WinRAR 7.30 | 45.33 MiB |

## 原始记录

| 测试 | panZip 2.4.3 | 同机对照 |
| --- | --- | --- |
| 创建 ZIP | [256 个文件](./pack-2.4.3.json) | [Bandizip、7-Zip](./pack-2.1.0.json) · [WinRAR](./pack-winrar-7.30.json) |
| 解压 ZIP 和固实 7Z | [128 MiB](./results-2.4.3-release.json) | [三款软件](./results-pre-zip64.json) |
| 解压 ZIP64 | [20.15 GiB](./large-2.4.3-release.json) · [磁盘响应](./responsiveness-2.4.3.json) | [三款软件](./large-original.json) |

<details>
<summary>复测方法 / Reproduce</summary>

小样本用固定种子 170 生成，混合随机字节、重复块和文本记录。各项预热一次。解压时使用 Deflate ZIP 和单个 LZMA2 固实块的 7Z。大包从一块 NVMe SSD 解压到另一块。其他软件沿用先前未加探测的成绩。大包未公开，复测时请换成自己的可信 ZIP。

在仓库根目录用 Python 3.9 或更高版本运行，按实际位置修改工具路径。只测 panZip 解压时，可以用 `--panzip-only` 替代 Bandizip 和 WinRAR 参数。

```powershell
python benchmarks/pack.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python benchmarks/extract.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python benchmarks/large.py "E:/sample.zip" --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
```

One timed run per tool on the same PC and samples. The table compares peak commit, extraction time and 4 KiB read latency with the earlier 2.3.1 run. The comparison uses the first timed run for each other tool. Only the panZip large ZIP run included a 4 KiB disk read probe about every 100 ms. Verification is separate. Use your own archive for the large ZIP test.

上面的命令只测压缩和解压。响应测试另在目标卷创建一个 8 MiB 的文件，每次向后跨 701 个 4 KiB 块，按文件大小循环读取。记录进程峰值提交内存、解压期间和退出后 10 秒的延迟，按排序后的第 ⌈0.95 × 样本数⌉ 个值计算 P95。

运行 `python benchmarks/chart.py` 可从仓库里的实测记录生成中英文图表。

</details>
