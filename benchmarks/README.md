# 压缩与解压实测

Windows 11 x64 · Core Ultra 7 270K Plus · 31.3 GiB 可用物理内存。

<a id="pack"></a>

## 创建 ZIP · 128 MiB

| Windows x64 | 用时 | 压缩包大小 |
| --- | ---: | ---: |
| panZip 2.1.0 | **111 ms** | 45.30 MiB |
| 7-Zip 26.06 | 188 ms | **43.21 MiB** |
| panZip 2.0.2 | 193 ms | 44.96 MiB |
| Bandizip 8.03 Beta | 626 ms | 45.47 MiB |

同一批 256 个文件，各用默认命令行设置，预热一次、计时一次。计时包含进程启动，结束后用 Python 逐项读取 ZIP，核对路径、大小和 SHA-256。结果只代表这组样本。[原始记录](./pack-2.1.0.json)

<details>
<summary>复测压缩 / Reproduce ZIP creation</summary>

在仓库根目录运行。使用 Python 3.9 以上版本，按实际位置调整程序路径。去掉 `--previous` 可跳过旧版。

```powershell
python benchmarks/pack.py --panzip panZip.exe --previous build/v202/panZip.exe --seven build/7zip-26.06/7z.exe --bandizip "C:/Program Files/Bandizip/bz.exe" --output build/pack.json
```

[脚本](./pack.py)调用 [extract.py](./extract.py) 的样本生成器，随机种子为 170。每个文件包含随机数据、重复块和文本记录。输入输出位于同一个 Windows 临时目录。依次运行 7-Zip、Bandizip、panZip 2.0.2 和 2.1.0，计时到进程退出，未强制刷盘。

普通 ZIP 创建按文件并行，最多 16 个线程，每批原始数据最多 64 MiB。单项超过 32 MiB、超出经典 ZIP 范围、加密或分卷时改用内置 7-Zip。

</details>

## 解压

![ZIP64、ZIP 和 7Z 解压用时对比](../assets/benchmark.svg)

下表统一用秒表示。

| Windows x64 | ZIP · 128 MiB | 7Z · 128 MiB | ZIP64 · 20.15 GiB |
| --- | ---: | ---: | ---: |
| panZip 1.8.2 | 0.074 s | 0.407 s | 58.65 s |
| Bandizip 8.03 Beta | 0.114 s | 0.530 s | 140.80 s |
| 7-Zip 26.06 | 0.346 s | 0.410 s | 167.10 s |
| WinRAR 7.30 | 0.324 s | 1.058 s | 202.95 s |

**2.2.0 单独复测**　[128 MiB 样本](./results-2.2.0.json)的 ZIP 用时 72 毫秒，固实 7Z 用时 409 毫秒。[20.15 GiB 样本](./large-2.2.0.json)用时 47.28 秒，10,695 个文件全部通过校验。两组的输入和输出清单摘要都与 1.8.2 一致。

本轮使用 2.2.0 测试构建，正式版只调整了搜索和任务列表的行距。各项只计时一次。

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
