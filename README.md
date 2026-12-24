<h1 align="center">
  <img src="./assets/sail.png" width="42" height="42" align="absmiddle" alt="">
  panZip
</h1>

<p align="center">
  简体中文 · <a href="./README.en.md">English</a>
</p>

<p align="center">
  Windows 上的便携压缩工具。把 ZIP、7Z 或 RAR 拖进窗口，先预览，再拖出需要的文件。<br>只需一个 EXE，双击就能用。无需安装、配置环境或管理员权限。
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest"><img src="https://img.shields.io/github/v/release/javahbp-cpu/panZip" alt="最新版本"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases"><img src="https://img.shields.io/github/downloads/javahbp-cpu/panZip/total" alt="全部发行附件累计下载量"></a>
  <a href="https://github.com/javahbp-cpu/panZip/stargazers"><img src="https://img.shields.io/github/stars/javahbp-cpu/panZip?style=flat" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip.exe"><img src="./assets/download.svg" width="224" height="50" alt="下载 panZip.exe"></a>
  &nbsp; <a href="#quick-start"><img src="./assets/start.svg" width="156" height="50" alt="快速上手"></a>
</p>

<p align="center">
  Windows x64 · <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v1.8.1">v1.8.1 版本说明与校验值</a>
  &nbsp; · &nbsp; <a href="#linux">Linux 预览版</a>
  &nbsp; · &nbsp; <a href="#benchmark">解压实测</a>
  &nbsp; · &nbsp; <a href="./使用说明.txt">使用手册</a>
</p>

![panZip 1.7.1 在 Windows 11 上打开项目源码包，底栏显示 panZip 7Z 解码](./assets/panzip-7z.png)

<a id="quick-start"></a>

## 第一次用

下载 [panZip.exe](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip.exe)，放到你常用的文件夹。发布页还有更新清单和兼容旧版的附件，只下载 `panZip.exe` 就够了。

双击打开 panZip，把压缩包拖进窗口。选中图片或文本按 `F4` 预览。只要其中几份文件，选中后拖到资源管理器就能取出来。想整包解开，点「解压到」。

比如你下载了一个 `照片.zip`。里面只有一张 `封面.jpg`，智能解压会直接放出这张图。如果里面散着几十张照片，panZip 会把它们放进 `照片` 文件夹。磁盘上已经有这个文件夹，就另建 `照片 (2)`，原来的照片不会被覆盖。

### 在资源管理器里用

打开「工具 → 资源管理器右键菜单」，确认添加。以后右键点文件或文件夹，就能在「panZip」里选压缩或解压方式。**Windows 11 请先点「显示更多选项」**，也可以按 `Shift + F10`。

- 要把几个文件打成一个包，先一起选中，再选「压缩为 ZIP」或「压缩为 7Z」。需要密码时选「加密压缩」。
- 选中一个或多个压缩包，可以解压到当前文件夹、分别解压到同名文件夹，或让 panZip 自动整理。

右键菜单默认关闭，开启后只对当前用户生效，文件关联保持原样。要升级旧菜单或移除菜单，回到同一个设置，按窗口提示操作。

## 常用操作

| 想做什么 | 怎么做 |
| --- | --- |
| 找一个文件 | 按 `Ctrl + F` 搜索文件名，右键选「解压选中项」。搜索只筛选列表，点「解压到」仍会解开整个包。 |
| 批量解压 | 一次拖入多个压缩包，选好保存位置。 |
| 给资料加密 | 在「新建」里选加密压缩。ZIP 支持 AES-256，7Z 还可以隐藏文件名。 |
| 把大文件分卷 | 在「新建 → 高级压缩」里设每卷大小。解压时把所有分卷放在一起，打开第一卷。 |
| 改包里的文件 | 按 `F2` 改名，按 `Ctrl + Enter` 编辑 UTF-8 文本。支持未加密的 ZIP、ZIPX 和 7Z，写回前会备份原包。 |
| 检查下载是否完整 | 按 `F5` 测试。遇到损坏的 ZIP，可用「工具 → 修复 ZIP」把校验通过的文件另存为新包。 |
| 解压前查毒 | 「工具 → 扫描后解压」会调用本机的 Microsoft Defender。 |

## 格式与解压方式

| 操作 | 常见格式 |
| --- | --- |
| 创建和解压 | ZIP、7Z、ZIPX、TAR、TGZ、TBZ2、TXZ、GZ、BZ2、XZ、LZH、ISO、自解压 EXE |
| 打开和提取 | RAR、RAR5、CAB、WIM、DMG、ZST、ASAR、BR、LZ4、UU、UUE、XXE 等 |

### 7Z

从 Windows 版 1.7 起，panZip 能直接读取常见的未加密 7Z。打开这类压缩包时，窗口底部会显示「panZip 7Z 解码」。这时读目录、预览、测试和解压都由 panZip 自己的 C++ 解码器完成，无需启动 `7z.exe`。从 1.8 起，解压 4 MiB 及以上的数据块时，一个线程解码，另一个线程校验文件并写入磁盘。如果几个文件一起压成了固实块，即使只取最后一个文件，也可能要先解码前面的数据。

加密包、分卷包、PPMd 等特殊编码，以及超出自带解码器资源限制的包，仍由内置的 7-Zip 处理。创建和编辑 7Z 也会用到它。兼容组件只在需要时解到用户临时目录，正常退出后清理。电脑上不用另装 7-Zip 或 Java。

### ZIP

从 1.8 起，panZip 直接读取常规 ZIP 的文件列表。单卷 ZIP64 如果只是文件位置超过了 4 GiB，也可以直接读取。遇到其他 ZIP64 结构、未支持的扩展字段或特殊编码时，会调用内置 7-Zip 识别目录。Store 和 Deflate ZIP 可以同时解压多个文件，逐个核对 CRC。默认让程序根据 CPU、文件数量和内存预算决定开多少线程。如果每项压缩前后都不超过 1 MiB，自动解压最多用 12 个线程，减少写盘时的争用。在「工具 → ZIP 解压线程」里可以手动选到 64。

如果包里只有一个大文件，多开线程也不会把它拆开。加密 ZIP、单项超过 256 MiB 的 ZIP 和部分特殊压缩方式会使用兼容引擎。[查看测试数据和格式限制](./功能对照与实测.txt)

<a id="benchmark"></a>

## 解压实测

两份小包来自同一组 256 个文件，共 128 MiB。大包是一个 20.15 GiB 的 ZIP64 文件。表里是从启动程序到解压完成的单次用时，越短越快。

| Windows x64 | ZIP · 128 MiB | 7Z · 128 MiB | ZIP64 · 20.15 GiB |
| --- | ---: | ---: | ---: |
| panZip 1.8.0 | 0.104 s | 0.397 s | 152.78 s |
| Bandizip 8.03 Beta | 0.114 s | 0.530 s | 140.80 s |
| 7-Zip 26.06 | 0.346 s | 0.410 s | 167.10 s |
| WinRAR 7.30 | 0.324 s | 1.058 s | 202.95 s |

表中使用三款对照工具的首轮计时和 panZip 1.8.0 的单独复测结果。1.8.1 修复了更新连接，解压代码没变。20.15 GiB ZIP64 包解压后有 10,695 个文件，panZip 用了 152.78 秒，比 Bandizip 慢 11.98 秒。电脑正常使用，磁盘负载和缓存会影响排名。[查看测试环境、复测脚本和每轮用时](./benchmarks/README.md)

## 更新与下载安全

从 1.6 起，panZip 打开窗口后会检查 GitHub 正式版，之后每 30 分钟检查一次。新版在后台下载，签名和 SHA-256 都通过后，等你正常退出再替换，下次打开就能用。命令行任务不检查更新。程序不会安装常驻服务，也不会向 GitHub 发送压缩包信息。

1.8.1 会读取当前 Windows 用户已启用的手动代理和例外列表。若旧版本直连 GitHub 超时，先手动下载一次新版。

在「工具 → 自动更新」里可以关掉自动检查。想立即检查，点「工具 → 检查更新」。如果你还在用 1.5 或更早的版本，需要先手动下载一次。

<details>
<summary>Windows 提示“未知发布者”，怎么核对文件？</summary>

目前 EXE 没有 Windows 发布者签名。首次下载后，在文件所在目录打开 PowerShell，运行下面的命令，把结果和[发布页](https://github.com/javahbp-cpu/panZip/releases/tag/v1.8.1)的 SHA-256 对照。两边不一致就不要运行。

```powershell
Get-FileHash ./panZip.exe -Algorithm SHA256
```

后续自动更新用程序内置的公钥验证更新清单。这份签名只用于更新校验，Windows 首次下载时仍可能提示未知发布者。

</details>

<details>
<summary>更新后，为什么从右键菜单打开还是旧版？</summary>

启用菜单时，panZip 会把主程序和扩展 DLL 复制到当前用户的 `%LOCALAPPDATA%\panZip\Shell` 目录下，按版本分开存放。这个副本和你下载的 EXE 各自检查更新。旧版菜单可以在新版的「工具 → 资源管理器右键菜单」里升级。移除时请先关闭从菜单打开的窗口。资源管理器占用 DLL 时，文件可能暂时保留。

自动更新需要程序目录可写，且系统能通过 HTTPS 访问 GitHub。下载中断、签名校验失败或文件被占用时，原版会保留。待更新文件可在下次尝试时复用。

</details>

<details>
<summary>Windows 7 能用吗？</summary>

Windows 7 SP1、10 和 11 的 x64 版本共用一个 EXE。32 位 Windows 不支持。

主程序、右键扩展和内置 7-Zip 组件通过了 Win7 静态接口检查。功能测试在 Win11 上完成，尚未在 Win7 实机验证。旧系统要自动更新，需要 TLS 1.2 和有效的根证书。

读取 ISO 不需要额外工具，创建 ISO 则需要支持 ISO 9660 的系统 `tar.exe`，Win7 默认没有。编辑 Office 文档需要本机装有关联的编辑器。

</details>

<details>
<summary>命令行用法</summary>

```powershell
./panZip.exe --pack "资料.zip" "资料"
./panZip.exe --threads=64 --test "资料.zip"
./panZip.exe --extract "照片.7z" "输出"
./panZip.exe --repair "受损.zip" "恢复"
```

`--threads=1` 到 `--threads=64` 用于 ZIP 解压和测试，放在 `--test` 或 `--extract` 前。脚本应等待进程退出，退出码为 0 表示成功。加密包请在窗口里处理。

</details>

<a id="linux"></a>

## Linux 桌面预览版 1.5.1

统信 UOS、银河麒麟等 Linux 桌面用户，可以运行 `uname -m` 查看处理器架构，再按发行版选择安装包。

| CPU | DEB 安装包 | RPM 安装包 | 免安装压缩包 |
| --- | --- | --- | --- |
| Intel / AMD x86_64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-amd64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-amd64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-amd64.tar.gz) |
| ARM64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-arm64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-arm64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-arm64.tar.gz) |
| 龙芯 LoongArch64 新 ABI | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-loong64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-loong64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/panZip-1.5.1-linux-loong64.tar.gz) |

DEB 和 RPM 带有 DDE 右键配置和 Peony 3 菜单插件，安装通常需要管理员授权。没有管理员权限，可以下载 tar.gz，解开后运行 `panzip`。系统需要有 Qt 5 Widgets、libarchive 和对应版本的 libzip。

预览版支持 ZIP、7Z、TAR、TAR.GZ 压缩和解压，也能创建 AES-256 加密 ZIP、搜索文件和批量解压。这个版本还没加入自动更新，7Z 仍使用系统的 libarchive。

目前在 WSL 和 QEMU 用户态环境做过测试，尚未在统信、麒麟实机验证。[查看 Linux 运行库版本和安装说明](./linux/README.md)

## 从源码构建

<details>
<summary>编译 Windows 单文件版</summary>

在 Windows 10 或 11 x64 上，用 PowerShell 7 进入仓库根目录。准备脚本需要系统自带的 `tar.exe`。

```powershell
./src/prepare.ps1
./src/build.ps1
```

脚本会下载并校验 LLVM-MinGW、7-Zip 和所需的 C 库。编译完成后，`panZip.exe` 就在仓库根目录。要替换兼容引擎，可以先更新 `build/7zip-26.06` 里的文件，再重新编译。

</details>

<details>
<summary>单独编译 7Z 解码器</summary>

[seven.hpp](./src/seven.hpp) 负责文件头、固实块和过滤器，[seven_lz.hpp](./src/seven_lz.hpp) 负责 LZMA、LZMA2 和 CRC。两者只依赖 C++17 标准库。下面的测试程序会读取一个 7Z 文件，输出每个文件的字节数和 CRC，不往磁盘写解压结果。

```sh
c++ -std=c++17 -O2 src/test_seven.cpp -o test-seven
./test-seven sample.7z
```

接入其他平台时，给 `inspect` 传入可定位的二进制输入流，用 `extract` 的回调接收各文件的数据。调用方负责创建空目录和空文件，在校验成功后保存结果。默认字典上限 128 MiB，可通过 `Limits` 调低。目录、过滤器和其他缓冲区会另外占用内存。目前已在 Windows 和 Linux 上编译验证，尚未在 Android 和 iOS 上编译或实测。

</details>

<details>
<summary>运行回归测试</summary>

使用 Python 3.9 或更新版本，在普通权限的 PowerShell 里运行。如果上一步编译后停在 `build` 目录，先返回仓库根目录。测试脚本会获取指定版本的 libarchive RAR 样本，并校验其 SHA-256。

```powershell
python src/test_win7.py
python src/prepare_samples.py
python src/test_portable.py
python src/test_seven.py
./src/test_pro.ps1
```

`test_win7.py` 使用 [YY-Thunks 的 Win7 接口清单](https://github.com/Chuyu-Team/YY-Thunks/tree/6214e558dcbd9f21c78b51e45787d290701aa4b8/src/YY.Depends.Analyzer/Config)，校验下载摘要、嵌入文件、架构、系统版本和静态导入。

`test_portable.py` 把 EXE 复制到空目录，移除 Java 配置，把 PATH 限定为 System32，再运行格式、并发和清理测试。`test_seven.py` 把 TEMP 和 TMP 指向一个普通文件，让兼容引擎无法解出，再逐文件比对 7Z 解压结果。`test_pro.ps1` 会尝试用 Defender 扫描一个临时生成的正常 ZIP。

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

## 第三方组件

[7-Zip 26.06](https://github.com/ip7z/7zip) · [libdeflate 1.25](https://github.com/ebiggers/libdeflate) · [Brotli 1.2.0](https://github.com/google/brotli) · [LZ4 1.10.0](https://github.com/lz4/lz4) · [yyjson 0.12.0](https://github.com/ibireme/yyjson)

许可声明可在「工具 → 第三方许可」中查看。[下载对应版本的 7-Zip 源码](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.1/7z2606-src.tar.xz)。
