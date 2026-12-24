<picture>
  <source media="(prefers-color-scheme: dark)" srcset="./assets/hero-dark.svg">
  <img src="./assets/hero-light.svg" width="1200" alt="风帆压缩 FengZip · Windows x64 单文件压缩工具">
</picture>

<h1 align="center">下载即用，拖进来就能解压。</h1>

<p align="center">
  <strong>免安装 &nbsp; · &nbsp; 无需配置环境 &nbsp; · &nbsp; 无需管理员权限</strong>
</p>
<p align="center">
  一个 FengZip.exe，就能打开 ZIP、7Z 和 RAR，预览图片、查找文件、批量解压。<br>
  拖入文件夹就能打包。要加密，在「新建」里选择「加密压缩文件夹」。
</p>
<p align="center">
  <a href="https://github.com/javahbp-cpu/FengZip/releases/download/v1.2.0/FengZip.exe"><img src="./assets/download.svg" width="224" height="50" alt="下载 FengZip.exe"></a>
  &nbsp;
  <a href="#quick-start"><img src="./assets/start.svg" width="156" height="50" alt="快速上手"></a>
</p>
<p align="center">
  Windows 10 / 11 x64 &nbsp; · &nbsp; v1.2.0 &nbsp; · &nbsp;
  <a href="https://github.com/javahbp-cpu/FengZip/releases/tag/v1.2.0">版本说明与校验值</a> &nbsp; · &nbsp;
  <a href="./使用说明.txt">使用手册</a>
</p>

---

<a id="quick-start"></a>

## 第一次使用

1. **下载** [FengZip.exe](https://github.com/javahbp-cpu/FengZip/releases/download/v1.2.0/FengZip.exe)，放到桌面或常用文件夹。只需这一个文件。
2. **双击打开**，把压缩包拖进窗口。想先看看内容，选中文件按 `F4`。
3. **点击「解压到」**，选择保存位置。只想拿出几个文件，选中后拖到资源管理器即可。

压缩包里有多个顶层文件时，风帆会按包名建一个文件夹。遇到同名文件或文件夹，会自动加上 `(2)`、`(3)`，保留原来的内容。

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

默认不会。需要时，在「工具 → 资源管理器右键菜单」中为当前用户添加或移除。Windows 11 可在「显示更多选项」里找到。移动或删除 EXE 前，建议先移除已添加的菜单。

</details>

<details>
<summary><strong>Windows 提示发布者未知，怎样核对下载？</strong></summary>

当前版本未做发布者数字签名。在下载目录打开 PowerShell，执行以下命令，将结果和[发布页](https://github.com/javahbp-cpu/FengZip/releases/tag/v1.2.0)的 SHA-256 对照。若结果不一致，请勿运行。

```powershell
Get-FileHash ./FengZip.exe -Algorithm SHA256
```

</details>

<details>
<summary><strong>能用命令行吗？</strong></summary>

```powershell
./FengZip.exe --pack "资料.zip" "资料"
./FengZip.exe --test "资料.zip"
./FengZip.exe --extract "资料.zip" "输出"
./FengZip.exe --repair "受损.zip" "恢复"
```

在脚本中等待进程退出，退出码为 0 表示成功。加密包请在窗口中处理。

</details>

---

## 从源码构建

使用 Windows x64、PowerShell 7 和系统自带的 `tar.exe`。在仓库根目录运行以下命令。

```powershell
./src/prepare.ps1
./src/build.ps1
```

准备脚本下载并校验 LLVM-MinGW、7-Zip 和四个 C 库。构建产物为仓库根目录下的 `FengZip.exe`。可在准备完成后替换 `build/7zip-26.06` 中的兼容引擎文件，再运行构建脚本重新打包。

<details>
<summary><strong>运行回归测试</strong></summary>

使用 Python 3，在普通权限的 PowerShell 中从仓库根目录运行。测试脚本会获取指定版本的 libarchive RAR 样本，并校验其 SHA-256。

```powershell
python src/prepare_samples.py
python src/test_portable.py
./src/test_pro.ps1
```

便携测试将单个 EXE 复制到空目录，移除测试进程中的 Java 配置，并将 PATH 限定为 System32。它会调用 `test.py` 和 `test_formats.py`，再检查并发运行、临时文件清理和 LZH 兼容性。专业功能测试会尝试用 Defender 扫描临时生成的正常 ZIP。

</details>

## 第三方组件

[7-Zip 26.06](https://github.com/ip7z/7zip) · [libdeflate 1.25](https://github.com/ebiggers/libdeflate) · [Brotli 1.2.0](https://github.com/google/brotli) · [LZ4 1.10.0](https://github.com/lz4/lz4) · [yyjson 0.12.0](https://github.com/ibireme/yyjson)

许可声明可在「工具 → 第三方许可」中查看。[下载对应版本的 7-Zip 源码](https://github.com/javahbp-cpu/FengZip/releases/download/v1.2.0/7z2606-src.tar.xz)。
