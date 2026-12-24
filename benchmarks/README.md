# 解压耗时对比

两份小包来自同一组 256 个文件，共 128 MiB。大包是一个 20.15 GiB 的 ZIP64 文件。表里是从启动程序到解压完成的单次用时，越短越快。

| Windows x64 | ZIP · 128 MiB | 7Z · 128 MiB | ZIP64 · 20.15 GiB |
| --- | ---: | ---: | ---: |
| panZip 1.8.0 | 0.104 s | 0.397 s | 152.78 s |
| Bandizip 8.03 Beta | 0.114 s | 0.530 s | 140.80 s |
| 7-Zip 26.06 | 0.346 s | 0.410 s | 167.10 s |
| WinRAR 7.30 | 0.324 s | 1.058 s | 202.95 s |

三款对照工具都取首轮正式成绩。每次改动后只重测 panZip，压缩包和输出清单的 SHA-256 必须与基准一致。表格以外的轮次也保留在原始记录中。单次用时会受缓存和其他程序影响，几毫秒的差距不足以说明谁更快。

[128 MiB 初次对比](./results-pre-zip64.json) · [新版 panZip 单测](./results.json) · [测试脚本](./extract.py) · [返回项目首页](../README.md)

## 20.15 GiB ZIP64 实测

这份本地压缩包共 21,636,713,568 字节。里面有 10,695 个文件和 387 个目录，解压后共 22,339,870,777 字节。最大文件约 214 MiB。单个 20 GiB 文件的情况还没测。

panZip 用了 152.78 秒，比 Bandizip 慢 11.98 秒。改动前 panZip 用了 163.89 秒。本次增加了单卷 ZIP64 偏移量和 NTFS 时间字段的直接读取，并给大文件写入加了顺序访问提示。单测读取文件列表，旧路径用时 10.114 秒，新路径为 0.069 秒。两边的文件路径、大小、偏移、CRC 和修改时间一致。另一次尝试直接写盘的实验程序解压失败，没有采用，表中只列通过校验的结果。

- 同一台 Windows 11 电脑和同一组工具版本。源盘和目标盘是两块独立的 Samsung MZALQ512HALU-000L2 NVMe SSD。每次使用空目录，上一份输出校验、清理完毕后才开始下一次测试。
- 脚本先读完整个 ZIP 计算 SHA-256，没有额外的解压预热。解压后检查路径、大小和 ZIP 中的 CRC，再以文件名、长度、内容 SHA-256 计算清单摘要。各工具的清单摘要一致，校验和清理耗时不计入解压时间。
- [初次对比](./large-original.json)按 7-Zip、panZip 候选版、Bandizip、WinRAR 的顺序运行。改用固定基准前，已额外跑完 WinRAR 和 Bandizip 各一次，记录保留在第二轮，不参与表格计算。后两项未执行。[新版 panZip 单测](./large.json)使用同一份 ZIP，压缩包和输出清单的 SHA-256 均与初次一致。
- [大包脚本](./large.py)只用于可信的本地 ZIP。原文件和内部路径不公开。运行前请预留解压空间，选择已存在的临时目录。把下方两条命令中的文件路径替换为自己的路径。

```powershell
python benchmarks/large.py "E:/sample.zip" --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe" --output build/large-base.json
python benchmarks/large.py "E:/sample.zip" --panzip-only --output build/large-new.json
```

## 128 MiB 测试条件

- 2026 年 12 月 25 日，Windows 11 Pro x64 26H2，系统版本 26300.10251。Intel Core Ultra 7 270K Plus，24 个逻辑处理器，系统可用物理内存总量约 31.3 GiB。128 MiB 测试的源包与输出目录都在同一块 Seagate ST4000NM005A SATA 机械硬盘。电脑按日常方式使用，没有隔离其他程序。
- 测试用 Python 3.13.15 启动各程序。Bandizip 使用本机的 `bz.exe`，控制台显示 8.03 Beta，文件版本 8.3.0.1。WinRAR 使用官方 x64 试用版的 `WinRAR.exe`，参数为 `-inul`。四款工具都隐藏窗口，未要求降低优先级。这里没有测 Bandizip 正式商业版。
- 脚本用固定种子 170 生成文件。每个文件含 128 KiB 伪随机字节、128 KiB 重复块和 256 KiB 文本记录。7-Zip 26.06 单线程制包，压缩等级 5，关闭时间戳。ZIP 用 Deflate，7Z 用 16 MiB 字典的 LZMA2，所有文件组成一个固实块。
- 每批测试每种格式只打包一次，跨批次核对压缩包 SHA-256。每次解压都使用新的空目录，保留各程序默认的解压线程设置。panZip 在这份 ZIP 上自动选择了 12 个线程。7Z 按固实块顺序解码，另一个线程同时校验和写入。
- 从启动进程前计时到进程退出，包括创建文件和写入数据。没有清空系统缓存、强制刷盘或调整电源策略。计时不含生成样本、制作压缩包、核对输出和清理目录。
- 每次都检查退出码，并比较所有文件的相对路径、长度和 SHA-256。四款同测时每款先预热一次，再轮换跑四轮，取预热后的第一轮。新版 panZip 每种格式预热一次，计时一次。共 44 次解压，全部通过。任何一次失败都会中止脚本。原始记录保留了预热数据。

## 早期测试记录

[1.7.1 的结果](https://github.com/javahbp-cpu/panZip/blob/v1.7.1/benchmarks/results.json)和[第一版候选程序的记录](./results-background.json)使用了 WinRAR 的 `-ibck`，该选项会降低进程优先级。这两份记录只用于回看，表中没有混用它们的数据。

[第二版候选程序](./results-candidate.json)改用正常优先级，ZIP 用了 82.020 毫秒，7Z 用了 401.524 毫秒，后者比当轮 Bandizip 慢约 2 毫秒。随后调整了 7Z 输入缓冲、字典读取和写盘队列，再用[加入 ZIP64 优化前的候选版](./results-pre-zip64.json)从头制包复测。这版的 7Z 排名更高，绝对耗时却多了约 10 毫秒。仅凭这个样本无法断定这次微调让 7Z 变快了。

## 在自己的电脑上复测

在仓库根目录准备好 `panZip.exe` 和 `build/7zip-26.06/7z.exe`，也可以用 `--panzip` 和 `--seven` 指定位置。下面两条可选路径请按实际安装位置填写。

```powershell
python benchmarks/extract.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
```

结果写入 `build/benchmark.json`。要换测试盘，可以通过 `--output E:/tests/run.json` 指定新的结果路径。压缩包和输出文件都在结果文件旁的临时目录中创建，运行结束后自动清理。省略某款可选工具时，正式轮数等于参测工具数。只测新版可运行 `python benchmarks/extract.py --panzip-only --output build/new.json`，仍需 7-Zip 制包。

## Reproducing the test

Run the PowerShell command above from the repository root with Python 3.9 or newer. Supply the paths to your own copies of the tools. The defaults for `--panzip` and `--seven` are `panZip.exe` and `build/7zip-26.06/7z.exe`. The other two tools are optional. Use `--output` to choose the report path and test drive.

The two small archives contain the same 256 files totaling 128 MiB. The 20.15 GiB ZIP64 archive contains 10,695 files. Times include process startup and writes to disk. The table uses the first timed run for the other tools and a separate run of panZip on identical archives. The small samples used a SATA hard drive, with one warm-up per tool. The large sample used two different NVMe drives without an extraction warm-up. The machine was in daily use. Output manifests matched. Bandizip was the beta CLI, and WinRAR was the trial version. The large archive is private. Use your own trusted ZIP for the large-file commands above.
