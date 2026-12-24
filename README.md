# 风帆压缩 FengZip

一款 Windows x64 便携压缩工具。拖入压缩包即可查看内容，拖入文件或文件夹即可创建压缩包。

**[下载 1.1 便携版](https://github.com/javahbp-cpu/FengZip/releases/download/v1.1.0/FengZip-1.1-x64.zip)** · [版本说明](https://github.com/javahbp-cpu/FengZip/releases/tag/v1.1.0) · [使用说明](使用说明.txt) · [功能范围与实测](功能对照与实测.txt)

将 ZIP 完整解压到一个新文件夹，双击 `FengZip.exe`。请保留同级的 `engine` 目录。程序未做发布者数字签名，可对照 Release 提供的 SHA-256 校验下载文件。

## 常用操作

| 操作 | 入口 |
| --- | --- |
| 打开、搜索、提取全部 | Ctrl+O、Ctrl+F、Ctrl+E |
| 提取选中项 | 在文件列表中右键，或拖到资源管理器 |
| 查看图片、文本和测试完整性 | F4 预览，F5 测试 |
| 新建、分卷、加密 | Ctrl+N 或“新建”菜单 |
| 修改压缩包 | F2 重命名、Del 移除、Ctrl+Enter 编辑 UTF-8 文本 |
| 修复受损 ZIP、扫描后解压、管理密码 | “工具”菜单 |

普通 Store 和 Deflate ZIP 支持多线程解压和逐文件 CRC 校验。遇到同名输出时自动编号。修改未加密的 ZIP、ZIPX 或 7Z 时，先校验工作副本并保留原包备份。

常用格式由 C++ 主程序、libdeflate 和 7-Zip 处理。LZH 写入以及 ASAR、BR、LZ4、UU、UUE、XXE 读取需要 Java 11 或以上并设置 `JAVA_HOME`。ISO 创建依赖支持 ISO 9660 的系统 `tar.exe`。扫描功能需要 Microsoft Defender。

## 本地构建

在 Windows x64 上准备 PowerShell 7、JDK 17 和系统自带的 `tar.exe`。确保 `javac` 在 PATH 中。从仓库根目录执行以下命令。

```powershell
./src/prepare.ps1
./src/build.ps1
```

准备脚本下载并校验 LLVM-MinGW、libdeflate 和当前版本的便携包，从便携包中只提取配套引擎目录。构建脚本重新编译 Java 辅助类和 C++ 主程序，输出到仓库根目录。已有依赖目录会保留。请在新目录中构建以免覆盖正在使用的程序。

## 测试

需要 Python 3 和 Node.js。扩展格式测试使用 libarchive 的公开 RAR 样本。专业功能测试会对临时生成的正常 ZIP 调用本机 Defender。

```powershell
python src/test.py
python src/prepare_samples.py
python src/test_formats.py
./src/test_pro.ps1
```

测试覆盖文件内容往返比对、损坏归档、重名处理、加密、分卷、编辑和异常路径。窗口交互和系统右键菜单需要另行验证。

## 第三方组件

[使用说明](使用说明.txt)列出了运行依赖及许可信息，第三方许可证随便携包提供。7-Zip 对应版本的[源代码](https://github.com/javahbp-cpu/FengZip/releases/download/v1.1.0/7z2606-src.tar.xz)随版本发布。
