# panZip 2.3.0 性能实测

![压缩与解压用时](../assets/benchmark.svg)

Windows 11 x64 · Core Ultra 7 270K Plus · 24 个逻辑处理器

同一台电脑、同一批样本。panZip 使用正式版，其他软件沿用首次计时结果。每项计时一次，从启动到进程退出，未强制刷盘。另行核对文件路径、大小和 SHA-256。

<a id="pack"></a>

## 原始记录

| 测试 | panZip 2.3.0 | 同机对照 |
| --- | --- | --- |
| 创建 ZIP | [256 个文件](./pack-2.3.0.json) | [Bandizip、7-Zip](./pack-2.1.0.json) |
| 解压 ZIP 和固实 7Z | [128 MiB](./results-2.3.0-release.json) | [三款软件](./results-pre-zip64.json) |

<details>
<summary>复测方法 / Reproduce</summary>

小样本用固定种子 170 生成，混合随机字节、重复块和文本记录。各项预热一次。解压时使用 Deflate ZIP 和单个 LZMA2 固实块的 7Z。如需自行测试大包，可用下方的 `large.py`，请留足临时空间。

在仓库根目录用 Python 3.9 或更高版本运行，按实际位置修改工具路径。只测 panZip 解压时，可以用 `--panzip-only` 替代 Bandizip 和 WinRAR 参数。

```powershell
python benchmarks/pack.py --bandizip "C:/Program Files/Bandizip/bz.exe"
python benchmarks/extract.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
python benchmarks/large.py "E:/sample.zip" --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
```

One timed run per tool on the same PC and samples. The comparison uses the first timed run for each other tool. Verification is separate. Use your own archive for the large ZIP test.

运行 `python benchmarks/chart.py` 可从仓库里的实测记录生成中英文图表。

</details>
