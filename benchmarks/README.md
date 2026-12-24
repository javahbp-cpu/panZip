# 解压耗时对比

同一台电脑上，把 256 个文件（合计 128 MiB）分别打成 ZIP 和固实 7Z。四款程序各解压一遍预热，再轮换顺序跑四轮。下表是四轮耗时的中位数，越短越快。

| Windows x64 | ZIP · Deflate | 7Z · LZMA2 |
| --- | ---: | ---: |
| panZip 1.7.1 | 0.267 s | 1.433 s |
| Bandizip 8.03 Beta | 0.101 s | 0.438 s |
| 7-Zip 26.06 | 0.228 s | 0.415 s |
| WinRAR 7.30 | 0.374 s | 1.833 s |

这组 ZIP 上 Bandizip 最快，固实 7Z 上 7-Zip 最快。panZip 在两组里都排第三。比如解开这份固实 7Z，panZip 比 7-Zip 多用了约 1 秒。换成单个大文件、几万个小文件、加密包或不同磁盘，结果都可能变化。

[每轮用时、执行顺序和 SHA-256](./results.json) · [测试脚本](./extract.py) · [返回项目首页](../README.md)

## 测试条件

- 2026 年 12 月 25 日，Windows 11 Pro x64 26H2，系统版本 26300.10251。Intel Core Ultra 7 270K Plus，24 个逻辑处理器，系统可用物理内存总量约 31.3 GiB。源包与输出目录都在同一块 Seagate ST4000NM005A SATA 机械硬盘。
- 测试用 Python 3.13.15 启动各程序。Bandizip 使用本机的 `bz.exe`，控制台显示 8.03 Beta，文件版本 8.3.0.1。WinRAR 使用官方 x64 试用版的 `WinRAR.exe`，通过 `-ibck` 在后台运行。这里没有测 Bandizip 正式商业版。
- 脚本用固定种子 170 生成文件。每个文件含 128 KiB 伪随机字节、128 KiB 重复块和 256 KiB 文本记录。7-Zip 26.06 单线程制包，压缩等级 5，关闭时间戳。ZIP 用 Deflate，7Z 用 16 MiB 字典的 LZMA2，所有文件组成一个固实块。
- 同一格式只打包一次。每次解压都使用新的空目录，保留各程序默认的解压线程设置。panZip 的 ZIP 自动选择线程，7Z 按固实块顺序解码。
- 从启动进程前计时到进程退出，包括创建文件和写入数据。没有清空系统缓存、强制刷盘或调整电源策略。计时不含生成样本、制作压缩包、核对输出和清理目录。
- 每次都检查退出码，并比较所有文件的相对路径、长度和 SHA-256。含预热共 40 次解压，全部通过。任何一次失败都会中止脚本。原始记录保留了预热数据。

## 在自己的电脑上复测

在仓库根目录准备好 `panZip.exe` 和 `build/7zip-26.06/7z.exe`，也可以用 `--panzip` 和 `--seven` 指定位置。下面两条可选路径请按实际安装位置填写。

```powershell
python benchmarks/extract.py --bandizip "C:/Program Files/Bandizip/bz.exe" --winrar "C:/Program Files/WinRAR/WinRAR.exe"
```

结果写入 `build/benchmark.json`。要换测试盘，可以通过 `--output E:/tests/run.json` 指定新的结果路径。压缩包和输出文件都在结果文件旁的临时目录中创建，运行结束后自动清理。省略某款可选工具时，正式轮数等于参测工具数。

## Reproducing the test

Run the PowerShell command above from the repository root with Python 3.9 or newer. Supply the paths to your own copies of the tools. The defaults for `--panzip` and `--seven` are `panZip.exe` and `build/7zip-26.06/7z.exe`. The other two tools are optional. Use `--output` to choose the report path and test drive.

The table shows median wall time for four rotated runs after one warm-up per tool and format. The same two archives were used by all tools. Each contained 256 synthetic files totaling 128 MiB. Timing includes process startup and file writes, with no forced cache flush. All 40 runs passed the exit-code, path, byte count and SHA-256 checks. This was a single Windows 11 machine with a SATA hard drive. Bandizip was the beta CLI and WinRAR was the x64 trial in background mode. See [raw results](./results.json) for the full timings and hashes.
