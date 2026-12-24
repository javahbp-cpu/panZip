<h1 align="center">
  <img src="./assets/sail.png" width="42" height="42" align="absmiddle" alt="">
  风帆压缩 FengZip
</h1>

<p align="center">
  Windows 单文件版支持 ZIP、7Z、RAR 解压和文件预览。<br>
  下载后双击即可使用，无需安装、配置环境或管理员权限。<br>
  <a href="#linux">统信 UOS / 银河麒麟等 Linux 桌面预览版</a>
</p>
<p align="center">
  <a href="https://github.com/javahbp-cpu/FengZip/releases/download/v1.6.0/FengZip.exe"><img src="./assets/download.svg" width="224" height="50" alt="下载 FengZip.exe"></a>
  &nbsp;
  <a href="#quick-start"><img src="./assets/start.svg" width="156" height="50" alt="快速上手"></a>
</p>
<p align="center">
  Windows 10 / 11 x64 · Windows 7 SP1 x64 兼容版 &nbsp; · &nbsp; v1.6.0 &nbsp; · &nbsp;
  <a href="https://github.com/javahbp-cpu/FengZip/releases/tag/v1.6.0">版本说明与校验值</a> &nbsp; · &nbsp;
  <a href="./使用说明.txt">使用手册</a>
</p>

---

<a id="quick-start"></a>

## Windows 第一次使用

1. **下载** [FengZip.exe](https://github.com/javahbp-cpu/FengZip/releases/download/v1.6.0/FengZip.exe)，放到桌面或常用文件夹。只需这一个文件。
2. **双击打开**，把压缩包拖进窗口。想先看看内容，选中文件按 `F4`。
3. **点击「解压到」**，选择保存位置。只想拿出几个文件，选中后拖到资源管理器即可。

压缩包里有多个顶层文件时，风帆会按包名建一个文件夹。遇到同名文件或文件夹，会自动加上 `(2)`、`(3)`，保留原来的内容。

### 能直接解压 7z 吗？

可以。Windows 版把 7-Zip 引擎打包在 EXE 中，第一次使用也无需联网下载。启动时会把组件写入用户临时目录，正常退出后自动清理。

### Windows 自动更新

**1.6 起默认开启。** 打开窗口约 1 秒后检查一次，之后每 30 分钟检查 GitHub 最新正式版。发现新版后后台下载，校验签名与 SHA-256，等正常退出时替换当前程序。下次打开就是新版。不会强制重启、添加常驻服务或上传压缩包信息。命令行任务不会检查更新。

- **工具 → 自动更新** 可关闭或重新开启，设置保存在当前用户下。**工具 → 检查更新** 可主动检查并下载。
- 需要程序目录可写，系统能够通过 HTTPS 访问 GitHub。下载未完成、签名错误或原文件被占用时保留原版。长时间占用可能留下待更新文件，下次更新时可复用。
- 1.5 及以前的版本需要手动下载一次。右键菜单使用单独的程序副本，旧菜单需在新版主程序里升级一次。之后两个副本分别在运行时检查更新。
- 首次下载只要 EXE。更新用的 `FengZip.update` 由程序自动获取。它的专用签名保护后续更新，不改变 Windows 对首次下载的发布者提示。

### 64 线程怎么开？

多文件 ZIP 解压和测试默认按逻辑处理器数量、文件数量及内存预算自动调度。可在 **工具 → ZIP 解压线程** 调整当前窗口的上限，最高 64。单个文件不会被拆成 64 份。7Z 等格式由内置引擎处理。

<a id="linux"></a>

## Linux 预览版 1.5.0

| CPU | DEB 安装包 | RPM 安装包 | 免安装压缩包 |
| --- | --- | --- | --- |
| Intel / AMD x86_64 | [DEB](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-amd64.deb) | [RPM](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-amd64.rpm) | [tar.gz](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-amd64.tar.gz) |
| ARM64 | [DEB](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-arm64.deb) | [RPM](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-arm64.rpm) | [tar.gz](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-arm64.tar.gz) |
| 龙芯 LoongArch64 新 ABI | [DEB](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-loong64.deb) | [RPM](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-loong64.rpm) | [tar.gz](https://github.com/javahbp-cpu/FengZip/releases/download/v1.5.0/FengZip-1.5.0-linux-loong64.tar.gz) |

Linux 预览版暂未加入自动更新。运行 `uname -m` 查看 CPU 架构。支持 ZIP、7Z、TAR、TAR.GZ 压缩和解压，提供 AES-256 加密 ZIP、搜索、批量解压和线程选择。DEB 和 RPM 包含 DDE 右键配置、Peony 3 菜单插件，安装通常需要管理员授权。tar.gz 可用普通用户运行，需要系统已有 Qt 5 Widgets、libarchive 和匹配的 libzip。

已在 WSL 和 QEMU 用户态环境测试，尚未在统信、麒麟实机验证。请先查看 [Linux 运行库版本、安装与构建说明](./linux/README.md)。以下操作说明适用于 Windows。

## Windows 7 可以用吗？

1.4 版面向 **Windows 7 SP1 64 位** 增加兼容支持。下载上面的同一个 EXE 即可，无需另装运行库。32 位 Windows 不支持。

主程序、右键扩展和内置 7-Zip 组件已经通过 Win7 系统接口静态检查。功能回归在 Win11 上完成，尚未在 Win7 实机验证。Win7 默认没有系统 `tar.exe`，可以读取 ISO，创建 ISO 需系统支持。扫描功能需可用的 Microsoft Defender。

## 右键压缩和解压

打开 **工具 → 资源管理器右键菜单**，确认添加。如果开启过 1.3、1.4 或 1.5 版子菜单，或在同一路径开启过 1.2 版菜单，使用新版主程序点「是」可升级。选「否」只移除旧菜单。

选中文件或文件夹后，右键展开 **风帆压缩**。Windows 11 请先点「显示更多选项」，也可以直接按 `Shift + F10`。

| 选中的内容 | 可用操作 |
| --- | --- |
| 文件或文件夹，可多选 | 添加到压缩包、压缩为 ZIP、压缩为 7Z、加密压缩 |
| 一个压缩包 | 还能打开查看，或选择下方三种解压方式 |
| 多个压缩包 | 还能批量解压到当前文件夹、解压到同名文件夹或智能解压 |

例如，`照片.zip` 里只有 `封面.jpg`，智能解压会直接放出这张照片。若包里有多张散放的照片，智能解压会自动建一个 `照片` 文件夹。需要固定目录结构时，可明确选择「解压到同名文件夹」或「解压到当前文件夹」。

## 日常用法

| 想做什么 | 怎么操作 |
| --- | --- |
| 在大压缩包里找文件 | 按 `Ctrl + F` 搜索文件名，选中后右键选择「解压选中项」。 |
| 一次解开多个包 | 同时拖入多个压缩包，选择一个输出目录。 |
| 发送加密资料 | 在「新建」里选择加密压缩。ZIP 支持 AES-256，7Z 还可以隐藏文件名。 |
| 把大文件分卷 | 在「新建」里选择高级压缩，设置分卷大小。解压时把各卷放在一起，打开第一卷。 |
| 修改包内文件 | 用 `F2` 重命名，或按 `Ctrl + Enter` 编辑 UTF-8 文本。支持未加密的 ZIP、ZIPX 和 7Z，写回前自动备份原包。 |
| 检查下载是否完整 | 按 `F5` 测试。ZIP 损坏时可用「工具 → 修复 ZIP」把校验通过的文件另存为新包。 |
| 解压前扫描 | 选择「工具 → 扫描后解压」，调用本机 Microsoft Defender。 |

## 支持哪些格式

| 操作 | 常见格式 |
| --- | --- |
| 创建和解压 | ZIP、7Z、ZIPX、TAR、TGZ、TBZ2、TXZ、GZ、BZ2、XZ、LZH、ISO、自解压 EXE |
| 打开和提取 | RAR、RAR5、CAB、WIM、DMG、ZST、ASAR、BR、LZ4、UU、UUE、XXE 等 |

普通 Store 和 Deflate ZIP 可以并行解压，并逐个文件核对 CRC。加密包、特殊压缩方式和大条目会交给内置的 7-Zip 处理。[查看测试结果和格式限制](./功能对照与实测.txt)

## 常见问题

<details>
<summary><strong>要装 Java、7-Zip 或运行库吗？</strong></summary>

不用。1.2 版已去掉 Java 依赖，也不用复制旧版的 `engine` 文件夹。启动时，程序将内置的 7-Zip 组件解到用户临时目录，正常退出后清理。请确保临时目录可写，并允许从中运行程序。

创建 ISO 需要 Windows 自带的 `tar.exe` 支持 ISO 9660。编辑 Office 文档需要本机有关联的编辑器。这两项都不影响普通 ZIP、7Z 和 RAR 的解压。

</details>

<details>
<summary><strong>会改默认应用或添加右键菜单吗？</strong></summary>

默认不会。启用菜单后，主程序副本和扩展 DLL 保存在当前用户的 `%LOCALAPPDATA%\FengZip\Shell\1.6.0`。无需管理员权限。要移除，关闭从菜单启动的窗口，再从「工具 → 资源管理器右键菜单」注销。资源管理器仍在使用 DLL 时，文件可能暂时保留。

</details>

<details>
<summary><strong>Windows 提示发布者未知，怎样核对下载？</strong></summary>

当前版本未做发布者数字签名。在下载目录打开 PowerShell，执行以下命令，将结果和[发布页](https://github.com/javahbp-cpu/FengZip/releases/tag/v1.6.0)的 SHA-256 对照。若结果不一致，请勿运行。

```powershell
Get-FileHash ./FengZip.exe -Algorithm SHA256
```

</details>

<details>
<summary><strong>能用命令行吗？</strong></summary>

```powershell
./FengZip.exe --pack "资料.zip" "资料"
./FengZip.exe --threads=64 --test "资料.zip"
./FengZip.exe --extract "资料.zip" "输出"
./FengZip.exe --repair "受损.zip" "恢复"
```

`--threads=1` 至 `--threads=64` 可放在 `--test` 或 `--extract` 之前。在脚本中等待进程退出，退出码为 0 表示成功。加密包请在窗口中处理。

</details>

---

## 从源码构建

使用 Windows 10 / 11 x64、PowerShell 7 和系统自带的 `tar.exe`。在仓库根目录运行以下命令。

```powershell
./src/prepare.ps1
./src/build.ps1
```

准备脚本下载并校验 LLVM-MinGW（MSVCRT 版）、7-Zip 和四个 C 库。构建产物为仓库根目录下的 `FengZip.exe`。可在准备完成后替换 `build/7zip-26.06` 中的兼容引擎文件，再运行构建脚本重新打包。

<details>
<summary><strong>运行回归测试</strong></summary>

使用 Python 3，在普通权限的 PowerShell 中从仓库根目录运行。测试脚本会获取指定版本的 libarchive RAR 样本，并校验其 SHA-256。

```powershell
python src/test_win7.py
python src/prepare_samples.py
python src/test_portable.py
./src/test_pro.ps1
```

`test_win7.py` 使用 [YY-Thunks 的 Win7 接口清单](https://github.com/Chuyu-Team/YY-Thunks/tree/6214e558dcbd9f21c78b51e45787d290701aa4b8/src/YY.Depends.Analyzer/Config)，校验下载摘要、嵌入文件、架构、系统版本和静态导入。

便携测试将单个 EXE 复制到空目录，移除测试进程中的 Java 配置，并将 PATH 限定为 System32。它会调用 `test.py` 和 `test_formats.py`，再检查并发运行、临时文件清理和 LZH 兼容性。专业功能测试会尝试用 Defender 扫描临时生成的正常 ZIP。

</details>

<details>
<summary><strong>Windows 11 一级菜单的开发支持</strong></summary>

`src/shell.cpp` 实现了原生 IExplorerCommand 扩展，`src/AppxManifest.xml` 提供了文件与目录的稀疏包注册声明。构建时主程序将 `build/FengZipShell.dll` 嵌入 EXE。当前公开版仅注册传统子菜单。

若要发布一级菜单，需要用获授权的证书主体替换清单中的 Publisher，按 [Microsoft 的身份包文档](https://learn.microsoft.com/windows/apps/desktop/modernize/grant-identity-to-nonpackaged-apps)将清单和 `assets/sail.png` 放到打包目录根部，构建、签名并注册稀疏包。外部目录应同时包含 `FengZip.exe` 和 `FengZipShell.dll`。避免与传统菜单同时注册。当前版本未验证已签名包的一级菜单行为。

</details>

<details>
<summary><strong>发布和验证 Windows 自动更新</strong></summary>

正式版需要同时发布 `FengZip.exe` 和 `FengZip.update`，标签为 `v主版本.次版本.补丁号`。版本号须与资源和 `src/update.hpp` 一致。发布者在持有项目专用 Windows CNG 密钥的账户下运行以下命令。

```powershell
./src/sign_update.ps1
./src/test_update.ps1
```

脚本核对公钥后，用 ECDSA P-256 和 SHA-256 签署包含平台、版本、长度和摘要的清单。仓库只保存公钥。发布后用 `./src/test_update.ps1 -Live` 通过 GitHub 正式下载地址复测。测试仅替换隔离目录中的模拟旧版。若签名密钥丢失，已有客户端无法信任新密钥，须手动安装含新公钥的版本。

</details>

## 第三方组件

[7-Zip 26.06](https://github.com/ip7z/7zip) · [libdeflate 1.25](https://github.com/ebiggers/libdeflate) · [Brotli 1.2.0](https://github.com/google/brotli) · [LZ4 1.10.0](https://github.com/lz4/lz4) · [yyjson 0.12.0](https://github.com/ibireme/yyjson)

许可声明可在「工具 → 第三方许可」中查看。[下载对应版本的 7-Zip 源码](https://github.com/javahbp-cpu/FengZip/releases/download/v1.6.0/7z2606-src.tar.xz)。
