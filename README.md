<p align="right">
  简体中文 · <a href="./README.en.md">English</a>
</p>

<h1 align="center">
  <img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/sail.png" width="40" height="40" align="absmiddle" alt="">
  panZip · Windows 免费解压软件
</h1>

<p align="center">
  右键批量解压 ZIP、RAR 和 7Z，或直接在多个压缩包里找文件。<br>
  单个 EXE，免安装，无需管理员权限。
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest"><img src="https://img.shields.io/github/v/release/javahbp-cpu/panZip" alt="最新版本"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases"><img src="https://img.shields.io/github/downloads/javahbp-cpu/panZip/panZip.exe?displayAssetName=false&amp;label=EXE%20downloads" alt="各版本 panZip.exe 下载次数，含自动升级"></a>
  <a href="https://github.com/javahbp-cpu/panZip/stargazers"><img src="https://img.shields.io/github/stars/javahbp-cpu/panZip?style=flat" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip.exe"><img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/download.svg" width="224" height="50" alt="下载 Windows x64 版 panZip.exe"></a><br>
  Windows x64 · 6.6 MiB · <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v2.5.5">版本说明与校验值</a>
</p>

<p align="center">
  <a href="#quick-start">快速上手</a> &nbsp;·&nbsp;
  <a href="#batch">右键解压</a> &nbsp;·&nbsp;
  <a href="#resume">断点续解</a> &nbsp;·&nbsp;
  <a href="#search">包内搜索</a> &nbsp;·&nbsp;
  <a href="#benchmark">性能实测</a> &nbsp;·&nbsp;
  <a href="#linux">Linux</a> &nbsp;·&nbsp;
  <a href="https://github.com/javahbp-cpu/panZip/issues">反馈</a>
</p>

<a id="extract"></a>

## 解压前先看文件放在哪

点「解压到」，选目录时就能看到预计生成的名称、文件数和大小。智能解压会把 `资料/资料/清单.csv` 整理成 `资料/清单.csv`。如果外层还有别的文件，就保留原结构。

**同名文件怎么处理？** 单包解压时可以对照大小和修改时间。拿不准就选「保留两份」，新文件会自动编号。

<p align="center"><img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/panzip-conflict.png" width="625" alt="解压时比较同名文件的大小和修改时间"></p>

同名文件夹不会合并。批量解压、解压任务和命令行会自动保留两份。

<a id="pack"></a>

## 多个文件，打一个包还是分开压？

把文件拖进窗口，默认合成一个包。勾选**分别压缩**，就会按原名各打一个包。比如选中三个月的报表，能得到 `一月.zip`、`二月.zip` 和 `三月.zip`。

<p align="center"><img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/panzip-pack.png" width="663" alt="新建压缩包，选中三个月的报表"></p>

- **格式和等级**可以记住。想试试适合这批文件的设置，点「采用推荐」。
- **密码与分卷**按需展开。选 ZIP 或 7Z，填入每卷大小即可分卷。每组单独放一个文件夹。

<details>
<summary>右键菜单太长，怎么只留常用的几项？</summary>

打开「工具 → 自定义右键菜单」，取消勾选不常用的命令。选中一行，用「上移」「下移」调整顺序，最后点「保存」。

<p align="center"><img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/panzip-menu.png" width="523" alt="勾选右键命令并调整顺序"></p>

</details>

<a id="resume"></a>

## ZIP 断点续解怎么用？

**从主窗口或右键解压整个 ZIP**，压缩包或解压后的内容达到 2 GiB 时，支持续解的 ZIP 会自动保存进度。中断后，用原来的方式解压到同一目录，程序会跳过大小和 CRC 都匹配的文件。

**小包也想保存进度**，按 **Ctrl + J** 打开「解压任务」，保留默认勾选的「ZIP 断点续解」。下次重新添加原包，选原目录，点「开始」。

一次可以添加多个包。某个包失败，队列会接着往下走。双击任务查看原因，处理好后点「重试失败项」。

<details>
<summary>哪些文件可以续解？进度放在哪里？</summary>

- 支持 ZIP 并行引擎能处理的普通未加密 ZIP。压缩方式为 Store 或 Deflate，每个文件压缩前后都不超过 256 MiB。中断时没写完的文件会从头解压。
- 进度放在解压目录的 `.panZip-*.partial` 文件夹里，完成后自动清理。请勿往里面放文件。确定不再续解时，可在停止任务后删除对应的进度文件夹。
- 内置 7Z 解码器支持暂停和继续，退出后要从头解压。兼容模式不支持暂停。仅解压选中文件、扫描后解压和兼容模式都不保存进度。

</details>

<a id="search"></a>

## 跨压缩包搜索，不用先解压

按 **Ctrl + Shift + F**，选文件夹。知道文件名就搜 `合同` 或 `.xlsx`。只记得正文里写过「到货日期」，可以切换到「文本内容」。

![在 ZIP 和 7Z 的 CSV、TXT 文件中搜索到货日期](https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/panzip-text-search.png)

双击图片或文本就能预览。点「提取到」只取选中的文件，保留包内目录。点「打开原包」会定位到它在包里的位置。

<details>
<summary>能搜哪些压缩包？</summary>

Windows 版支持 ZIP、7Z、RAR、ZIPX、TAR、JAR 和 APK，默认包含子文件夹。正文搜索支持 2 MiB 以内的 TXT、日志、CSV 和常见代码文件，跳过加密内容。Word、PDF、图片和嵌套压缩包里的正文不在搜索范围内。文件名加密或无法读取的包会跳过。停止后仍可查看已有结果。最多显示 10,000 项，路径过长时可能提前停止。

</details>

<a id="benchmark"></a>

## 性能实测

下图记录了 panZip 2.4.3 和另外三款工具在同一台电脑上的压缩、解压用时。

[![panZip 2.4.3、Bandizip、7-Zip 和 WinRAR 压缩与解压用时](https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.4.3/assets/benchmark.svg)](https://github.com/javahbp-cpu/panZip/blob/v2.4.3/benchmarks/README.md)

同机同样本，各取一次计时。其他软件沿用历史数据。[测试环境和原始记录](https://github.com/javahbp-cpu/panZip/blob/v2.4.3/benchmarks/README.md)

<a id="quick-start"></a>

## RAR、7Z 和 ZIP 文件怎么打开？

Windows 7 SP1、10 和 11 的 64 位系统都可以用。下载 [panZip.exe](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip.exe)，双击运行，把压缩包拖进窗口。也可以按 `Ctrl + O` 选文件，不用另装解压软件。主窗口和常用对话框跟随 Windows 的深浅色设置，跨屏时会按显示器的缩放比例调整布局。

| 想做什么 | 怎么操作 |
| --- | --- |
| 双击压缩包用 panZip 打开 | 点「工具 → 文件关联」，再到 Windows 设置里为 ZIP、RAR 或 7Z 选择 panZip。 |
| 只取几个文件 | 按 `Ctrl + F` 搜索，选中文件后拖到资源管理器。按 `F4` 可预览图片或文本。 |
| 解开整个包 | 点「解压到」，选择保存位置。搜索只筛选列表，解压范围仍是整个包。 |
| 给大文件选盘 | 待解压的文件合计达到 2 GiB 时，点「解压到」。如果有空间足够的独立硬盘，窗口会显示快捷入口。保存位置由你选。 |
| 批量解压多个压缩包 | 一次拖入多个包，选好保存位置，panZip 会自动整理。 |
| 新建 ZIP 或 7Z | 点「新建」，添加文件或文件夹。需要密码时选「加密压缩」。 |
| 压成 `.tar.gz` | 右键文件夹 →「panZip」→「压缩为 TAR.GZ」。 |

**智能解压**会根据包里的内容决定是否新建文件夹。如果 `照片.zip` 里只有一张 `封面.jpg`，它会直接解出这张图。如果包里散着几十张照片，它会新建 `照片` 文件夹。想保留包里的完整目录结构，可右键选「解压到同名文件夹」。

<a id="batch"></a>

### Windows 11 怎么右键批量解压？

先双击运行一次 panZip。在资源管理器里选中多个压缩包，按 `Shift + F10`，选「panZip → 解压到同名文件夹」。每个包会解到各自的文件夹里。

用鼠标操作时，Windows 11 先右键点「显示更多选项」。Windows 10 可以直接在右键菜单里找 panZip。菜单只对当前用户生效，不改文件关联。

右键压缩或解压时，panZip 不会打开主窗口。时间稍长才会显示进度，完成后自动关闭。要看包里的文件，选「打开压缩包」。

<details>
<summary>分卷、加密、编辑和查毒</summary>

| 想做什么 | 怎么操作 |
| --- | --- |
| 给资料加密 | 在「新建」里选加密压缩。ZIP 支持 AES-256，7Z 还可以隐藏文件名。 |
| 把大文件分卷 | 在「密码与分卷」里设每卷大小。解压时把所有分卷放在一起，打开第一卷。 |
| 改包里的文件 | 按 `F2` 改名，按 `Ctrl + Enter` 编辑 UTF-8 文本。支持未加密的 ZIP、ZIPX 和 7Z，写回前会备份原包。 |
| 解压前查毒 | 「工具 → 扫描后解压」会调用本机的 Microsoft Defender。 |

[查看完整使用手册](https://github.com/javahbp-cpu/panZip/blob/v2.5.5/使用说明.txt)

</details>

## 格式与解压方式

| 操作 | 常见格式 |
| --- | --- |
| 创建和解压 | ZIP、7Z、ZIPX、TAR、TAR.GZ、TAR.BZ2、TAR.XZ、TGZ、TBZ2、TXZ、GZ、BZ2、XZ、LZH、ISO、自解压 EXE |
| 打开和提取 | RAR、RAR5、CAB、WIM、DMG、ZST、ASAR、BR、LZ4、UU、UUE、XXE 等 |

**RAR 解压**　支持直接打开加密 RAR 和分卷包。把所有分卷放在一起，从 `.part2.rar` 或 `.r00` 打开也可以。想先预览加密内容，点「工具 → 使用密码打开」。

ZIP 包里有多个文件时，可以并行解压，最多能设 64 个线程。这个设置只对 ZIP 生效。解压固实 7Z 时，即使只取最后一个文件，也可能需要解码前面的内容。

<details>
<summary>ZIP 多线程解压和 ZIP64 支持范围</summary>

panZip 直接读取常规 ZIP 的文件列表。单卷 ZIP64 如果只是文件位置超过了 4 GiB，也可以直接读取。遇到其他 ZIP64 结构、未支持的扩展字段或特殊编码时，会调用内置 7-Zip 识别目录。Store 和 Deflate ZIP 可以同时解压多个文件，逐个核对 CRC。默认让程序根据 CPU、文件数量和内存预算决定开多少线程。如果每项压缩前后都不超过 1 MiB，自动解压最多用 12 个线程，减少写盘时的争用。在「工具 → ZIP 解压线程」里，最多可以选 64 个解码线程。

压缩包或待解压内容达到 2 GiB 时，自动模式最多用 4 个线程解码，由 1 个线程顺序写盘。可用内存越少，允许排队的数据量越小。磁盘忙时，程序会放慢写入。

如果包里只有一个大文件，多开线程也不会把它拆开。加密 ZIP、单项超过 256 MiB 的 ZIP 和部分特殊压缩方式会使用兼容引擎。[查看测试数据和格式限制](https://github.com/javahbp-cpu/panZip/blob/v2.5.5/功能对照与实测.txt)

</details>

<details>
<summary>内置 7Z 解码器和兼容模式</summary>

Windows 版 panZip 能直接读取常见的未加密 7Z。打开这类压缩包时，窗口底部会显示「panZip 7Z 解码」。这时读目录、预览、测试和解压都由 panZip 自己的 C++ 解码器完成，无需启动 `7z.exe`。解压 4 MiB 及以上的数据块时，一个线程解码，另一个线程校验文件并写入磁盘。如果几个文件一起压成了固实块，即使只取最后一个文件，也可能要先解码前面的数据。

加密包、分卷包、PPMd 等特殊编码，以及超出自带解码器资源限制的包，仍由内置的 7-Zip 处理。创建和编辑 7Z 也会用到它。兼容组件只在需要时解到用户临时目录，正常退出后清理。电脑上不用另装 7-Zip 或 Java。

</details>

## 解压常见问题

<details>
<summary>提示需要下一分卷，应该打开哪个文件？</summary>

把所有分卷放在同一个文件夹，保留原文件名。打开 `资料.7z.002`、`资料.zip.002` 或 `资料.part2.rar`，panZip 会自动找首卷。多选同一组只处理一次。

缺首卷或中间卷时，按提示补齐对应文件。如果编号连续但仍然打不开，请检查末卷是否已下载完整。

</details>

<details>
<summary>ZIP 解压后中文文件名乱码怎么办？</summary>

普通 ZIP 会逐个识别文件名，能处理同一个包里混用的 UTF-8 和 GBK。若仍有乱码，解压前打开「工具 → 文件名编码」，中文文件名可以试「简体中文 GBK」或「UTF-8」，日文可以试「日文 Shift-JIS」。确认列表里的文件名正常后再解压。

</details>

<details>
<summary>解压速度慢，开 64 个线程有用吗？</summary>

先看包里有几个文件。常规 ZIP 里的多个文件可以同时解压，只有一个大文件时，多开线程帮不上忙。7Z 解码不受 ZIP 线程设置影响。[查看大包和小包的实测用时](#benchmark)

</details>

<details>
<summary>ZIP 解压失败，怎么检查和修复？</summary>

按 `F5` 测试完整性。遇到兼容问题，可以试「工具 → 兼容模式解压」。如果文件已经损坏，优先重新下载。拿不到原包时，再用「工具 → 修复 ZIP」把能通过校验的文件另存为新包。

</details>

## 下载安全与更新

<details>
<summary>Windows 提示“未知发布者”，怎么核对文件？</summary>

目前 EXE 没有 Windows 发布者签名。首次下载后，在文件所在目录打开 PowerShell，运行下面的命令，把结果和[发布页](https://github.com/javahbp-cpu/panZip/releases/tag/v2.5.5)的 SHA-256 对照。两边不一致就不要运行。

```powershell
Get-FileHash ./panZip.exe -Algorithm SHA256
```

后续自动更新用程序内置的公钥验证更新清单。这份签名只用于更新校验，Windows 首次下载时仍可能提示未知发布者。

</details>

<details>
<summary>如何检查更新或关闭自动更新？</summary>

主窗口打开时和之后每 30 分钟，panZip 会检查一次 GitHub 正式版。**点「下载更新」才会下载新版**。下载时，底部会显示进度和预计剩余时间。看到「已验证」后，关掉所有 panZip 窗口。更新成功后，下次打开同一份程序会提示新版本号。如果提示文件被占用，关闭占用它的程序后点「重试」。

点「暂不更新」，这个版本就不再提醒。想重新选择，点「工具 → 检查更新」。

「工具 → 自动检查更新」可以关闭定时检查。右键压缩、解压和命令行任务不会检查更新。2.4.1 及更早版本仍按原来的设置更新。

</details>

<details>
<summary>更新后，要重新安装右键菜单吗？</summary>

不用。首次打开或更新后，panZip 会自动注册菜单。

**看不到菜单，或点了没反应？** 打开「工具 → 右键菜单诊断」，点「开始复现」。在资源管理器里单选本地 ZIP，按 `Shift + F10` 停留一秒。看到 panZip 就展开子菜单，再点「结束复现」。报告会告诉你资源管理器是否调用了组件、传统菜单里有没有检测到 panZip，以及点击命令后程序是否启动。

如果使用火绒，在「安全日志」筛选故障时段，点「导出本页日志」，再回到 panZip 点「导入火绒日志」。支持常见 CSV、TSV 和分行文本，最大 8 MiB。仅有同名文件或“仅记录”不能确认拦截。点「复制报告」即可反馈，无需发送整份日志。

按 `Shift + F10` 仍看不到菜单时，可在菜单设置中试用兼容菜单。兼容菜单仅支持单选，切回标准菜单可恢复多选和自定义命令。

从 2.4.1 起，选择「移除菜单」后，重新打开或更新都不会再自动添加。

自动更新需要程序目录可写，且系统能通过 HTTPS 访问 GitHub。下载中断、签名校验失败或文件被占用时，原版会保留。待更新文件可在下次尝试时复用。

</details>

<details>
<summary>Windows 7 能用吗？</summary>

Windows 7 SP1、10 和 11 的 x64 版本共用一个 EXE。32 位 Windows 不支持。

旧系统要自动更新，需要 TLS 1.2 和有效的根证书。

读取 ISO 不需要额外工具，创建 ISO 则需要支持 ISO 9660 的系统 `tar.exe`，Win7 默认没有。编辑 Office 文档需要本机装有关联的编辑器。

</details>

<details>
<summary>命令行用法</summary>

```powershell
./panZip.exe --pack "资料.zip" "资料"
./panZip.exe --threads=64 --test "资料.zip"
./panZip.exe --extract "照片.7z" "输出"
./panZip.exe --resume "资料.zip" "输出"
./panZip.exe --repair "受损.zip" "恢复"
```

`--threads=1` 到 `--threads=64` 用于 ZIP 解压和测试，放在 `--test`、`--extract` 或 `--resume` 前。`--resume` 只接受支持续解的 ZIP，重新执行同一条命令即可续解。脚本应等待进程退出，退出码为 0 表示成功。加密包请在窗口里处理。

</details>

<a id="linux"></a>

## Linux 桌面预览版 1.5.1

统信 UOS、银河麒麟等 Linux 桌面用户，可以运行 `uname -m` 查看处理器架构，再按发行版选择安装包。

| CPU | DEB 安装包 | RPM 安装包 | 免安装压缩包 |
| --- | --- | --- | --- |
| Intel / AMD x86_64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-amd64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-amd64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-amd64.tar.gz) |
| ARM64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-arm64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-arm64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-arm64.tar.gz) |
| 龙芯 LoongArch64 新 ABI | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-loong64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-loong64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-loong64.tar.gz) |

DEB 和 RPM 带有 DDE 右键配置和 Peony 3 菜单插件，安装通常需要管理员授权。没有管理员权限，可以下载 tar.gz，解开后运行 `panzip`。系统需要有 Qt 5 Widgets、libarchive 和对应版本的 libzip。

预览版支持 ZIP、7Z、TAR、TAR.GZ 压缩和解压，也能创建 AES-256 加密 ZIP、搜索文件和批量解压。这个版本还没加入自动更新，7Z 仍使用系统的 libarchive。

[查看 Linux 运行库版本和安装说明](./linux/README.md)

## 构建与测试

<details>
<summary>编译 Windows 单文件版</summary>

在 Windows 10 或 11 x64 上，用 PowerShell 7 进入仓库根目录。准备脚本需要系统自带的 `tar.exe`。

```powershell
./src/prepare.ps1
./src/build.ps1
```

脚本会下载并校验 LLVM-MinGW、7-Zip 和所需的 C 库。编译完成后，`panZip.exe` 就在仓库根目录。[构建脚本](./src/build_7zip.ps1) 用 `DISABLE_RAR=1` 从源码编译 `7z.dll`，不解包受限的 RAR 解码源码。打包时会核对 DLL 的 SHA-256，不能直接换成官方完整版。

</details>

<details>
<summary>单独编译 RAR 解码器</summary>

从 Windows 2.5.0 起，panZip 用自己的解码器读取常见的 RAR 1.x 到 RAR5 文件。内置的 7-Zip 已禁用 RAR 模块。

解压加密包时，按提示输入密码。早期 DOS 版 RAR 的密码按系统 OEM 代码页读取。想先预览，点「工具 → 使用密码打开」。分卷放在同一目录，从 `.part2.rar` 或 `.r00` 打开也可以。

下面的 C++17 示例只检查未加密的单卷包。它只使用标准库，核对每个文件的长度和校验值，不写出文件。返回 0 表示校验通过，2 表示暂不支持该特性，3 表示读取或校验失败。

```sh
c++ -std=c++17 -O2 src/test_rar.cpp -o test-rar
./test-rar sample.rar
```

RAR5 支持 BLAKE2sp 校验。字典按需分配，最大 64 GiB。测试用完整压缩流回溯了 128 MiB 加 1 字节，另用预置数据验证了 64 GiB 的回溯边界。

旧包测试覆盖了 RAR 1.4、1.5 和 2.02 加密文件、早期分卷、音频压缩和 PPMd 模型重置。自定义 RAR VM 过滤器可以串联，也可以改变输出长度。超过指令或内存限制时，解压会停止。

</details>

<details>
<summary>单独编译 7Z 解码器</summary>

[seven.hpp](./src/seven.hpp) 负责文件头、固实块和过滤器，[seven_lz.hpp](./src/seven_lz.hpp) 负责 LZMA、LZMA2 和 CRC。两者只依赖 C++17 标准库。下面的测试程序会读取一个 7Z 文件，输出每个文件的字节数和 CRC，不往磁盘写解压结果。

```sh
c++ -std=c++17 -O2 src/test_seven.cpp -o test-seven
./test-seven sample.7z
```

接入其他平台时，给 `inspect` 传入可定位的二进制输入流，用 `extract` 的回调接收各文件的数据。调用方负责创建空目录和空文件，在校验成功后保存结果。默认字典上限 128 MiB，可通过 `Limits` 调低。目录、过滤器和其他缓冲区会另外占用内存。

</details>

<details>
<summary>运行回归测试</summary>

使用 Python 3.9 或更新版本，在普通权限的 PowerShell 里运行。如果上一步编译后停在 `build` 目录，先返回仓库根目录。测试脚本会获取 libarchive、rarfile、SharpCompress、junrar 和 rars 的指定版本样本，并校验其 SHA-256。

```powershell
python src/test_win7.py
python src/prepare_samples.py
python src/test_portable.py
python src/test_resume.py
./src/test_tasks.ps1
python src/test_seven.py
python src/test_rar.py
./src/test_pro.ps1
```

`test_rar.py` 核对文件路径和内容哈希，检查缺卷、错卷、损坏数据与旧版过滤器。`test_pro.ps1` 用公开的测试密码验证加密目录、文件预览、选中提取和输错密码后的清理。

`test_win7.py` 使用 [YY-Thunks 的 Win7 接口清单](https://github.com/Chuyu-Team/YY-Thunks/tree/6214e558dcbd9f21c78b51e45787d290701aa4b8/src/YY.Depends.Analyzer/Config)，校验下载摘要、嵌入文件、架构、系统版本和静态导入。

`test_portable.py` 把 EXE 复制到空目录，移除 Java 配置，把 PATH 限定为 System32，再运行格式、并发和清理测试。`test_resume.py` 强制中断测试进程后验证续解结果。`test_tasks.ps1` 在隐藏窗口中检查压缩设置、菜单排序、暂停、继续、停止和重试。`test_seven.py` 把 TEMP 和 TMP 指向一个普通文件，让兼容引擎无法解出，再逐文件比对 7Z 解压结果。`test_pro.ps1` 会尝试用 Defender 扫描一个临时生成的正常 ZIP。

</details>

<details>
<summary>Windows 11 一级菜单的开发支持</summary>

`src/shell.cpp` 实现了原生 IExplorerCommand 扩展，`src/AppxManifest.xml` 提供了文件与目录的稀疏包注册声明。构建时主程序将 `build/panZipShell.dll` 嵌入 EXE。当前公开版仅注册传统子菜单。

若要发布一级菜单，需要用获授权的证书主体替换清单中的 Publisher，按 [Microsoft 的身份包文档](https://learn.microsoft.com/windows/apps/desktop/modernize/grant-identity-to-nonpackaged-apps)将清单和 `assets/sail.png` 放到打包目录根部，构建、签名并注册稀疏包。外部目录应同时包含 `panZip.exe` 和 `panZipShell.dll`。避免与传统菜单同时注册。当前版本未验证已签名包的一级菜单行为。

</details>

<details>
<summary>发布和验证 Windows 自动更新</summary>

正式版发布 `panZip.exe` 和 `panZip.update`。为让 1.6 和 1.7.0 用户也能自动升级，还要把这两份文件按原文件名 `FengZip.exe` 和 `FengZip.update` 各上传一份。标签为 `v主版本.次版本.补丁号`。版本号须与资源和 `src/update.hpp` 一致。发布者在持有项目专用 Windows CNG 密钥的账户下运行以下命令。

```powershell
./src/sign_update.ps1
./src/test_update.ps1
```

脚本核对公钥后，用 ECDSA P-256 和 SHA-256 签署包含平台、版本、长度和摘要的清单。仓库只保存公钥。发布后用 `./src/test_update.ps1 -Live` 通过 GitHub 正式下载地址复测。测试仅替换隔离目录中的模拟旧版。若签名密钥丢失，已有客户端无法信任新密钥，须手动安装含新公钥的版本。

</details>

## 发布安全

[Code signing policy](./CODE_SIGNING.md) · [隐私说明与卸载方法](./PRIVACY.md) · [Windows 构建记录](https://github.com/javahbp-cpu/panZip/actions/workflows/windows.yml)

## 开源许可

panZip 自有代码采用 [GNU GPL 第 3 版](./LICENSE)（`GPL-3.0-only`）。你可以使用、修改和商用。向他人分发原版或修改版时，请保留许可和版权声明，按 GPL 第 3 版的要求提供对应源码。仅供自己使用的修改无需公开。

第三方组件保留各自的许可。Windows 2.5.5 内置的 7-Zip 组件适用 LGPL 和 BSD 许可。

## 第三方组件

[7-Zip 26.06](https://github.com/ip7z/7zip) · [libdeflate 1.25](https://github.com/ebiggers/libdeflate) · [Brotli 1.2.0](https://github.com/google/brotli) · [LZ4 1.10.0](https://github.com/lz4/lz4) · [yyjson 0.12.0](https://github.com/ibireme/yyjson)

许可声明可在「工具 → 第三方许可」中查看。[下载对应版本的 7-Zip 源码](https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz)。
