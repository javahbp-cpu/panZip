# panZip 压缩与解压实测

## Windows 开发版解压实测 · 2027 年 1 月 1 日

下表四组测试在同一台电脑上完成。每组用同一份压缩包，两版各预热一次，交替跑三轮，取中位数。耗时包括写出文件，解压后的逐文件核对另计。

| 解压内容 | 改动前 | 开发版 | 解压时的内存峰值 |
| --- | ---: | ---: | ---: |
| 固实 RAR5 · 2.25 GiB | 4.40 s | 2.30 s | 30.59 → 32.59 MiB |
| 九组 7Z · 2.25 GiB | 2.49 s | 2.10 s | 55.68 → 47.35 MiB |
| 单组 7Z · 2.25 GiB | 3.04 s | 2.81 s | 40.78 → 40.77 MiB |
| 小文件 ZIP · 12,000 个文件 | 2.99 s | 2.77 s | 30.49 → 30.86 MiB |

这份单组 7Z 解压时只保留一份字典，边解码边写盘。只做完整性校验时，部分文件边界恰好重置了 LZMA2 字典，各段也能独立校验，可以并行处理。校验时间从 2.09 秒降到 0.65 秒，峰值内存从 40.66 MiB 增到 87.57 MiB。

**20.15 GiB ZIP64**　同一份包各测一次，解压用时从 226.70 秒缩短到 143.01 秒。其间，从目标盘读 4 KiB 的等待中位数从 28.56 毫秒降到 2.25 毫秒。仍有短时卡顿，最长一次等了 303 毫秒。

<details>
<summary>测试环境、各轮数据和复测命令</summary>

基准版为 [99e4af6](https://github.com/javahbp-cpu/panZip/commit/99e4af67d1116791a757b96a5b95a0cd91d44902)。固实 RAR5、九组 7Z 和小文件 ZIP 测的是 [d09d469](https://github.com/javahbp-cpu/panZip/commit/d09d469638b6732dd72463136cb82fbf3f0c2ed6)。这版的单组 7Z 解压从 2.74 秒增加到 3.35 秒。调整单组 7Z 的写入方式后，用 [a54bb74](https://github.com/javahbp-cpu/panZip/commit/a54bb7410ec0fb4d81f103b7963f1955ccc4a985) 和基准版重新测了单组 7Z 和大 ZIP。单组 7Z 的三轮解压里有两轮更快，一轮更慢。三个构建的版本号均为 3.5.7，具体文件以 SHA-256 区分。

从基准版到最终构建，单文件程序从 4,423,168 字节减到 3,929,600 字节，缩小 11.2%。用 NSIS 3.13 打包的安装程序从 3,087,149 字节减到 2,654,147 字节，缩小 14.0%。

| 只校验，不写出文件 | 改动前 | 开发版 | 校验时的内存峰值 |
| --- | ---: | ---: | ---: |
| 固实 RAR5 | 2.79 s | 1.55 s | 30.45 → 30.45 MiB |
| 九组 7Z | 0.67 s | 0.48 s | 55.55 → 63.86 MiB |
| 单组 7Z | 2.09 s | 0.65 s | 40.66 → 87.57 MiB |

Windows 11 x64，Core Ultra 7 270K Plus，32 GiB 内存，Python 3.13.15。压缩包放在系统盘，解压到另一块三星 NVMe。解压时间从进程启动算到退出，随后核对路径、大小和 SHA-256。每隔约 10 毫秒采一次主进程和解码进程的工作集，取同一时刻的总和。共享页可能重复计入。

用 WinRAR 7.30 和 7-Zip 26.06 生成压缩包。按仓库说明准备好构建环境，在三个提交上分别运行 `./src/build.ps1 -OutputName 文件名`，将基准、首版、修订版存为 `base.exe`、`checked.exe`、`solidfix.exe`。回到修订版，在仓库根目录运行下列 PowerShell 命令。`E:/` 换成有足够空间的测试盘，`tiny` 和 `streams` 目录需由脚本新建。

```powershell
python -B benchmarks/small_files.py tiny
python -B benchmarks/stream_sample.py streams
Push-Location streams
Rar.exe a -cfg- -ma5 -idq -md8m -mt4 -m2 -s -r solid.rar sample
7z.exe a -t7z -mx=3 -m0=LZMA2:d=8m -mmt=4 -ms=16f -mf=off -bsp0 groups.7z sample
7z.exe a -t7z -mx=3 -m0=LZMA2:d=16m -mmt=4 -ms=on -mf=off -bsp0 solid.7z sample
Pop-Location

$opts = @('--work','E:/','--tool','base=base.exe','--rounds','3','--warm')
python -B benchmarks/decoder_profile.py tiny/tiny.zip tiny/tiny.json @opts --tool checked=checked.exe --output tiny.json
foreach ($archive in 'solid.rar','groups.7z','solid.7z') {
    $candidate = if ($archive -eq 'solid.7z') { 'solidfix=solidfix.exe' } else { 'checked=checked.exe' }
    python -B benchmarks/decoder_profile.py "streams/$archive" streams/manifest.json @opts --tool $candidate --output "$archive.json"
    python -B benchmarks/decoder_profile.py "streams/$archive" streams/manifest.json @opts --tool $candidate --test --output "$archive.test.json"
}
```

大 ZIP 单独测，每个构建跑一次，压缩包放在第二块 NVMe，解压到系统盘。用 [large.py](./large.py) 的 `--panzip-only --responsiveness` 模式，目标卷在开跑前 10 秒的平均空闲率至少为 75%。解压时约每 100 毫秒从同卷的另一个文件无缓存读取 4 KiB，退出后再测 20 秒。卷写入量包含其他进程。其中“修复长路径前”和“修复长路径后”是两次开发中间构建。每次都核对 10,695 个文件和 387 个目录的路径，逐文件检查长度和 CRC32，再比对 SHA-256 清单。原包不随仓库分发。

| 20.15 GiB ZIP64 | 耗时 | 读盘中位数 | P95 | 最长一次 | 超过 100 ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| 改动前 | 226.70 s | 28.56 ms | 105.5 ms | 307.7 ms | 113 / 2096 |
| 修复长路径前 | 152.48 s | 21.88 ms | 175.1 ms | 439.3 ms | 208 / 1326 |
| 修复长路径后 | 154.41 s | 2.62 ms | 99.0 ms | 533.5 ms | 69 / 1406 |
| 最终构建 | 143.01 s | 2.25 ms | 89.7 ms | 302.6 ms | 61 / 1314 |

P95 表示 95% 的读取在这个时间内完成。改动前和最终构建每分钟分别有 29.9 次和 25.6 次读取超过 100 毫秒。最慢的 1% 仍有波动，P99 从 186.4 毫秒升到 201.8 毫秒。退出后的 20 秒里，目标卷分别写入了 36.01 MiB 和 24.94 MiB，最长读盘等待分别为 7.11 毫秒和 0.80 毫秒。SSD 回收、缓存和后台任务都会影响单轮结果。

换用自己的大包复测时，将 `E:/sample.zip` 改为实际文件路径。每次使用新的报告文件名，等目标盘恢复空闲后再跑下一轮。

```powershell
python -B benchmarks/large.py E:/sample.zip --panzip-only --panzip base.exe --work "$env:TEMP" --output build/base-large.json --responsiveness build/base-latency.json
python -B benchmarks/large.py E:/sample.zip --panzip-only --panzip solidfix.exe --work "$env:TEMP" --output build/solidfix-large.json --responsiveness build/solidfix-latency.json
```

[各轮计时、工作集采样峰值和 SHA-256](./decode-20270101.json) · [计时脚本](./decoder_profile.py)

</details>

<a id="scheduling"></a>

## 3.3.0 打开大目录和同时解压

### 20 万项 ZIP 何时能看到文件名

| 从主窗口打开 | 3.2.1 | 3.3.0 |
| --- | ---: | ---: |
| 首屏文件名可读 | 103.0 ms | **10.5 ms** |
| 完整目录就绪 | 103.0 ms | 91.8 ms |

主窗口已创建。测试调用打开操作，确认列表可用且首屏 15 行都能读到正确文件名。各预热一次，交替测试 6 轮，取中位数。不含程序启动和屏幕绘制。首批最多 256 项，完整检查结束后才能预览和解压。

### 两个窗口一起解压

两个进程同时解压同一份多组 7Z，各写出 144 个文件、2.25 GiB。每种组合各测一轮，表中为 **3.2.1 → 3.3.0**。

| 目标硬盘 | 第一份完成 | 两份都完成 | 写入时段重叠 | 读盘等待 P95 |
| --- | ---: | ---: | ---: | ---: |
| 同一固态盘 | 2.97 → 1.78 s | 2.97 → 3.56 s | 2.96 → 0 s | 5.5 → 5.2 ms |
| 同一机械盘 | 25.60 → 16.56 s | 25.60 → 32.94 s | 25.56 → 0 s | 44.0 → 25.2 ms |
| 固态盘和机械盘各一份 | 1.76 → 1.84 s | 15.39 → 15.94 s | 1.75 → 1.82 s | 2.5 → 2.2 ms |

同盘时第一份更早可用，两份全部完成的时间更长。跨盘时两个任务仍然并行，表里测的是固态盘的读盘等待。同一 Windows 会话中，每个任务要写入至少 2 GiB 才会排队。无法确认目标物理盘或兼容引擎需要询问密码时跳过排队。任务中心内的单个队列仍然依次执行。

### 20.15 GiB ZIP64 解压时的读盘等待

| 指标 | 3.2.1 | 3.3.0 |
| --- | ---: | ---: |
| 解压到进程退出 | 149.11 s | 142.86 s |
| 读盘等待中位数 | 2.64 ms | 2.63 ms |
| 读盘等待 P95 | 105.0 ms | 83.9 ms |
| 读盘等待 P99 | 181.5 ms | 181.5 ms |
| 最长读盘等待 | 339.1 ms | 288.6 ms |
| 每分钟超过 100 ms 的读取 | 30.2 次 | 21.0 次 |
| 进程峰值工作集 | 85.0 MiB | 85.2 MiB |
| 退出后 20 秒的卷写入量 | 42.8 MiB | 7.1 MiB |
| 退出后 20 秒内最长读盘等待 | 2.1 ms | 1.9 ms |

两版各跑一轮，解压时分别采到 1,343 和 1,305 次读取。SSD 回收、缓存和后台负载会影响结果。这组数据只代表本机这次对照。

<details>
<summary>环境、计时和校验方法</summary>

Windows 11 x64，Core Ultra 7 270K Plus，32 GiB 内存，两块三星 NVMe，一块希捷机械盘，Python 3.13.15。磁盘测试在第一目标卷空闲率达到 75% 后开始，每次使用空目录。每隔约 100 毫秒从同卷另一个文件无缓存读取 4 KiB。P95 表示 95% 的读取在这个时间内完成。进程退出后继续观察两段各 10 秒，卷写入量包含其他程序。

- 打开目录使用 [open_list.cpp](./open_list.cpp) 分别包含两版 `main.cpp`，按各版 [build.ps1](../src/build.ps1) 的编译参数和资源链接，将源文件换成探针，用 `-mconsole` 和对应的 `-I../src`。然后用 [open_list.py](./open_list.py) 生成样本并测试。
- 并发解压用[多组 7Z 样本](#streams)，从系统盘读取。每个进程写入独立目录。约每 10 毫秒读取两进程各自的 I/O 计数，用首次和末次写入之间的时间段计算重叠，不代表物理盘的实际并行写入时长。两份输出均逐文件核对路径、长度和 SHA-256。
- 大 ZIP 从另一块 NVMe 解压到系统盘。计时前先读完整个压缩包计算 SHA-256，退出后再校验。两版的 10,695 个文件、387 个目录、大小、CRC32 和 SHA-256 清单均一致，原包不随仓库分发。

```powershell
python -B benchmarks/open_list.py --old build/open-old.exe --new build/open-new.exe --work build --output build/open.json
python -B benchmarks/parallel_extract.py --exe panZip.exe --archive data/groups.7z --manifest data/manifest.json --work E:/ --output build/pair.json
python -B benchmarks/large.py E:/sample.zip --panzip-only --panzip panZip.exe --work "$env:TEMP" --output build/large.json --responsiveness build/latency.json
```

跨盘测试加 `--second D:/`。每轮指定新的输出文件。[各轮计时、读盘数据与 SHA-256](./scheduling-3.3.0.json)

</details>

<a id="tuning"></a>

## 3.2.1 解压 7Z 和 ZIP

同一台电脑，分别运行 3.2.0 和 3.2.1。完整解压从启动进程计到退出，另行核对输出文件。多轮取中位数。

| 完整解压 | 3.2.0 | 3.2.1 | 每版轮数 |
| --- | ---: | ---: | ---: |
| 多组 7Z · 固态盘 | 2.43 s | 1.94 s | 3 |
| 多组 7Z · 机械盘 | 16.51 s | 16.49 s | 1 |
| 小文件 ZIP · 固态盘 | 2.86 s | 2.76 s | 4 |
| 20.15 GiB ZIP64 · 系统固态盘 | 212.15 s | 159.73 s | 1 |

**多组 7Z** 解压后共 2.25 GiB。写入固态盘时，三轮中另一个线程读盘的最长等待从 10.7 毫秒变为 16.3 毫秒。进程退出后再看 20 秒，目标卷写入量中位数从 476.1 MiB 变为 477.4 MiB，包含其他程序的写入。写入机械盘时，两版解压用时接近，最长读盘等待分别为 35.3 和 36.9 毫秒。

**小文件 ZIP** 有 1.2 万个文件。完整解压各轮互有快慢。单独运行 `--test` 校验全包，8 轮中位数从 27.8 降到 18.6 毫秒。单独生成撤销清单，6 轮中位数从 152.9 降到 68.6 毫秒，不含界面操作和保存清单。

**20.15 GiB ZIP64** 仍用原有的大包写盘策略。每版只跑一轮，耗时差不能直接归因于这次改动。解压期间，4 KiB 读盘等待的 P95 从 54.8 升到 79.4 毫秒，最长等待从 359 降到 207 毫秒。超过 100 毫秒的读取从每分钟 12.7 次变为 13.9 次。退出后 20 秒内，目标卷分别写入 88.2 和 90.6 MiB，最长读盘等待分别为 149 和 12 毫秒。

<details>
<summary>复测方法与原始数据</summary>

Windows 11 x64，Core Ultra 7 270K Plus，32 GiB 内存，Python 3.13.15。每轮都解压到新建的空目录。7Z 与小文件 ZIP 从系统 NVMe 读取，写到另一块 NVMe 或希捷机械盘。大 ZIP 的两块 NVMe 交换读写方向。7Z 和大 ZIP 在计时前读完整个压缩包计算 SHA-256。

- **7Z** 按[下方命令](#streams)生成 9 个 LZMA2 固实组。用 [response.py](./response.py) 的 `measure` 运行 `panZip.exe --extract groups.7z 空目录`，再用 [extract.py](./extract.py) 的 `manifest` 对照 144 个文件的路径、长度和 SHA-256。
- **小文件** 运行 `python -B benchmarks/small_files.py data-small`。每个文件 1 KiB，8,000 个 Deflate、4,000 个 Store。两版各预热一次，随后每轮调换先后顺序。分别运行 `--test tiny.zip` 和 `--extract tiny.zip 空目录`，用 `tiny.json` 校验每轮输出。用各版的 `src` 头文件和 `codecs-msvcrt.a` 单独编译 [undo_capture.cpp](./undo_capture.cpp)（LLVM-MinGW，C++20，`-O2 -municode -mconsole`），运行 `undo_capture.exe 绝对路径/items 12101`，核对文件数和总字节数。
- **大 ZIP** 用 [large.py](./large.py) 的 `--panzip-only --responsiveness` 模式。两版的 10,695 个文件和 387 个目录均核对通过，文件大小、CRC32 和 SHA-256 清单一致。原包不随仓库分发。
- **读盘等待** 在目标卷空闲率达到 75% 后开始解压。约每 100 毫秒从同卷的独立文件无缓存读取 4 KiB。P95 表示 95% 的读取在这个时间内完成。退出后再采样两段各 10 秒。

[各轮计时、读盘采样和 SHA-256](./tuning-3.2.1.json)

</details>

<a id="streams"></a>

## 3.2.0 解压大 RAR5 和 7Z

两份包解压后都是 2.25 GiB，共 144 个文件。RAR5 里的文件独立压缩，7Z 分成 9 个 LZMA2 固实组。表中顺序为 **3.1.1 → 3.2.0**，每种组合各测一次。

| 写入目标 | 完整解压 | 读盘等待 P95 | 最长读盘等待 |
| --- | ---: | ---: | ---: |
| SSD · RAR5 | 3.38 s → 2.08 s | 5.1 ms → 5.8 ms | 10.8 ms → 8.1 ms |
| SSD · 7Z | 1.80 s → 2.56 s | 4.0 ms → 8.4 ms | 4.0 ms → 12.5 ms |
| HDD · RAR5 | 9.27 s → 16.33 s | 195.1 ms → 26.8 ms | 516.6 ms → 37.7 ms |
| HDD · 7Z | 10.29 s → 16.21 s | 180.7 ms → 19.0 ms | 618.0 ms → 38.3 ms |

**退出后 20 秒内**

| 写入目标 | 最长读盘等待 | 卷写入量 |
| --- | ---: | ---: |
| SSD · RAR5 | 7.3 ms → 2.8 ms | 459.5 MiB → 228.5 MiB |
| SSD · 7Z | 6.4 ms → 5.9 ms | 663.4 MiB → 219.1 MiB |
| HDD · RAR5 | 490.4 ms → 17.6 ms | 702.6 MiB → 0.3 MiB |
| HDD · 7Z | 331.0 ms → 26.0 ms | 327.7 MiB → 0.4 MiB |

SSD 为固态盘，HDD 为机械盘。解压时间从启动算到进程退出。每隔约 100 毫秒，另一个线程从目标盘随机读 4 KiB。P95 表示 95% 的读取在这个时间内完成。退出后再观察 20 秒，卷写入量也包括其他程序的写入。以上结果只代表这台电脑和这组文件。

单独运行 `--test`，只读取、解码和校验，不写出文件。预热后交替测 3 轮，RAR5 用时中位数为 2.53 秒 → 0.67 秒，多组 7Z 为 1.75 秒 → 0.56 秒。另用 128 MiB 单组 7Z 在系统固态盘完整解压，预热后交替测 6 轮，中位数为 392 毫秒 → 375 毫秒。

<details>
<summary>复测方法与校验值</summary>

Windows 11 x64，Core Ultra 7 270K Plus，32 GiB 内存。从一块三星 NVMe 读取，分别写入另一块三星 NVMe 和希捷机械盘。用 Python 3.13、RAR 7.30 和 7-Zip 26.06 生成测试包。

```text
python -B benchmarks/stream_sample.py data
cd data
Rar.exe a -cfg- -ma5 -idq -md8m -mt4 -m2 -s- -r normal.rar sample
7z.exe a -t7z -mx=3 -m0=LZMA2:d=8m -mmt=4 -ms=16f -mf=off -bsp0 groups.7z sample
```

每次用目标盘上的新空目录执行 `panZip.exe --extract 压缩包 空目录`。[response.py](./response.py) 的 `measure` 记录解压前 10 秒、解压中和退出后两段各 10 秒的读写情况。待采样结束后，用 [extract.py](./extract.py) 的 `manifest` 比对每个文件的路径、长度和 SHA-256。每轮均与输入一致。

单组样本用 `extract.py` 的 `generate` 生成 256 个文件，修改时间设为 Unix 时间 1700000000。用 `7z.exe a -t7z -m0=LZMA2:d=16m -ms=on -mf=off -mmt=2 single.7z sample` 打包，确认只有一个压缩组。

[原始计时、读盘采样和 SHA-256](./streams-3.2.0.json)

</details>

<a id="rar"></a>

## 3.1.1 解压 RAR5

同一台电脑、同一份 128 MiB 数据，改变文件数量和打包方式。每版先预热一次，再交替先后顺序测 4 轮。表里是从程序启动到解压退出的中位数，每轮都在计时结束后核对文件路径、大小和 SHA-256。

| 128 MiB 样本 | 3.1.0 | 3.1.1 |
| --- | ---: | ---: |
| 256 个独立文件 | 873 ms | **100 ms** |
| 单个大文件 | 812 ms | **197 ms** |
| 256 个文件，固实压缩 | 862 ms | **256 ms** |
| 256 个文件，仅存储 | 245 ms | **121 ms** |

独立文件可以分给最多 4 个线程。单文件和固实包仍按顺序解码，主要改进来自查表读取常见编码、成块复制重复数据。不同的文件内容、磁盘和可用内存都会影响耗时。

<details>
<summary>复测方法和同机对照</summary>

在 Windows 11 x64 上调用 [extract.py](./extract.py) 的 `generate` 生成 `sample` 目录，把文件和目录修改时间设为 Unix 时间 1700000000。单文件样本按文件名顺序拼成 `one.bin`。用 RAR 7.30 创建四份包。

```text
Rar.exe a -cfg- -ma5 -idq -md8m -mt4 -m3 -s- normal.rar sample
Rar.exe a -cfg- -ma5 -idq -md8m -mt4 -m3 -s- single.rar one.bin
Rar.exe a -cfg- -ma5 -idq -md8m -mt4 -m3 -s solid.rar sample
Rar.exe a -cfg- -ma5 -idq -md8m -mt4 -m0 -s- store.rar sample
```

用 `panZip.exe --extract 压缩包 空目录` 测完整解压，另用 `--test 压缩包` 测解码和校验。两项单独计时。对照软件使用同一脚本的 `command` 和 `measure`，预热后各测一次。256 个独立文件这份包，7-Zip 26.06 用时 246 ms，WinRAR 7.30 用时 282 ms，Bandizip 8.03 Beta 用时 301 ms。

[原始耗时和校验值](./rar-3.1.1.json)

</details>

## 3.1.0 压缩与解压对照

![创建 ZIP、解压 ZIP、ZIP64 和固实 7Z 的耗时](../assets/benchmark.svg)

Windows 11 x64 · Core Ultra 7 270K Plus · 24 个逻辑处理器 · 两块 NVMe SSD

图中取各款软件在这台电脑上首次计时的结果。小包先预热一次。Bandizip 8.03 Beta、7-Zip 26.06 和 WinRAR 7.30 沿用此前的同样本记录。计时从进程启动到退出，校验另计。

## 解压 20.15 GiB 的 ZIP64

原包在一块 SSD 上，解出的 10,695 个文件和 387 个目录写到另一块 SSD。3.1.0 的四轮耗时中位数为 **151.71 秒**，峰值工作集中位数为 **86.13 MiB**。3.0.1 沿用此前一次实测。

| 测试 | 3.0.1 | 3.1.0 第一次 | 第二次 | 第三次 | 第四次 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 解压用时 | 157.86 秒 | 153.60 秒 | 149.82 秒 | 158.50 秒 | 141.84 秒 |
| 峰值工作集 | 149.43 MiB | 85.20 MiB | 90.46 MiB | 86.29 MiB | 85.96 MiB |
| 读盘等待中位数 | 4.50 ms | 3.73 ms | 3.03 ms | 4.76 ms | 2.58 ms |
| P95 | 112.17 ms | 78.23 ms | 110.48 ms | 102.97 ms | 99.87 ms |
| P99 | 209.11 ms | 132.77 ms | 190.15 ms | 177.27 ms | 165.69 ms |
| 最长等待 | 325.84 ms | 210.99 ms | 431.72 ms | 299.45 ms | 280.36 ms |
| 超过 100 ms | 86 / 1,406 | 42 / 1,399 | 83 / 1,334 | 80 / 1,427 | 64 / 1,293 |

解压时，测试程序约每 100 毫秒从目标盘的另一份文件读取 4 KiB，绕过系统缓存。P95 表示 95% 的读取在这个时间内完成。单次读取阻塞时不会发起下一次请求。四轮共测 5,453 次，其中 269 次超过 100 毫秒。每次退出后再测 20 秒，共 738 次，最长 5.13 毫秒。

[3.0.1 解压记录](./large-3.0.1-release.json) · [3.0.1 读盘响应](./responsiveness-3.0.1.json) · [3.1.0 四轮及其他试验记录](./zip64-tuning-3.1.0.json)

<details>
<summary>如何核对发布程序与试验数据？</summary>

四条 `compact` 记录使用同一份正式版 EXE，均通过文件清单、CRC32 和 SHA-256 校验。最后三次测试依次使用延长写入间隔的试验版、正式版、试验版。每次清理后至少静置两分钟，再校验原包、检查目标盘空闲率。两次试验版分别耗时 143.26 秒和 166.27 秒，记录标为 `recovery-window`，未计入正式版成绩。

最后三次测试还记录了每分钟超过 100 毫秒的读盘次数，以及每次超出 100 毫秒的部分累计有多久。后两次额外采集卷计数器，便于定位长等待。磁盘缓存、后台任务和盘的状态都会影响结果。

</details>

## 128 MiB 小包解压

| 256 个文件 | 3.0.1 | 3.1.0 |
| --- | ---: | ---: |
| ZIP | 89.61 毫秒 | 90.13 毫秒 |
| 7Z，1 个固实组 | 503 毫秒 | 595 毫秒 |
| 7Z，16 个固实组 | 431 毫秒 | 163 毫秒 |

每版预热一次，交替先后顺序跑 6 轮，取中位数。7-Zip 生成单组样本，panZip 3.0.1 生成多组样本。两版解压同一份包，逐文件核对 SHA-256。[6 轮原始记录](./compare-3.1.0.json)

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
