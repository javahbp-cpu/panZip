# panZip 2.4.0 测试版性能实测

![压缩与解压用时](https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.4.0/assets/benchmark.svg)

Windows 11 x64 · Core Ultra 7 270K Plus · 24 个逻辑处理器

同一台电脑、同一批样本。panZip 使用 2.4.0 测试版，其他软件沿用首次计时结果。每项计时一次，从启动到进程退出，未强制刷盘。另行核对文件路径、大小和 SHA-256。

## 解压时，其他程序读盘要等多久？

解压同一个 20.15 GiB ZIP64 时，每隔约 100 毫秒读取目标盘上的另一份文件。每次读取 4 KiB，绕过系统缓存。

| 版本 | 解压用时 | 读取中位数 | 95% 的读取用时不超过 | 超过 100 毫秒 |
| --- | ---: | ---: | ---: | ---: |
| [2.4.0](./responsiveness-2.4.0.json) | 220.40 秒 | 3.70 毫秒 | 74.86 毫秒 | 63 / 1,999（3.15%） |
| [2.3.1](./responsiveness-2.3.1.json) | 144.16 秒 | 0.35 毫秒 | 103.33 毫秒 | 70 / 1,290（5.43%） |

这次长时间等待读盘的比例下降了，普通读取和解压本身都更慢。两次测试时的系统负载可能不同，读盘延迟也不能直接代表桌面卡顿。

<a id="pack"></a>

## ZIP 压缩包大小

| 默认设置 | 压缩后 |
| --- | ---: |
| panZip 2.4.0 | 45.30 MiB |
| Bandizip 8.03 Beta | 45.47 MiB |
| 7-Zip 26.06 | 43.21 MiB |
| WinRAR 7.30 | 45.33 MiB |

## 原始记录

| 测试 | panZip 2.4.0 | 同机对照 |
| --- | --- | --- |
| 创建 ZIP | [256 个文件](./pack-2.4.0.json) | [Bandizip、7-Zip](./pack-2.1.0.json) · [WinRAR](./pack-winrar-7.30.json) |
| 解压 ZIP 和固实 7Z | [128 MiB](./results-2.4.0-release.json) | [三款软件](./results-pre-zip64.json) |
| 解压 ZIP64 | [20.15 GiB](./large-2.4.0-release.json) · [磁盘响应](./responsiveness-2.4.0.json) | [三款软件](./large-original.json) |

<details>
<summary>复测方法 / Reproduce</summary>

小样本用固定种子 170 生成，混合随机字节、重复块和文本记录。各项预热一次。解压时使用 Deflate ZIP 和单个 LZMA2 固实块的 7Z。大包从一块 NVMe SSD 解压到另一块。其他软件沿用先前未加探测的成绩。大包未公开，复测时请换成自己的可信 ZIP。

在仓库根目录用 Python 3.9 或更高版本运行，按实际位置修改工具路径。只测 panZip 解压时，可以用 `--panzip-only` 替代 Bandizip 和 WinRAR 参数。

```powershell
python benchmarks/pack.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python benchmarks/extract.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python benchmarks/large.py "E:/sample.zip" --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
```

One timed run per tool on the same PC and samples. The comparison uses the first timed run for each other tool. Only the panZip large ZIP run included a 4 KiB disk read probe about every 100 ms. Verification is separate. Use your own archive for the large ZIP test.

运行 `python benchmarks/chart.py` 可从仓库里的实测记录生成中英文图表。

</details>
