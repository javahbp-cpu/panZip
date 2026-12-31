<p align="right">
  <a href="./README.md"><img src="./assets/buttons/zh-active.svg" width="82" height="32" alt="简体中文（当前语言）"></a><a href="./README.en.md"><img src="./assets/buttons/en.svg" width="82" height="32" alt="English"></a>
</p>

<h1 align="center">
  <img src="./assets/sail.png" width="40" height="40" align="absmiddle" alt="">
  panZip · Windows 免费解压软件
</h1>

<p align="center">
  右键批量解压 ZIP、RAR 和 7Z，对比两个包的变化，跨压缩包找文件。<br>
  开源，安装版和免安装版都无需管理员权限。
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.4"><img src="https://img.shields.io/badge/installer-v3.5.4-blue" alt="Windows 安装版 3.5.4"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases"><img src="https://img.shields.io/github/downloads/javahbp-cpu/panZip/panZip.exe?displayAssetName=false&amp;label=EXE%20downloads" alt="各版本 panZip.exe 下载次数，含自动升级"></a>
  <a href="https://github.com/javahbp-cpu/panZip/stargazers"><img src="https://img.shields.io/github/stars/javahbp-cpu/panZip?style=flat" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip-3.5.4-x64-Setup.exe"><img src="./assets/buttons/installer.svg" width="224" height="50" alt="下载安装包"></a>&ensp;
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip.exe"><img src="./assets/buttons/portable.svg" width="224" height="50" alt="下载免安装版"></a><br>
  Windows x64 · 更新请点「工具 → 检查更新」
</p>

<p align="center">
  <a href="#quick-start"><img src="./assets/toolbar/start.svg" width="144" height="48" alt="快速上手"></a><a href="#batch"><img src="./assets/toolbar/menu.svg" width="144" height="48" alt="右键解压"></a>
  <a href="#resume"><img src="./assets/toolbar/resume.svg" width="144" height="48" alt="断点续解"></a><a href="#search"><img src="./assets/toolbar/search.svg" width="144" height="48" alt="包内搜索"></a>
</p>

<details>
<summary align="center">更多入口</summary>

<p align="center">
  <a href="#windows-setup"><img src="./assets/toolbar/setup.svg" width="140" height="42" alt="安装与卸载"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.4"><img src="./assets/toolbar/verify.svg" width="140" height="42" alt="文件校验值"></a><br>
  <a href="#linux"><img src="./assets/toolbar/linux.svg" width="140" height="42" alt="Linux 下载"></a>
  <a href="#compare"><img src="./assets/toolbar/compare.svg" width="140" height="42" alt="对比压缩包"></a><br>
  <a href="#benchmark"><img src="./assets/toolbar/speed.svg" width="140" height="42" alt="性能实测"></a>
  <a href="https://github.com/javahbp-cpu/panZip/issues"><img src="./assets/toolbar/feedback.svg" width="140" height="42" alt="问题反馈"></a>
</p>

</details>

<a id="compare"></a>

## 两份压缩包，哪些文件变了？

上周的周报是 ZIP，这周换成了 7Z。打开「工具 → 对比压缩包」，把两份周报分别拖到旧版和新版，就能看到增删和修改记录。

![对比两份仓库周报，新增一份发货清单，修改三份表格，删除一份退货记录](./assets/panzip-compare.png)

点 **「提取新增和修改」**，上图中需要更新的 4 份表格会放进新文件夹。旧文件原样保留。

<details>
<summary>如何判断文件有变化？</summary>

panZip 按包内路径、文件大小和 CRC 对比，忽略时间、注释和空目录。非空文件大小相同但缺少校验值时，会标成「待核对」。这类文件需要手动确认，不会自动提取。

</details>

<a id="windows-setup"></a>

## Windows 安装和卸载

双击 [panZip-3.5.4-x64-Setup.exe](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip-3.5.4-x64-Setup.exe) 打开中文安装向导。默认安装到 `%LOCALAPPDATA%\Programs\panZip`，只为当前用户安装，无需管理员权限。安装完成后可从开始菜单启动，在 Windows「已安装的应用」中卸载。

安装包未做 Authenticode 签名，Windows 可能显示「未知发布者」。运行前可用 `Get-FileHash .\panZip-3.5.4-x64-Setup.exe -Algorithm SHA256` 与[安装版发布页](https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.4)上的 SHA-256 对照。

**3.5.4 更新**　解压到一半关了，怎么接着解？打开「工具 → 使用说明」，搜「断点续解」，就能看到具体步骤。[查看窗口截图](./assets/panzip-help.png)

**双击打开压缩包**　首次单独启动时点「去设置」，为 ZIP、RAR 或 7Z 选择 panZip。也可以稍后从「工具 → 文件关联」设置。

从 3.5.0 升级的用户也会用上 libdeflate 1.27 和 Windows 10、11 的[解码沙箱](#windows-解码沙箱)。Windows 7 SP1、8 和 8.1 仅提供无沙箱保护的兼容模式。

**拖出文件**　选中压缩包里的文件，拖到桌面或文件夹，松手就开始解压。

<details>
<summary>查看 3.4 系列的修复和使用提示</summary>

**3.4.6 修复了什么？**　在较深的文件夹中打开、解压、续解或创建 ZIP 时，可以直接使用普通 Windows 路径。保留两份长文件名、改名或保存包内文本时，panZip 会给编号和备份后缀留出空间。已有备份会保留。

用“工具 → 修复 ZIP”时，同名文件不再只保留一份。通过 CRC 校验的文件会分别保存，冲突项会自动编号，`Docs` 和 `docs` 也会分开。修复结果另存为 `.recover.zip`，原包不变。

**3.4.5 起的跨格式重名处理**　7Z、RAR、TAR 和压缩 TAR 包中同时有文件 `docs` 和路径 `docs/a.txt` 时，常规解压会保留两者。`Docs` 和 `docs` 也会分开保存。后遇到的冲突项会自动编号，跳过已有名称。文件名太长时，程序会缩短主文件名，为编号和 `.tar.gz` 等扩展名留出空间。

panZip 可以直接读取采用存储或 Deflate 方式的 ZIPX、JAR、APK、XPI 和 CBZ 文件列表。确认下载更新后，如果连接中断或文件没收全，程序会从头重试一次。下载不完整和 SHA-256 校验失败会分别提示。

**3.4.4 起的 ZIP 解压和安装检查**　ZIP 从 3.4.4 起就支持分开保存同名文件和目录，也修复了中文和多行注释显示不全的问题。安装和卸载前会检查程序文件和开始菜单快捷方式。遇到持续占用时，按提示关闭相关程序再试。

**3.4.3 起的同名文件处理**　同一 ZIP 里有两份 `说明.txt` 时，选中第二份就能预览、提取或拖出第二份。重名项前的 `[#序号]` 表示原包中的位置，排序后不变。一起提取时会自动编号，也会避开已有的 `说明 (2).txt`。这适用于按存储或 Deflate 方式压缩的普通 ZIP 条目。兼容引擎无法区分同名项时，请一起提取同名项或解压整个包。

读取大目录和兼容格式时减少了等待。按 `Ctrl + Enter` 编辑包内文本后，如果压缩包被占用，程序会重新显示未保存的文本。可先复制内容，或解除占用后重试。

**3.4.2 起的操作保护**　原包被修改或替换后，请重新打开再操作。双击 `Docs` 只显示该目录下的内容，手动搜索仍可查找全包。排序和关闭预览后保留选中项，`F2` 支持只改名称大小写。

**3.4.1 起的编辑保护**　拖出、删除和改名时精确匹配路径，写回前核对文件清单、未改动条目的大小和可用的 CRC。若旧版编辑后发现文件缺失，可先复制原包旁的 `.bak` 备份，去掉副本的 `.bak` 后缀后检查内容。

兼容引擎支持超长的多选列表，可批量压缩、提取和删除。大型压缩包对比也减少了时间和内存开销。

**3.4.0 起的保护措施**　遇到 `发票.pdf.exe` 这样的文件，panZip 会把真正的后缀 `.exe` 标在前面，解压前再请你确认。多个解码进程共用内存额度，解压时会持续检查磁盘空间。编辑和拖出文件时，临时副本只允许当前用户和系统访问。

解压到 NTFS 时，文件会继承压缩包的 Windows 来源标记（Mark of the Web），包括 `Zone.Identifier` 中的下载网址。右键解压、分卷、ZIP 断点续解和修复 ZIP 也会保留标记。FAT32 和 exFAT 无法保存此标记。

</details>

**用安装包升级**　关闭所有 panZip 窗口，将安装包安装到原目录，再从开始菜单打开一次 panZip，刷新已启用的右键菜单。若「打开方式」仍指向另一份 panZip，可在「工具 → 文件关联」里切换。

从 3.3.3 起，安装包会在写入前核对安装记录和主程序的版本，阻止降级，允许同版重装。此前发布的安装包没有这项保护。使用便携版时，请先关闭程序，再用 [3.5.4 便携版](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip.exe) 替换原来的 `panZip.exe`。

<a id="quick-start"></a>

## 用 panZip 打开 ZIP、RAR 和 7Z

从开始菜单启动 panZip，或直接运行便携版 [panZip.exe](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip.exe)，然后拖入压缩包。按 `Ctrl + F` 找文件，按 `F4` 预览图片或文本。

只想取几个文件？选中后拖到目标文件夹，松开鼠标。拖动时按 `Esc` 可以取消。松手后，panZip 会先准备临时副本，这时也能在主窗口取消。拖出大文件需要额外的临时空间。

ZIP、7Z 或 RAR 的目录还没读完时，可以先滚动浏览和搜索已列出的文件。等目录读完，搜索结果会自动补齐，这时就能预览和解压。

<details>
<summary>智能解压会把文件放在哪里？</summary>

`照片.zip` 里只有一张 `封面.jpg` 时，直接解出图片。有多张散放的照片时，自动新建 `照片` 文件夹。像 `资料/资料/清单.csv` 这样的连续同名目录会合并成一层。如果外层还有其他文件，就保留原结构。想完整保留目录层级，可右键选「解压到同名文件夹」。

解压内容达到 2 GiB 时，窗口还会提示有足够空间的独立硬盘，保存位置由你选。主窗口和常用对话框会跟随 Windows 深浅色和屏幕缩放设置。

![panZip 打开仓库周报，列出 7Z 中的表格和大小](./assets/panzip-7z.png)

</details>

| 想做什么 | 怎么操作 |
| --- | --- |
| 双击压缩包直接打开 | 点「工具 → 文件关联」，再到 Windows 设置里选择要关联的格式 |
| 解压整个包 | 点「解压到」，确认文件数量、大小和保存位置 |
| 批量解压 | 把多个包一起拖进窗口，或用资源管理器的右键菜单 |
| 创建 ZIP、7Z 或 TAR.GZ | 按 `Ctrl + N` 添加文件，在「格式」里选择 |
| 检查压缩包有没有损坏 | 点「检查完整性」或按 `F5` |
| 查毒 | 点「病毒扫描」，用 Microsoft Defender 检查压缩包。选「工具 → 扫描后解压」还能检查解压出的文件 |

<a id="batch"></a>

### Windows 11 怎么右键解压？

运行一次 panZip。选中一个或多个压缩包，按 `Shift + F10`，选「panZip → 解压到同名文件夹」。每个包各用一个文件夹，完成后进度窗口自动关闭。

用鼠标操作时，Windows 11 先点「显示更多选项」。Windows 10 可以直接在右键菜单里找 panZip。菜单只对当前用户生效，默认打开方式保持不变。

<details>
<summary>调整右键菜单的顺序，隐藏不常用的命令</summary>

打开「工具 → 自定义右键菜单」，取消勾选不常用的命令。选中一行，用「上移」「下移」调整顺序，最后点「保存」。

<p align="center"><img src="./assets/panzip-menu.png" width="510" alt="自定义右键压缩、解压命令和顺序"></p>

</details>

<a id="extract"></a>

### 解错位置了，怎么撤销？

回到主窗口按 **`Ctrl + Z`**，核对包名和位置，再确认撤销。panZip 会删除上次解压后没改过的新文件，保留你编辑过的文件和非空目录。

<details>
<summary>遇到同名文件，怎么保留原件？</summary>

选「保留两份」，新文件会自动编号。选「替换并备份」，原件会留在同一目录，扩展名为 `.panZip.bak`。撤销时会检查新文件和备份，确认都没改过才还原。

<p align="center"><img src="./assets/panzip-conflict.png" width="612" alt="比较两份采购清单的大小，可选保留两份、跳过或替换并备份"></p>

只保留最近一次可记录的本地固定磁盘解压，批量任务按单个包记录。预览、拖出和命令行操作不记入撤销记录。只清除记录会保留备份。[记录存放位置与清理方式](./PRIVACY.md)

</details>

<a id="search"></a>

## 跨压缩包搜索

按 **`Ctrl + Shift + F`**，选文件夹，输入文件名的一部分。比如搜「清单」，可以同时找到 ZIP、7Z 和 TAR.GZ 里的采购清单和发货清单。

![在三个压缩包中找到五份清单，复用了三个包的文件名索引](./assets/panzip-search.png)

经常搜同一目录，可以勾选「保存文件名索引」。下次只需重新读取有变化或未索引的包。索引由当前 Windows 账户加密，点「清除索引」就能删除。

<details>
<summary>忘了文件名，只记得表格里写过「到货日期」</summary>

切换到「文本内容」，输入记得的文字。双击结果预览，点「提取到」只取所选文件。

![搜索 CSV 中的到货日期](./assets/panzip-text-search.png)

正文搜索支持 2 MiB 以内的 TXT、日志、CSV 和常见代码文件。搜索会跳过加密内容，不读 Word、PDF、图片或嵌套压缩包中的文字。文件名索引只保留最近一次搜索的文件夹，上限 32 MiB，不保存正文、加密包和分卷包。

</details>

<a id="resume"></a>

## ZIP 解压中断了，怎么接着解？

从主窗口或右键解压整个 ZIP 时，只要支持续解且压缩前或压缩后达到 2 GiB，程序就会自动保存进度。中断后，**用原来的方式再解到同一目录**。完整文件校验通过后会跳过，大文件会重新解码核对已写部分，从不一致或未完成的数据块开始写。

<details>
<summary>小包、批量任务和进度文件</summary>

按 `Ctrl + J` 打开「解压任务」，保留默认勾选的「ZIP 断点续解」。重新添加原包，选原目录，点「开始」。某个包失败时，其余任务继续。修好后点「重试失败项」。

![ZIP、7Z 和 TAR.GZ 的批量解压队列](./assets/panzip-tasks.png)

支持常规未加密 ZIP。进度保存在目标目录的 `.panZip-*.partial` 文件夹里，成功后自动清理。仅解压选中项、扫描后解压和兼容模式不保存进度。7Z 可在当前任务中暂停，退出后要从头解压。

</details>

<a id="pack"></a>

## 创建压缩包

把文件拖进新建窗口，默认合成一个包。勾选「分别压缩」，就会按原名各打一个包。压成 `.tar.gz` 也可以直接右键文件夹，选「panZip → 压缩为 TAR.GZ」。

<details>
<summary>选择格式、压缩等级、密码和分卷大小</summary>

<p align="center"><img src="./assets/panzip-pack.png" width="650" alt="新建压缩包，选中三个月的报表"></p>

- 选「采用推荐」试用建议设置。格式和压缩等级可以记住。
- 选 ZIP 或 7Z，展开「密码与分卷」设置密码或每卷大小。ZIP 支持 AES-256，7Z 还可以隐藏文件名。
- 编辑未加密的 ZIP、ZIPX 和 7Z 时，可按 `F2` 改名，按 `Ctrl + Enter` 编辑 UTF-8 文本。写回前会备份原包。

</details>

<a id="benchmark"></a>

## 压缩和解压实测

### panZip 3.3.0 打开大目录和同时解压

在已打开的主窗口中加载含 20 万项的 ZIP，首屏可读时间从 103 毫秒降到 **10.5 毫秒**。两版各测 6 轮，取中位数。

在不同窗口解压时，如果每个任务要写入至少 2 GiB，panZip 会自动识别本地硬盘。同盘任务排队写入，不同盘可同时写入。固态盘连续出现慢读时，panZip 会暂时放缓写入。

[查看同盘、跨盘和 20 GiB ZIP 实测](./benchmarks/README.md#scheduling)

### panZip 3.1.0 的 ZIP 和 7Z 实测

把 256 个文件打成含 16 个独立压缩组的 7Z，解压用时从 3.0.1 的 431 毫秒降到 **163 毫秒**。两版各测 6 轮，取中位数。同一固实组内的文件仍按顺序解压。

[![panZip 3.1.0、Bandizip、7-Zip 和 WinRAR 压缩与解压用时，越短越快](./assets/benchmark.svg)](./benchmarks/README.md)

图中采用各款软件在同一台电脑、同一样本上的首次计时。[查看 20.15 GiB 大包的四次实测、读盘延迟和原始数据](./benchmarks/README.md)

## 支持的压缩格式

| 操作 | 常用格式 |
| --- | --- |
| 创建和解压 | ZIP、7Z、ZIPX、TAR、TAR.GZ、TAR.BZ2、TAR.XZ、TGZ、TBZ2、TXZ、GZ、BZ2、XZ、LZH、ISO、自解压 EXE |
| 打开和提取 | RAR、RAR5、CAB、WIM、DMG、ZST、ASAR、BR、LZ4、UU、UUE、XXE 等 |

**RAR 解压**支持加密 RAR 和分卷包。把所有分卷放在一起，从 `.part2.rar` 或 `.r00` 打开也可以。预览加密内容时，点「工具 → 使用密码打开」。

<details>
<summary>ZIP、RAR5 和 7Z 分别能用几个线程解压？</summary>

- **ZIP / ZIP64**　常规 ZIP 的独立文件可并行解压，最多设置 64 个解码线程。单个大文件按块处理。文件数量、大小或偏移超出经典 ZIP 的范围时，创建压缩包会自动使用 ZIP64。
- **大 ZIP**　压缩包或解压内容达到 2 GiB 时，自动模式最多用 4 个线程解码，1 个线程顺序写盘。程序根据可用内存和磁盘负载调整写入速度。
- **RAR5**　未加密的单卷包最多可同时解压 4 个独立压缩的文件。固实包仍按顺序解码。
- **7Z**　panZip 可以直接创建和提取普通 7Z。独立的 LZMA 或 LZMA2 压缩组最多可同时解压 4 组。同一固实组里的文件仍需按顺序解码。
- **RAR5 和 7Z 的并行条件**　整个包解压后不足 4 MiB 时顺序解码。要提取的内容达到 2 GiB 时，只有源盘和目标盘都支持快速随机读写，程序才会并行解码。实际线程数还取决于各文件或压缩组的大小和可用内存。
- **TAR 和 GZIP**　直接按流读写。处理 TAR.GZ、TAR.XZ 和 TAR.BZ2 时，无需在临时目录放一份完整 TAR。

加密压缩、分卷、部分编码和编辑操作会用到内置兼容组件，正常退出后清理。电脑上无需另装 7-Zip 或 Java。[完整使用说明](./使用说明.txt) · [格式与测试记录](./功能对照与实测.txt)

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

先看包里有几个文件。常规 ZIP 里的多个文件可以同时解压，只有一个大文件时，多开线程帮不上忙。ZIP 线程设置不影响 RAR 和 7Z 解码。[查看大包和小包的实测用时](#benchmark)

</details>

<details>
<summary>ZIP 解压失败，怎么检查和修复？</summary>

按 `F5` 测试完整性。遇到兼容问题，可以试「工具 → 兼容模式解压」。如果文件已经损坏，优先重新下载。拿不到原包时，可用「工具 → 修复 ZIP」另存为新包。程序只能恢复文件头可读、未加密、有 CRC 且采用 Store 或 Deflate 的文件。未通过校验的文件会跳过，已经丢失的数据无法补回。

</details>

## 下载安全与更新

<details>
<summary>Windows 提示“未知发布者”，怎么核对文件？</summary>

安装包和便携版都没有 Windows 发布者签名。下载后在文件所在目录打开 PowerShell，运行与下载文件对应的一行命令。在 [Windows 发布页](https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.4) 找到同名文件的 SHA-256 进行核对。结果不一致时请勿运行。

```powershell
Get-FileHash ./panZip-3.5.4-x64-Setup.exe -Algorithm SHA256
Get-FileHash ./panZip.exe -Algorithm SHA256
```

</details>

<details>
<summary>如何检查更新或关闭自动更新？</summary>

panZip 默认在打开主窗口时检查更新，之后每 30 分钟检查一次。从 3.0.1 起，发现新版时可以先看改动和下载大小。**点「下载更新」才会下载新版**。

从 3.1.1 起，状态栏除了下载进度和预计剩余时间，还会显示下载速度。收到第一批数据后才开始估算，连接服务器的等待时间不计入。

看到「已验证」后，关闭所有 panZip 窗口。如果提示文件被占用，关掉占用它的程序后点「重试」。下次打开同一份程序，状态栏会提示版本号和一条主要变化。想回看本版更新，点「工具 → 关于 panZip」。

点「暂不更新」，这个版本就不再提醒。想重新选择，点「工具 → 检查更新」。从 3.3.2 起，手动检查没有发现新版时会列出已安装版本和自动更新通道版本。

应用内更新成功后，状态栏优先显示更新结果。若「打开方式」仍指向另一份 panZip，下次正常启动时再提醒。

程序会使用内置公钥验证更新清单。此签名用于校验自动更新，Windows 首次下载时仍可能提示未知发布者。

「工具 → 自动检查更新」可以关闭定时检查。右键压缩、解压和命令行任务不会检查更新。

</details>

<details>
<summary>旧版可以直接升到最新版吗？</summary>

可以。打开「工具 → 检查更新」，确认下载。看到「新版已就绪」或「已验证」后，关闭所有 panZip 窗口，再打开原来的程序。安装版也可以用[新安装包](#windows-setup)覆盖升级。

- **3.0.1 起**　可以先看更新内容和下载大小，再决定是否下载。
- **2.4.2 至 3.0.0**　先询问是否下载，旧提示框里没有更新摘要。
- **1.6.0 至 2.4.1**　开启自动更新后会在后台下载，正常退出时安装。
- **1.5 及更早版本**　请[下载便携版](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip.exe)，关闭旧程序后使用新文件。

</details>

<details>
<summary>更新后，要重新安装右键菜单吗？</summary>

不用。首次打开或更新后，panZip 会自动注册菜单。手动移除过的菜单保持关闭。

**看不到菜单，或点了没反应？** 打开「工具 → 右键菜单诊断」，点「开始复现」。在资源管理器里单选本地 ZIP，按 `Shift + F10` 停留一秒。看到 panZip 就展开子菜单，再点「结束复现」。报告会告诉你资源管理器是否调用了组件、传统菜单里有没有检测到 panZip，以及点击命令后程序是否启动。

如果使用火绒，在「安全日志」筛选故障时段，点「导出本页日志」，再回到 panZip 点「导入火绒日志」。支持常见 CSV、TSV 和分行文本，最大 8 MiB。仅有同名文件或“仅记录”不能确认拦截。点「复制报告」即可反馈，无需发送整份日志。

按 `Shift + F10` 仍看不到菜单时，可在菜单设置中试用兼容菜单。兼容菜单仅支持单选，切回标准菜单可恢复多选和自定义命令。

选择「移除菜单」后，重新打开或更新都不会再自动添加。

自动更新需要程序目录可写，且系统能通过 HTTPS 访问 GitHub。下载中断、签名校验失败或文件被占用时，原版会保留。待更新文件可在下次尝试时复用。

</details>

<details>
<summary>Windows 7 能用吗？</summary>

3.5.4 通过了 Windows 7 SP1 x64 静态导入检查，未做旧系统实机验收。Windows 7 SP1、8 和 8.1 的解码进程使用当前用户权限。请只处理来源可信的压缩包。32 位 Windows 无法运行主程序。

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
./panZip.exe --compare "旧版.zip" "新版.7z"
./panZip.exe --delta "旧版.zip" "新版.7z" "变化"
./panZip.exe --repair "受损.zip" "恢复"
```

`--compare` 用 UTF-8 列出文件变化，`--delta` 只提取新增和修改的文件。

`--threads=1` 到 `--threads=64` 用于 ZIP 解压和测试，放在 `--test`、`--extract` 或 `--resume` 前。`--resume` 只接受支持续解的 ZIP，重新执行同一条命令即可续解。脚本应等待进程退出，退出码为 0 表示成功。加密包请在窗口里处理。

</details>

<a id="linux"></a>

## Linux 桌面预览版 1.5.1

统信 UOS、银河麒麟等 Linux 桌面用户，可以运行 `uname -m` 查看处理器架构，再按发行版选择安装包。

| CPU | DEB 安装包 | RPM 安装包 | 免安装压缩包 |
| --- | --- | --- | --- |
| Intel / AMD x86_64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.tar.gz) |
| ARM64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.tar.gz) |
| 龙芯 LoongArch64 新 ABI | [DEB](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.tar.gz) |

DEB 和 RPM 带有 DDE 右键配置和 Peony 3 菜单插件，安装通常需要管理员授权。没有管理员权限，可以下载 tar.gz，解开后运行 `panzip`。系统需要有 Qt 5 Widgets、libarchive 和对应版本的 libzip。

预览版支持 ZIP、7Z、TAR、TAR.GZ 压缩和解压，也能创建 AES-256 加密 ZIP、搜索文件和批量解压。这个版本还没加入自动更新，7Z 仍使用系统的 libarchive。

[查看 Linux 运行库版本和安装说明](./linux/README.md)

## 构建与测试

### Windows 解码沙箱

3.5.4 包含 libdeflate 1.27。仅 Windows 7 SP1、8 和 8.1 使用无沙箱保护的兼容模式。窗口标题会持续标明，首次解码前需要确认，命令行会向标准错误输出警告。

在 Windows 10 和 11 上，解压、测试、续解、ZIP 修复、预览和内容搜索涉及的解码在[低权限 AppContainer（LPAC）](https://learn.microsoft.com/zh-cn/windows/win32/secauthz/implementing-an-appcontainer) 中运行。每个任务使用独立身份，不授予网络、通用注册表读取或文档库权限。主进程在解码前核对令牌并限制进程数和内存。系统不支持隔离或策略阻止创建容器时，任务会停止并显示原因。

- 内置解码器按卷号和条目序号请求句柄。主进程只提供本次输入的只读句柄及选中条目的暂存文件，负责最终命名、覆盖确认和来源标记。
- 7-Zip 兼容引擎按路径读取。主进程会在支持 Windows 权限控制的临时盘上复制所需组件和压缩包分卷。解压时还需要临时输出空间。引擎退出后，主进程核对清单并复制普通文件。
- 沙箱限制解码进程。主窗口、部分格式的目录解析、压缩和最终保存仍使用当前用户的权限。打开解压出的程序或文档前，请先确认来源。

<details>
<summary>编译 Windows 单文件版</summary>

在 Windows 10 或 11 x64 上，用 PowerShell 7 进入仓库根目录。准备脚本需要系统自带的 `tar.exe`。

```powershell
./src/prepare.ps1
./src/build.ps1
```

脚本会下载并校验 LLVM-MinGW、7-Zip 和所需的 C 库。编译完成后，`panZip.exe` 就在仓库根目录。[构建脚本](./src/build_7zip.ps1) 用 `DISABLE_RAR=1` 从源码编译 `7z.dll`，不解包受限的 RAR 解码源码。脚本还会应用[旧格式代码页适配](./src/decode_codepage.hpp)，让沙箱内的默认 ANSI 和 OEM 编码与主进程一致。打包时会核对 DLL 的 SHA-256。

如需制作安装版，先完成以上构建，然后用 [NSIS 3.13](https://nsis.sourceforge.io/Download) 的 `makensis.exe` 运行：

```powershell
./installer/build.ps1 -MakeNsis 'C:\path\to\makensis.exe'
```

安装包写到 `build/installer/`。在未安装 panZip 的专用 Windows 测试账户中，可运行 `./installer/ci.ps1` 检查全新安装、覆盖升级、重装、防降级、文件占用、来源标记和卸载。升级测试在本地模拟 3.4.5 的程序版本和安装记录，无需下载旧安装包。

</details>

<details>
<summary>单独编译 RAR 解码器</summary>

panZip 用自己的解码器读取常见的 RAR 1.x 到 RAR5 文件。内置的 7-Zip 已禁用 RAR 模块。

解压加密包时，按提示输入密码。早期 DOS 版 RAR 的密码按系统 OEM 代码页读取。想先预览，点「工具 → 使用密码打开」。分卷放在同一目录，从 `.part2.rar` 或 `.r00` 打开也可以。

下面的 C++17 示例只检查未加密的单卷包。它只使用标准库，核对每个文件的长度和校验值，不写出文件。返回 0 表示校验通过，2 表示暂不支持该特性，3 表示读取或校验失败。

```sh
c++ -std=c++17 -O2 src/test_rar.cpp -o test-rar
./test-rar --self-test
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
python src/test.py
python src/test_formats.py
python src/test_stability.py
python src/test_portable.py
python src/test_resume.py
python src/test_stream.py
python src/test_writer.py
python src/test_compare.py
python src/test_tar.py
python src/test_seven_writer.py
./src/test_tasks.ps1
python src/test_seven.py
python src/test_rar.py
./src/test_pro.ps1
```

`test_rar.py` 核对文件路径和内容哈希，检查缺卷、错卷、损坏数据与旧版过滤器。`test_pro.ps1` 用公开的测试密码验证加密目录、文件预览、选中提取和输错密码后的清理。

`test_win7.py` 使用 [YY-Thunks 的 Win7 接口清单](https://github.com/Chuyu-Team/YY-Thunks/tree/6214e558dcbd9f21c78b51e45787d290701aa4b8/src/YY.Depends.Analyzer/Config)，校验下载摘要、嵌入文件、架构、系统版本和静态导入。

`test_portable.py` 把 EXE 复制到空目录，移除 Java 配置，把 PATH 限定为 System32，再运行格式、并发和清理测试。`test_resume.py` 强制中断测试进程后验证续解结果。`test_stability.py` 核对实际工作进程的容器令牌、初始化失败和强制中断清理。`test_tasks.ps1` 使用测试文件、临时注册表项和本机回环端口检查权限，再在隐藏窗口中检查压缩设置、菜单排序和任务操作。`test_seven.py` 把 TEMP 和 TMP 指向一个普通文件，让兼容引擎无法解出，再逐文件比对 7Z 解压结果。`test_pro.ps1` 会尝试用 Defender 扫描一个临时生成的正常 ZIP。

</details>

<details>
<summary>Windows 11 一级菜单的开发支持</summary>

`src/shell.cpp` 实现了原生 IExplorerCommand 扩展，`src/AppxManifest.xml` 提供了文件与目录的稀疏包注册声明。构建时主程序将 `build/panZipShell.dll` 嵌入 EXE。当前公开版仅注册传统子菜单。

若要发布一级菜单，需要用获授权的证书主体替换清单中的 Publisher，按 [Microsoft 的身份包文档](https://learn.microsoft.com/windows/apps/desktop/modernize/grant-identity-to-nonpackaged-apps)将清单和 `assets/sail.png` 放到打包目录根部，构建、签名并注册稀疏包。外部目录应同时包含 `panZip.exe` 和 `panZipShell.dll`。避免与传统菜单同时注册。当前版本未验证已签名包的一级菜单行为。

</details>

<details>
<summary>发布和验证 Windows 自动更新</summary>

编译前更新 `src/update_notes.txt`。首行版本号要和程序资源、`src/update.hpp` 一致。下面写 1 至 3 条改动，每条一行，最多 36 个 UTF-16 代码单元。用 UTF-8 无 BOM 和 LF 换行，末行也要换行。

编译后，发布者在持有项目专用 Windows CNG 密钥的账户下运行以下命令。

```powershell
./src/sign_update.ps1
./src/test_update.ps1
```

脚本核对公钥和程序内置说明，用 ECDSA P-256 和 SHA-256 签署两份清单。两份都包含平台、版本、字节数和程序摘要，`panZip.v2.update` 还包含本版改动。仓库只保存公钥。

使用标签 `v主版本.次版本.补丁号` 发布 `panZip.exe`、`panZip.update` 和 `panZip.v2.update`。为兼容 1.6.0 和 1.7.0，将 `panZip.exe` 和 `panZip.update` 分别复制为 `FengZip.exe` 和 `FengZip.update`，一同上传。

如需用当前源码复测 3.5.4 签名通道，将该版本的 `panZip.exe`、`panZip.update`、`panZip.v2.update` 放在仓库下的 `channel/` 中。以下命令在临时目录里模拟 3.5.3 升级，不会替换日常使用的程序。

```powershell
./src/test_update.ps1 -Exe ./channel/panZip.exe -Manifest ./channel/panZip.update -ChannelVersion 3.5.4 -FromVersion 3.5.3 -Live
```

发布后用 `./src/test_update.ps1 -Live` 通过 GitHub 正式下载地址复测。测试仅替换隔离目录中的模拟旧版。若签名密钥丢失，已有客户端无法信任新密钥，须手动安装含新公钥的版本。

</details>

## 发布安全

[Code signing policy](./CODE_SIGNING.md) · [隐私说明与卸载方法](./PRIVACY.md) · [Windows 构建记录](https://github.com/javahbp-cpu/panZip/actions/workflows/windows.yml)

## 开源许可

panZip 自有代码采用 [GNU GPL 第 3 版](./LICENSE)（`GPL-3.0-only`）。你可以使用、修改和商用。向他人分发原版或修改版时，请保留许可和版权声明，按 GPL 第 3 版的要求提供对应源码。仅供自己使用的修改无需公开。

第三方组件保留各自的许可。Windows 版内置的 7-Zip 组件适用 LGPL 和 BSD 许可。

## 第三方组件

[7-Zip 26.06](https://github.com/ip7z/7zip) · [libdeflate 1.27](https://github.com/ebiggers/libdeflate/releases/tag/v1.27) · [Brotli 1.2.1](https://github.com/google/brotli/releases/tag/v1.2.1) · [LZ4 1.12.0](https://github.com/lz4/lz4) · [yyjson 0.13.0](https://github.com/ibireme/yyjson)

许可声明可在「工具 → 第三方许可」中查看。[下载对应版本的 7-Zip 源码](https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz)。
