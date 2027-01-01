<p align="right">
  <a href="./README.md"><img src="./assets/buttons/zh-active.svg" width="82" height="32" alt="简体中文（当前语言）"></a><a href="./README.en.md"><img src="./assets/buttons/en.svg" width="82" height="32" alt="English"></a>
</p>

<h1 align="center">
  <img src="./assets/sail.png" width="40" height="40" align="absmiddle" alt="">
  panZip · Windows 免费解压软件
</h1>

<p align="center">
  右键批量解压 ZIP、RAR 和 7Z，每个包放进单独的文件夹。<br>
  忘了文件在哪个压缩包里？搜文件名就能找到，不用逐个解压。<br>
  免费开源。免安装版只有 3.96 MiB，双击就能用，无需管理员权限。<br>
  Free ZIP and RAR extractor for Windows · <a href="./README.en.md"><strong>English guide &amp; downloads →</strong></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v3.12.0"><img src="https://img.shields.io/badge/installer-v3.12.0-blue" alt="Windows 安装版 3.12.0"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases"><img src="https://img.shields.io/github/downloads/javahbp-cpu/panZip/panZip.exe?displayAssetName=false&amp;label=EXE%20downloads" alt="GitHub 各版本 panZip.exe 下载次数，含自动升级"></a>
  <a href="https://github.com/javahbp-cpu/panZip/stargazers"><img src="https://img.shields.io/github/stars/javahbp-cpu/panZip?style=flat" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip-3.12.0-x64-Setup.exe"><img src="./assets/buttons/installer.svg" width="224" height="50" alt="下载安装包"></a>&ensp;
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip.exe"><img src="./assets/buttons/portable.svg" width="224" height="50" alt="下载免安装版"></a><br>
  Windows x64 · 10 种界面语言 · <a href="https://gitee.com/hu_bao_pan/panZip/releases/tag/v3.12.0">Gitee 国内下载</a> · 更新请点「工具 → 检查更新」
</p>

<p align="center">
  <a href="#quick-start"><img src="./assets/toolbar/start.svg" width="144" height="48" alt="快速上手"></a><a href="#batch"><img src="./assets/toolbar/menu.svg" width="144" height="48" alt="右键解压"></a>
  <a href="#resume"><img src="./assets/toolbar/resume.svg" width="144" height="48" alt="断点续解"></a><a href="#search"><img src="./assets/toolbar/search.svg" width="144" height="48" alt="包内搜索"></a>
</p>

<details>
<summary align="center">更多入口</summary>

<p align="center">
  <a href="#windows-setup"><img src="./assets/toolbar/setup.svg" width="140" height="42" alt="安装与卸载"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v3.12.0"><img src="./assets/toolbar/verify.svg" width="140" height="42" alt="文件校验值"></a><br>
  <a href="#linux"><img src="./assets/toolbar/linux.svg" width="140" height="42" alt="Linux 下载"></a>
  <a href="#compare"><img src="./assets/toolbar/compare.svg" width="140" height="42" alt="对比压缩包"></a><br>
  <a href="#benchmark"><img src="./assets/toolbar/speed.svg" width="140" height="42" alt="性能实测"></a>
  <a href="https://github.com/javahbp-cpu/panZip/issues"><img src="./assets/toolbar/feedback.svg" width="140" height="42" alt="问题反馈"></a>
</p>

</details>

<a id="quick-start"></a>

## <img src="./assets/sections/start.svg" width="26" height="26" align="absmiddle" alt=""> 快速上手 · 打开 ZIP、RAR 和 7Z 文件

把 ZIP、RAR 或 7Z 拖进 panZip。选中文件按 <kbd>Ctrl</kbd> + <kbd>C</kbd>，到目标文件夹按 <kbd>Ctrl</kbd> + <kbd>V</kbd>。粘贴时才开始解压，等复制完成再关闭 panZip。

| 操&#8288;作 | 步骤 |
| --- | --- |
| 搜索 | 按 <kbd>Ctrl</kbd> + <kbd>F</kbd>，输入文件名 |
| 预览 | 按 <kbd>空格</kbd> 看图片、文本或 DOCX 正文，按 ← → 切换，再按空格关闭 |
| 返回 | 点「←」「→」前后切换，点「上一级」回到父文件夹 |
| 解压 | 点「解压到」，确认保存位置和所需空间 |
| 批量 | 按 <kbd>Ctrl</kbd> + <kbd>J</kbd> 添加多个包，选好位置后点「开始」。密码相同可以只输一次 |
| 检查 | 按 <kbd>F5</kbd> 检查完整性 |
| 查毒 | 点「病毒扫描」，用 Microsoft Defender 检查压缩包 |

<details>
<summary>哪个文件夹最大？同一份文件存了几遍？</summary>

打开「工具 → 空间分析」，看每个文件夹占了多少空间。点「查看所有文件」按大小找文件，双击就能定位。

<p align="center"><img src="./assets/panzip-space.png" width="690" alt="旅行资料里，杭州文件夹占 52.2%"></p>

「工具 → 查找重复文件」会核对非空文件的 SHA-256。即使文件名不同，内容相同的也会分在一组。点「每组只解压一份」，只提取每组第一份和其余未重复的文件，原包不变。

</details>

<details>
<summary>进了好几层文件夹，怎么回去？</summary>

点路径里的「旅行资料」就能回到那一层。想回到刚才的搜索结果，按 <kbd>Alt</kbd> + <kbd>←</kbd>，再按 <kbd>Alt</kbd> + <kbd>→</kbd> 就能前进。也可以按鼠标侧键。路径太长时，点「…」选择目录。

<p align="center"><img src="./assets/panzip-navigation.png" width="820" alt="从杭州文件夹返回旅行资料，或点击根目录查看整个压缩包"></p>

</details>

<details>
<summary>只想解压搜索结果，应该点哪里？</summary>

「解压到」始终解压整个包。要单独提取文件，选中后点右键，选「解压选中项」，也可以直接拖出去。

把大文件拖到资源管理器文件列表的空白处。鼠标旁出现路径后再松手，panZip 会核对位置，确认后直接在目标盘解压。拖到桌面、文件夹图标或无法确认位置时，Windows 拖放仍需临时副本。按 <kbd>Esc</kbd> 取消。

大包打开时可以先浏览、搜索已经列出的文件。等文件列表读完，结果会自动补齐，这时就能预览和解压。

</details>

<details>
<summary>忘了某个按钮在哪里？</summary>

点「工具 → 使用说明」，搜「乱码」「密码」或「分卷」。也可以直接看[完整使用说明](./使用说明.txt)。

在「工具 → 语言 / Language」里可以选简体中文、繁體中文、英语、日语、韩语、德语、法语、西班牙语、葡萄牙语（巴西）和俄语。默认跟随 Windows。切换时不用重新打开压缩包，也不会改动包内文件名。

<p align="center"><img src="./assets/panzip-help.png" width="680" alt="使用说明的目录、搜索框和常用操作"></p>

</details>

<a id="batch"></a>

## <img src="./assets/sections/menu.svg" width="26" height="26" align="absmiddle" alt=""> 右键批量解压到同名文件夹

先打开一次 panZip。选中几个压缩包，按 <kbd>Shift</kbd> + <kbd>F10</kbd>，选 **「panZip → 解压到同名文件夹」**。每个包会解压到单独的文件夹，解压完进度窗口会自动关闭。

用鼠标操作时，Windows 11 先点「显示更多选项」。Windows 10 直接点右键就能找到 panZip。

<details>
<summary>右键菜单里的三个解压选项有什么区别？</summary>

以桌面上的 `照片.zip` 为例。

| 右键选项 | 解压后的位置 |
| --- | --- |
| 解压到当前文件夹 | 包里的文件和文件夹直接放到桌面 |
| 解压到同名文件夹 | 先建一个「照片」文件夹，包里的内容都放进去 |
| 智能解压 | 只有一张照片就直接放到桌面。多张散放的照片会放进「照片」文件夹 |

智能解压还会把 `照片/照片/合影.jpg` 整理成 `照片/合影.jpg`。外层还有别的文件时会保留原来的层级。

</details>

<details>
<summary>调整右键菜单的顺序，隐藏不常用的命令</summary>

经常用同一套压缩设置，可以在「工具 → 自定义右键菜单」点「新增」，存成一条快捷命令。想直接把文件拖到 ZIP 图标上，先把 ZIP 关联给 panZip，再到「工具 → 资源管理器右键菜单」启用 ZIP 拖放。确认添加后会保留原包备份。

打开「工具 → 自定义右键菜单」，取消勾选不常用的命令。选中一行，用「上移」「下移」调整顺序，最后点「保存」。

<p align="center"><img src="./assets/panzip-menu.png" width="510" alt="自定义右键压缩、解压命令和顺序"></p>

</details>

<details>
<summary>找不到右键菜单，或点了没反应？</summary>

1. 点「工具 → 右键菜单诊断 → 开始复现」。
2. 在资源管理器里选一个本地 ZIP，按 <kbd>Shift</kbd> + <kbd>F10</kbd>，等一秒。看到 panZip 就展开菜单，再试一次出问题的命令。
3. 回到诊断窗口点「结束复现」。报告会显示有没有捕获到菜单、资源管理器有没有调用组件，以及命令有没有启动程序。

如果使用火绒，在「安全日志」筛选故障时段，点「导出本页日志」，再回到 panZip 点「导入火绒日志」。支持常见 CSV、TSV 和分行文本，最大 8 MiB。仅有同名文件或“仅记录”不能确认拦截。点「复制报告」即可反馈，无需发送整份日志。

按 `Shift + F10` 仍看不到菜单时，可在菜单设置中试用兼容菜单。兼容菜单仅支持单选，切回标准菜单可恢复多选和自定义命令。

第一次打开或更新后，panZip 会为当前账户添加菜单。选过「移除菜单」的用户需要在「工具 → 资源管理器右键菜单」里重新添加。

</details>

<a id="extract"></a>

### 解错位置了，怎么撤销？

回到主窗口按 <kbd>Ctrl</kbd> + <kbd>Z</kbd>，核对包名和位置，再确认撤销。panZip 会永久删除上次解压后没改过的新文件，保留你编辑过的文件和非空目录。

<details>
<summary>解压前能先看看目录吗？遇到同名文件怎么办？</summary>

点「解压到」，勾选「解压前预览目录」。如果本地目标已有同名文件或文件夹，panZip 会先让你选。如果看到「不另建外层文件夹」，勾上就能统一处理同名项。可以保留两份、跳过，或在原件都能安全备份时统一替换。同名文件夹会分开存放。

想先比较两个文件的大小和时间，点「解压后比较」。选「替换并备份」，原件会留在同一目录，扩展名为 `.panZip.bak`。撤销时会检查新文件和备份，确认都没改过才还原。

<p align="center"><img src="./assets/panzip-conflict.png" width="612" alt="比较两份采购清单的大小，可选保留两份、跳过或替换并备份"></p>

只有解压到本地固定磁盘时才能撤销。最多保留最近 5 次记录，从最近一次开始撤销。批量解压算一次，重试单独算一次。预览、拖出和命令行操作不记入撤销记录。只清除记录会保留备份。[记录存放位置与清理方式](./PRIVACY.md)

</details>

<details>
<summary>打开压缩包，里面又是一个压缩包，怎么办？</summary>

点「工具 → 更多解压方式 → 逐层解压」。每层只有一个 ZIP、7Z 或 RAR 就继续。碰到说明文档、图片或多个包时，就把这一层的内容一起解出来。原包会保留。一次最多 8 层，累计不超过 32 GiB。

</details>

<details>
<summary>几个压缩包用同一个密码，要输好几遍吗？</summary>

批量解压时勾选「本批任务使用相同密码」。碰到密码不同的包，panZip 会再问。停止、结束或重试后要重新输入。

在「工具 → 密码管理」里，选一条保存过的密码，点「关联压缩包…」。本机的压缩包改名或移动后，仍能按内容特征匹配。没关联的记录按文件名匹配，点「确定」后才会使用。

复制密码 30 秒后，panZip 会尝试清除它，不影响后来复制的内容。Windows 11 上还可以勾选 Windows Hello，让 panZip 在打开密码库前先验证身份。

</details>

<a id="resume"></a>

## <img src="./assets/sections/resume.svg" width="26" height="26" align="absmiddle" alt=""> ZIP 断点续解 · 解压中断后怎么继续？

上次选了 `D:\照片`，这次还选 `D:\照片`。原来的 ZIP 要留在原处，文件名也别改。

- **上次用主窗口或右键菜单**　再选一次相同的解压方式。普通未加密 ZIP 整包解压时，只要压缩前或压缩后达到 2 GiB，panZip 就会自动保存进度。
- **上次用「解压任务」**　按 <kbd>Ctrl</kbd> + <kbd>J</kbd>，重新添加原包，勾上「ZIP 断点续解」，选上次的文件夹，再点「开始」。小 ZIP 也可以这样续解。

<details>
<summary>哪些文件能跳过？可以删掉 .partial 文件夹吗？</summary>

panZip 会跳过检查通过的完整文件。遇到只解了一半的大文件，会先核对已写好的部分，再从内容对不上或上次停下的地方开始写。

`.panZip-*.partial` 里存着进度，完成后会自动清理。还想继续就留着。确定不再解压时，先停止任务，再删对应的进度文件夹。

只解压选中文件、扫描后解压或用兼容模式时不会保存进度。7Z 可以在任务中暂停，退出后要从头解压。批量任务遇到失败会继续下一个包，处理好问题再点「重试失败项」。

<p align="center"><img src="./assets/panzip-tasks.png" width="720" alt="批量任务中查看每个包的解压状态"></p>

</details>

<a id="search"></a>

## <img src="./assets/sections/search.svg" width="26" height="26" align="absmiddle" alt=""> 怎么在多个压缩包里找文件？

比如要找一份清单，按 <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F</kbd>，选存放压缩包的文件夹，搜「清单」。双击图片或文本可以预览，选中结果点「提取到」就能单独取出来。

<p align="center"><img src="./assets/panzip-search.png" width="720" alt="在 ZIP、7Z 和 TAR.GZ 里找到五份清单"></p>

<details>
<summary>只记得文件里写过「到货日期」</summary>

把「文件名」切换成「文本内容」，输入「到货日期」再搜。可以搜 TXT、日志、CSV 和代码等文本文件，每个文件最大 2 MiB。

<p align="center"><img src="./assets/panzip-text-search.png" width="720" alt="搜索 CSV 里的到货日期"></p>

加密内容、Word、PDF、图片里的文字和压缩包里嵌套的另一个包都不会搜。

</details>

<details>
<summary>经常搜同一个文件夹，怎么快一点？</summary>

勾上「保存文件名索引」。下次只需重新读有变化或还没记下来的包。索引用当前 Windows 账户加密，最多 32 MiB，只保留最近一次搜索的文件夹。正文、加密包和分卷包都不会存进索引。点「清除索引」就能删除。

</details>

<a id="compare"></a>

## <img src="./assets/sections/compare.svg" width="26" height="26" align="absmiddle" alt=""> 对比两个压缩包

上周的周报是 ZIP，这周换成了 7Z。点「工具 → 对比压缩包」，把两个包分别拖到「旧版」和「新版」，点「对比」。

<p align="center"><img src="./assets/panzip-compare.png" width="720" alt="对比两份周报，新增一份清单、修改三份、删除一份"></p>

只要有变化的表格？点 **「提取新增和修改」**，图里的 4 份表格就会放进新文件夹。旧文件原样保留。

<details>
<summary>如何判断文件有变化？</summary>

panZip 按包内路径、文件大小和 CRC 对比，忽略时间、注释和空目录。非空文件大小相同但缺少校验值时，会标成「待核对」。这类文件需要手动确认，不会自动提取。

</details>

<a id="pack"></a>

## <img src="./assets/sections/pack.svg" width="26" height="26" align="absmiddle" alt=""> 创建 ZIP、7Z 和 TAR.GZ 压缩包

按 <kbd>Ctrl</kbd> + <kbd>N</kbd> 选文件，或把文件夹拖进窗口。选好格式和保存位置，点「开始压缩」。

| 打&#8288;包&#8288;方&#8288;式 | 选哪里 |
| --- | --- |
| 分开打包 | 多选文件夹，勾上「分别压缩」 |
| TAR.GZ | 右键文件夹，选「panZip → 压缩为 TAR.GZ」 |
| 设置密码 | 想用中文密码或隐藏文件名，选 7Z，在「密码与分卷」里勾上「加密」 |
| 分卷压缩 | 选 ZIP 或 7Z，输入每份上限，如 100 MB。窗口会预估卷数，纯数字按 MiB 算 |

<details>
<summary>选择格式、压缩等级、密码和分卷大小</summary>

<p align="center"><img src="./assets/panzip-pack.png" width="650" alt="新建压缩包，选中三个月的报表"></p>

- 勾选「压缩后检查完整性」，打包后再读一遍，确认能正常解压。
- 点「采用推荐」应用建议的格式和压缩等级。想下次接着用，勾上「记住格式和等级」。
- 选 ZIP 或 7Z，展开「密码与分卷」设置密码或每卷大小。ZIP 支持 AES-256，7Z 还可以隐藏文件名。
- 编辑未加密的 ZIP、ZIPX 和 7Z 时，可按 <kbd>F2</kbd> 改名，按 <kbd>Ctrl</kbd> + <kbd>Enter</kbd> 编辑 UTF-8 文本。写回前会备份原包。

</details>

<a id="benchmark"></a>

## <img src="./assets/sections/speed.svg" width="26" height="26" align="absmiddle" alt=""> 压缩和解压实测

同一台电脑上，比较 3.6.0 开发期间几项优化前后的完整解压用时。

| 压缩包 | 优化前 | 优化后 |
| --- | ---: | ---: |
| 固实 RAR5 · 2.25 GiB | 4.40 秒 | **2.30 秒** |
| 7Z · 2.25 GiB，9 个压缩组 | 2.49 秒 | **2.10 秒** |
| 7Z · 2.25 GiB，1 个压缩组 | 3.04 秒 | **2.81 秒** |
| ZIP · 12,000 个小文件 | 2.99 秒 | **2.77 秒** |
| ZIP64 · 20.15 GiB | 226.70 秒 | **143.01 秒** |

前四项取三轮中位数，大 ZIP 各测一轮。解压大 ZIP 时，读取同盘另一个文件的等待中位数从 28.56 毫秒降到 2.25 毫秒。[查看各轮结果和测试方法](./benchmarks/README.md)

<details>
<summary>与 Bandizip、7-Zip 和 WinRAR 的对比（panZip 3.1.0）</summary>

<p align="center"><a href="./benchmarks/README.md"><img src="./assets/benchmark.svg" width="720" alt="panZip 3.1.0、Bandizip、7-Zip 和 WinRAR 压缩与解压用时，越短越快"></a></p>

图中采用各款软件在同一台电脑、同一样本上的首次计时。[查看当时的版本和样本](./benchmarks/README.md#310-压缩与解压对照)

</details>

<details>
<summary>同一块硬盘同时解压两个大包，为什么有一个在等？</summary>

两个窗口各要写入至少 2 GiB，而且目标在同一块能识别的本地硬盘上时，后一个任务会排队。写到不同硬盘可以同时进行。固态盘连续几次读文件变慢时，panZip 会暂时放慢写入。

解压内容达到 2 GiB 时，窗口还会提示有足够空间的其他物理硬盘，保存位置由你选。[同盘、跨盘和 20 GiB ZIP 实测](./benchmarks/README.md#scheduling)

</details>

## <img src="./assets/sections/formats.svg" width="26" height="26" align="absmiddle" alt=""> 支持的压缩格式

| 操&#8288;作 | 常用格式 |
| --- | --- |
| 创建<br>解压 | ZIP、7Z、ZIPX、TAR、TAR.GZ、TAR.BZ2、TAR.XZ、TGZ、TBZ2、TXZ、GZ、BZ2、XZ、LZH、ISO、自解压 EXE |
| 打开<br>提取 | RAR、RAR5、CAB、WIM、DMG、ZST、ASAR、BR、LZ4、UU、UUE、XXE 等 |

**RAR 解压**支持加密 RAR 和分卷包。把所有分卷放在一起，从 `.part2.rar` 或 `.r00` 打开也可以。预览加密内容时，点「工具 → 使用密码打开」。

<details>
<summary>ZIP、RAR5 和 7Z 分别能用几个线程解压？</summary>

- **ZIP / ZIP64**　常规 ZIP 的独立文件可并行解压，最多设置 64 个解码线程。单个大文件按块处理。文件数量、大小或偏移超出经典 ZIP 的范围时，创建压缩包会自动使用 ZIP64。
- **大 ZIP**　压缩包或解压内容达到 2 GiB 时，自动模式最多用 4 个线程解码，1 个线程顺序写盘。程序根据可用内存和磁盘负载调整写入速度。
- **RAR5**　未加密的单卷包最多可同时解压 4 个独立压缩的文件。固实包仍按顺序解码。
- **7Z**　panZip 可以直接创建和提取普通 7Z。独立的 LZMA 或 LZMA2 压缩组最多可同时解压 4 组。如果后面的文件需要用到前面的数据，panZip 会按顺序解压。
- **RAR5 和 7Z 的并行条件**　整个包解压后不足 4 MiB 时顺序解码。要提取的内容达到 2 GiB 时，只有源盘和目标盘都支持快速随机读写，程序才会并行解码。实际线程数还取决于各文件或压缩组的大小和可用内存。
- **TAR 和 GZIP**　直接按流读写。处理 TAR.GZ、TAR.XZ 和 TAR.BZ2 时，无需在临时目录放一份完整 TAR。

加密压缩、分卷、部分编码和编辑操作会用到内置兼容组件，正常退出后清理。电脑上无需另装 7-Zip 或 Java。[完整使用说明](./使用说明.txt) · [格式与测试记录](./功能对照与实测.txt)

</details>

## <img src="./assets/sections/feedback.svg" width="26" height="26" align="absmiddle" alt=""> 解压常见问题

<details>
<summary>没装 WinRAR 或 7-Zip，用什么解压工具打开 RAR？</summary>

下载上面的免安装版，双击 `panZip.exe`，把 RAR 文件拖进窗口。点「解压到」可以解压整个包，只需要几个文件就选中后拖到目标文件夹。

panZip 能解压 RAR，不能创建 RAR。要把文件打包发给别人，按 <kbd>Ctrl</kbd> + <kbd>N</kbd>，选 ZIP 或 7Z。

</details>

<details>
<summary>能先查毒再解压吗？</summary>

点「工具 → 更多解压方式 → 扫描后解压」。Microsoft Defender 会先查压缩包，再检查临时解压出来的文件。扫描失败时，文件不会放进你选的文件夹。

</details>

<details>
<summary>提示需要下一分卷，应该打开哪个文件？</summary>

把所有分卷放在同一个文件夹，保留原文件名。打开 `资料.7z.002`、`资料.zip.002` 或 `资料.part2.rar`，panZip 会自动找首卷。多选同一组只处理一次。

缺首卷或中间卷时，按提示补齐对应文件。如果编号连续但仍然打不开，请检查末卷是否已下载完整。

</details>

<details>
<summary>ZIP 解压后中文文件名乱码怎么办？</summary>

打开「工具 → 文件名编码 → 对照预览」，左边是当前名称，右边是换编码后的名称。中文老 ZIP 可以试 GBK，生僻字试 GB18030，日文试 Shift-JIS。选对后点「应用」再解压。

</details>

<details>
<summary>ZIP 多线程解压要开到 64 个线程吗？</summary>

一般用默认的自动设置就好。比如 ZIP 里有几千张照片，panZip 可以同时解压多张。包里只有一个大视频时，多开线程也没用。

64 是 ZIP 解码线程的上限，改这个设置不会影响 RAR 和 7Z 解码。[查看大包和小包的实测用时](#benchmark)

</details>

<details>
<summary>ZIP 解压失败，怎么检查和修复？</summary>

能打开时，按 <kbd>F5</kbd> 检查完整性，也可以试「工具 → 更多解压方式 → 兼容模式解压」。

打不开时，先重新下载。拿不到原包，可以直接点「工具 → 修复 ZIP」。能通过校验的内容会另存为 `.recover.zip`，原包不变。

只有文件头可读、未加密、有 CRC 且使用 Store 或 Deflate 的文件才能恢复。已经丢失的数据无法补回。

</details>

<a id="windows-setup"></a>

## <img src="./assets/sections/setup.svg" width="26" height="26" align="absmiddle" alt=""> Windows 安装和卸载

推荐使用 64 位 Windows 10 或 11。两个版本用的是同一份主程序，都不需要管理员权限。

- **[安装版](https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip-3.12.0-x64-Setup.exe)**　双击安装包，装好后从开始菜单打开。默认装在 `%LOCALAPPDATA%\Programs\panZip`。
- **[免安装版](https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip.exe)**　把 `panZip.exe` 放进常用的文件夹，双击就能用。

两个文件都没有 Windows 发布者签名。首次运行前，可以按下面的步骤核对 SHA-256。

<details>
<summary>用 Scoop 安装免安装版</summary>

```powershell
scoop bucket add panzip https://github.com/javahbp-cpu/panZip.git
scoop install panzip/panzip
```

升级前先关闭 panZip，然后运行 `scoop update panzip`。卸载用 `scoop uninstall panzip`。

</details>

<details>
<summary>怎么卸载？</summary>

安装版在 Windows「已安装的应用」里找到 panZip，点「卸载」。

免安装版先到「工具 → 资源管理器右键菜单」移除已启用的菜单，再关闭 panZip，删除 EXE。[查看设置和临时文件的清理方法](./PRIVACY.md)

</details>

<details>
<summary>Windows 提示“未知发布者”，怎么核对文件？</summary>

下载后在文件所在目录打开 PowerShell，运行与下载文件对应的一行命令。在 [Windows 发布页](https://github.com/javahbp-cpu/panZip/releases/tag/v3.12.0) 找到同名文件的 SHA-256 进行核对。结果不一致时请勿运行。

```powershell
Get-FileHash ./panZip-3.12.0-x64-Setup.exe -Algorithm SHA256
Get-FileHash ./panZip.exe -Algorithm SHA256
```

</details>

<details>
<summary>双击压缩包时，怎么让 Windows 用 panZip 打开？</summary>

首次单独打开 panZip 时点「去设置」，或随时点「工具 → 文件关联」。在 Windows 设置里，为 ZIP、RAR 或 7Z 选择 panZip。移动过免安装版后，请重新设置。

</details>

<details>
<summary>Windows 7 能用吗？</summary>

3.12.0 通过了 Windows 7 SP1 x64 静态导入检查，未做旧系统实机验收。Windows 7 SP1、8 和 8.1 上的解码进程没有沙箱保护，会使用当前账户的权限。请只处理来源可信的压缩包。32 位 Windows 无法运行主程序。

旧系统要自动更新，需要 TLS 1.2 和有效的根证书。

读取 ISO 不需要额外工具，创建 ISO 则需要支持 ISO 9660 的系统 `tar.exe`，Win7 默认没有。编辑 Office 文档需要本机装有关联的编辑器。

</details>

<a id="updates"></a>

## <img src="./assets/sections/update.svg" width="26" height="26" align="absmiddle" alt=""> 下载安全与更新

panZip 同时检查 Gitee 和 GitHub。任一站点查到新版并通过验签，就会提示你更新。3.6.0 起，panZip 先从 Gitee 公开发行页查版本，读不到时再用查询接口。

确认更新后，panZip 直接下载发行版附件。如果下载一直很慢，会同时从另一站下载同一版本，采用先通过校验的那份。这可能会多用一些流量。

1. 点「工具 → 检查更新」，看完更新内容和下载大小，点「下载更新」。
2. 等窗口底部显示「新版已就绪」或「已验证」，关闭**所有** panZip 窗口。
3. 重新打开刚才那份程序，在「工具 → 关于 panZip」里看版本号和更新内容。

<details>
<summary>重新打开还是旧版？</summary>

如果提示文件被占用，先关掉正在用它的程序，再点「重试」。如果下载文件夹和开始菜单各有一份 panZip，分别打开看看版本号。双击压缩包时打开了旧版，可以在新版的「工具 → 文件关联」里重新设置。

3.5.5 及更早版本的在线更新仍需连接 GitHub。连不上时，可以先从 [Gitee 下载新版](https://gitee.com/hu_bao_pan/panZip/releases/tag/v3.12.0)。自动更新需要能写入程序目录。panZip 使用当前账户的代理设置，安装前会核对更新清单的签名、版本号、文件大小和 SHA-256。下载中断或校验失败会保留原版。

**用安装包升级**　关闭所有 panZip 窗口，将安装包安装到原目录，再从开始菜单打开一次 panZip，刷新已启用的右键菜单。若「打开方式」仍指向另一份 panZip，可在「工具 → 文件关联」里切换。

从 3.3.3 起，安装包会在写入前核对安装记录和主程序的版本，阻止降级，允许同版重装。此前发布的安装包没有这项保护。使用免安装版时，请先关闭程序，再用 [3.12.0 免安装版](https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip.exe) 替换原来的 `panZip.exe`。

</details>

<details>
<summary>不想收到更新提醒，怎么关？</summary>

默认在打开主窗口时检查一次，之后每 30 分钟检查一次。只想跳过这版就点「暂不更新」。要关闭自动检查，取消勾选「工具 → 自动检查更新」。右键压缩、解压和命令行任务不会检查更新。

随时可以手动检查更新。如果没有新版，窗口会列出本机版本和自动更新通道版本。开始收到数据后，底部会显示下载速度和预计剩余时间。

</details>

<details>
<summary>旧版可以直接升到最新版吗？</summary>

可以。打开「工具 → 检查更新」，确认下载。看到「新版已就绪」或「已验证」后，关闭所有 panZip 窗口，再打开原来的程序。安装版也可以用[新安装包](#windows-setup)覆盖升级。

- **3.0.1 起**　可以先看更新内容和下载大小，再决定是否下载。
- **2.4.2 至 3.0.0**　先询问是否下载，旧提示框里没有更新摘要。
- **1.6.0 至 2.4.1**　开启自动更新后会在后台下载，正常退出时安装。
- **1.5 及更早版本**　请[下载免安装版](https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip.exe)，关闭旧程序后使用新文件。

</details>

<a id="linux"></a>

## <img src="./assets/sections/linux.svg" width="26" height="26" align="absmiddle" alt=""> Linux 桌面预览版 1.5.1

在统信 UOS、银河麒麟等 Linux 桌面系统上，运行 `uname -m` 查看处理器架构。按发行版选 DEB 或 RPM，免安装选 tar.gz。

<p>
  <strong>Intel / AMD · x86_64</strong><br>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.deb"><img src="./assets/buttons/deb.svg" width="68" height="28" alt="x86_64 DEB"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.rpm"><img src="./assets/buttons/rpm.svg" width="68" height="28" alt="x86_64 RPM"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.tar.gz"><img src="./assets/buttons/tar.svg" width="68" height="28" alt="x86_64 tar.gz"></a>
</p>

<p>
  <strong>ARM64 · aarch64</strong><br>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.deb"><img src="./assets/buttons/deb.svg" width="68" height="28" alt="ARM64 DEB"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.rpm"><img src="./assets/buttons/rpm.svg" width="68" height="28" alt="ARM64 RPM"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.tar.gz"><img src="./assets/buttons/tar.svg" width="68" height="28" alt="ARM64 tar.gz"></a>
</p>

<p>
  <strong>龙芯 · loongarch64（新 ABI）</strong><br>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.deb"><img src="./assets/buttons/deb.svg" width="68" height="28" alt="LoongArch64 DEB"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.rpm"><img src="./assets/buttons/rpm.svg" width="68" height="28" alt="LoongArch64 RPM"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.tar.gz"><img src="./assets/buttons/tar.svg" width="68" height="28" alt="LoongArch64 tar.gz"></a>
</p>

DEB 和 RPM 带有 DDE 右键配置和 Peony 3 菜单插件，安装通常需要管理员授权。没有管理员权限，可以下载 tar.gz，解开后运行 `panzip`。系统需要有 Qt 5 Widgets、libarchive 和对应版本的 libzip。

预览版支持 ZIP、7Z、TAR、TAR.GZ 压缩和解压，也能创建 AES-256 加密 ZIP、搜索文件和批量解压。这个版本还没加入自动更新，7Z 仍使用系统的 libarchive。

从源码构建的 Linux 版支持简体中文、繁體中文和英语。在「语言 / Language」中选择，重启 panZip 后生效。

[查看 Linux 运行库版本和安装说明](./linux/README.md)

## <img src="./assets/sections/build.svg" width="26" height="26" align="absmiddle" alt=""> 构建与测试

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

<a id="windows-解码沙箱"></a>

<details>
<summary>Windows 解码沙箱</summary>

3.12.0 包含 libdeflate 1.27。仅 Windows 7 SP1、8 和 8.1 使用无沙箱保护的兼容模式。窗口标题会持续标明，首次解码前需要确认，命令行会向标准错误输出警告。

在 Windows 10 和 11 上，解压、测试、续解、ZIP 修复、预览和内容搜索涉及的解码在[低权限 AppContainer（LPAC）](https://learn.microsoft.com/zh-cn/windows/win32/secauthz/implementing-an-appcontainer) 中运行。每个任务使用独立身份，不授予网络、通用注册表读取或文档库权限。主进程在解码前核对令牌并限制进程数和内存。系统不支持隔离或策略阻止创建容器时，任务会停止并显示原因。

- 内置解码器按卷号和条目序号请求句柄。主进程只提供本次输入的只读句柄及选中条目的暂存文件，负责最终命名、覆盖确认和来源标记。
- 7-Zip 兼容引擎按路径读取。主进程会在支持 Windows 权限控制的临时盘上复制所需组件和压缩包分卷。解压时还需要临时输出空间。引擎退出后，主进程核对清单并复制普通文件。
- 沙箱限制解码进程。主窗口、部分格式的目录解析、压缩和最终保存仍使用当前用户的权限。打开解压出的程序或文档前，请先确认来源。

</details>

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

安装包写到 `build/installer/`。在未安装 panZip 的专用 Windows 测试账户中，可运行 `./installer/ci.ps1` 检查全新安装、覆盖升级、重装、防降级、文件占用、来源标记和卸载。升级测试在本地模拟 3.6.0 的程序版本和安装记录，无需下载旧安装包。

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

构建后可单独运行 `./src/test_tasks.ps1 -ListOnly`，检查列表筛选和排序、文件夹导航、预览后保留选区、首屏补全、取消与撤销。测试自行创建临时压缩包，无需下载 RAR 样本。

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

脚本核对公钥和程序内置说明，用 ECDSA P-256 和 SHA-256 签署三份清单。每份都包含平台、版本、字节数和程序摘要。第二版增加中文更新说明，第三版包含十种语言的更新说明。仓库只保存公钥。

使用标签 `v主版本.次版本.补丁号` 发布 `panZip.exe`、`panZip.update`、`panZip.v2.update` 和 `panZip.v3.update`。为兼容 1.6.0 和 1.7.0，将 `panZip.exe` 和 `panZip.update` 分别复制为 `FengZip.exe` 和 `FengZip.update`，一同上传。

如需用当前源码复测 3.12.0 签名通道，将该版本的 `panZip.exe`、`panZip.update`、`panZip.v2.update`、`panZip.v3.update` 放在仓库下的 `channel/` 中。以下命令在临时目录里模拟 3.11.0 升级，不会替换日常使用的程序。

```powershell
./src/test_update.ps1 -Exe ./channel/panZip.exe -Manifest ./channel/panZip.update -ChannelVersion 3.12.0 -FromVersion 3.11.0 -LiveRace
```

先把附件传到 GitHub 草稿，再发布正式版。[同步到 Gitee](https://github.com/javahbp-cpu/panZip/actions/workflows/gitee-release.yml) 会等两边的标签指向同一提交，核对签名后同步发行说明、安装包、免安装版、三份清单和 7-Zip 源码。附件回读一致后才转为正式版。Linux 预览包和旧版更新别名保留在 GitHub。

维护者在 GitHub Actions 配置 `GITEE_TOKEN`，使用仅授权目标仓库的 Gitee 令牌，勾选 `projects`。如需复查，在上述工作流点 **Run workflow**，选 `main` 并填入标签。默认只核对，取消勾选可补传最新正式版中断的同步任务。已公开的 Gitee 版本不会被覆盖。

两边都发布后，用 `./src/test_update.ps1 -Live` 分别下载复测。测试仅替换隔离目录中的模拟旧版。若签名密钥丢失，已有客户端无法信任新密钥，须手动安装含新公钥的版本。

</details>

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

## <img src="./assets/sections/verify.svg" width="26" height="26" align="absmiddle" alt=""> 发布安全

- [签名说明](./CODE_SIGNING.md)
- [隐私说明与卸载方法](./PRIVACY.md)
- [Windows 构建记录](https://github.com/javahbp-cpu/panZip/actions/workflows/windows.yml)

## <img src="./assets/sections/license.svg" width="26" height="26" align="absmiddle" alt=""> 开源许可

panZip 自有代码采用 [GNU GPL 第 3 版](./LICENSE)（`GPL-3.0-only`）。你可以使用、修改和商用。向他人分发原版或修改版时，请保留许可和版权声明，按 GPL 第 3 版的要求提供对应源码。仅供自己使用的修改无需公开。

第三方组件保留各自的许可。Windows 版内置的 7-Zip 组件适用 LGPL 和 BSD 许可。

<details>
<summary>第三方组件</summary>

- [7-Zip 26.06](https://github.com/ip7z/7zip)
- [libdeflate 1.27](https://github.com/ebiggers/libdeflate/releases/tag/v1.27)
- [Brotli 1.2.1](https://github.com/google/brotli/releases/tag/v1.2.1)
- [LZ4 1.12.0](https://github.com/lz4/lz4)
- [yyjson 0.13.0](https://github.com/ibireme/yyjson)

许可声明可在「工具 → 第三方许可」中查看。[下载对应版本的 7-Zip 源码](https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz)。

</details>
