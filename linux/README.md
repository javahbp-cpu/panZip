# panZip 1.5.1 · Linux 预览版

面向统信 UOS、银河麒麟等 Linux 桌面。请先确认 CPU 架构、系统库及桌面版本。Windows 的单文件 EXE 只适用于 Windows。

| `uname -m` | 下载文件名中的架构 | 运行环境 |
| --- | --- | --- |
| x86_64 | amd64 | glibc 2.28、Qt 5.11 Widgets、libarchive.so.13、libzip.so.4（1.5 起） |
| aarch64 | arm64 | 同上 |
| loongarch64 | loong64 | 龙芯新 ABI LP64D，glibc 2.36、Qt 5.15 Widgets、libarchive.so.13、libzip.so.5、GLIBCXX_3.4.32 |

- 已有对应运行库时，解开 tar.gz，在 panZip 文件夹双击 `panzip`，也可在终端执行 `./panzip`。无需管理员权限，不修改系统菜单。可用 `ldd ./panzip` 检查缺少的库。
- 使用系统包管理器打开与系统匹配的 DEB 或 RPM 安装包，可安装应用图标、打开方式、DDE 文件管理器右键配置和 Peony 3 菜单插件。系统安装通常需要管理员授权。安装后可重新登录桌面。菜单能否显示取决于文件管理器的版本、插件路径及配置。
- 若提示缺少依赖，请使用发行版提供的兼容软件包或从源码构建。不要强行忽略依赖。龙芯旧 ABI 和 MIPS 未适配。

## 使用

从源码构建的版本支持简体中文、繁體中文和 English。首次启动跟随系统，其他语言默认显示英语。在窗口顶部选择「语言 / Language」，重新打开 panZip 后生效。命令行错误提示使用相同设置。设置默认保存在 `~/.config/panZip/panZip.ini`。Peony 菜单在文件管理器重启后读取设置，DDE 菜单跟随桌面语言。系统对话框和 Qt 标准按钮的翻译取决于系统及已安装的 Qt 翻译包。

打开或拖入压缩包，可搜索、测试、解压，在列表中右键提取选中项。多选压缩包可批量解压。点「新建」旁的小箭头可压缩文件夹或创建 AES-256 加密 ZIP。创建格式有 ZIP、7Z、TAR 和 TAR.GZ。遇到同名结果会自动编号，保留原文件。部分共享盘或移动盘缺少安全重命名及硬链接支持，遇到保存失败可换用本地 Linux 目录。

搜索时只保留仍在结果中的选中项，右键提取时以当前选中项为准。清空搜索词可恢复完整列表。对于同时含有普通文件和加密文件的 ZIP，只有选中加密文件或包含它的目录时才需要输入密码。如果打开后原包被替换或选中项已变化，请重新打开压缩包再提取。

ZIP 按文件并行读取。自动模式下，如果本次读取的文件都未加密且平均原始大小不超过 4 KiB，测试时最多用 2 个线程，解压时最多用 4 个线程。加密文件和较大的文件仍按处理器和内存选择线程数。工具栏也可手动选择线程数，最高 64，实际工作线程数仍受文件数量和内存预算限制。

7Z 等格式使用系统 libarchive 顺序读取，支持的格式和加密方式以系统库为准。请勿依赖本版处理加密 7Z、分卷包、链接或特殊文件。旧版 libzip 写入 ZIP 时，取消操作可能需要等当前写入结束。

```sh
./panzip --list 资料.7z
./panzip --test 资料.7z
./panzip --threads=64 --extract 资料.zip 输出目录
./panzip --pack 资料.tar.gz 资料目录
```

脚本可在命令前加 `--password-stdin` 从标准输入读一行密码。命令行无需图形会话。Windows 版的预览编辑、修复、Defender 扫描和凭据管理未移植。

## 源码构建

在完整源码仓库的 linux 目录下执行。需要 C++17、make、pkg-config、Qt 5.11 或更新的 Qt 5 Widgets、libarchive 和 libzip 1.5 以上开发包。测试使用 Python 3。Peony 扩展为可选项，需 Peony 3 的开发头文件及 Qt 5 的 moc。

```sh
make
make check
make check-menu PEONY_INCLUDE=/usr/include/peony-qt
make install DESTDIR="$PWD/stage"
```

发布脚本使用 readelf、dpkg-deb 和 rpmbuild。以 x86_64 为例，已编译主程序和菜单插件后执行 `bash package.sh amd64 ./panzip ./libpanzip-menu.so ../build/release`。脚本以发布版的系统库版本为基准，改用其他发行版构建时应同步核对依赖。
