# Privacy policy · 隐私说明

## Windows 版

panZip 在本机读取、搜索和解压文件。程序不向项目维护者发送压缩包、文件名、密码、搜索词或使用统计。

**更新检查**　主窗口默认在启动时和之后每 30 分钟通过 HTTPS 检查更新。从 3.5.6 起，程序同时查询 Gitee 和 GitHub。两个站点及其下载服务会收到 IP 地址、请求路径和包含 panZip 版本的用户代理。确认更新后才下载程序。下载中断时可从另一站重新下载。持续低速时，程序可能同时从两站下载同一版本，采用先通过校验的文件，这会额外消耗流量。取消勾选「工具 → 自动检查更新」即可关闭定时检查。右键和命令行压缩、解压不检查更新。[Gitee 个人信息保护政策](https://gitee.com/terms) · [GitHub 隐私声明](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement)

**本机数据**　只有主动保存的密码才写入当前用户的 Windows 凭据管理器。可在密码管理窗口删除。选择关联本机压缩包时，凭据备注会保存文件长度与部分内容的合并摘要。Windows Hello 验证仅限 panZip 内部。复制密码后，程序会在 30 秒后或退出时尝试清除仍属于本次复制的内容。解压进度和临时文件保存在本地。

**最近打开与剪贴板**　最近记录默认关闭。开启后，最多 10 个压缩包路径由当前 Windows 账户加密保存到 %LOCALAPPDATA%\panZip\Recent.dat。清空或关闭后删除记录。工具栏偏好保存在当前用户的注册表。复制包内文件时，应用请求剪贴板文件数据后才会生成本地临时副本。剪贴板被替换或退出时会尝试清理。复制路径会把路径文字放进系统剪贴板。

**快捷操作与注释**　右键快捷操作的名称、保存位置、压缩或解压设置和缩略图偏好保存在当前用户的注册表。可在「自定义右键菜单」删除快捷操作。勾选「记住这条注释」后，本机会用当前 Windows 账户加密保存注释。点「清除记录」可删除这份记录。写进压缩包的注释对收件人可见。

**文件来源**　从 3.3.1 起，解压文件和修复后的 ZIP 在支持命名流的磁盘上继承原包的 Windows 来源标记（Zone.Identifier）。标记可能包含下载网址和来源页网址。panZip 在本机复制标记，不访问其中的网址。

**撤销解压**　窗口或右键解压后，panZip 用当前 Windows 账户加密保存最近最多 5 次可撤销操作的包名、输出路径和文件属性。记录位于 %LOCALAPPDATA%\panZip\last-extraction.dat。选择「工具 → 撤销上次解压 → 仅清除记录」可逐条删除记录。替换时保留的 .bak 原件放在目标文件旁，清除记录不会删除原件。

**文件名索引**　跨压缩包搜索默认不保存索引。勾选「保存文件名索引」后，程序将最近一次搜索的文件夹、压缩包路径、文件属性和包内文件名、大小、序号加密保存到 %LOCALAPPDATA%\panZip\search-index.dat。加密包、分卷包和文件正文不写入索引。点「清除索引」即可删除。程序不会在后台扫描。

**本地诊断**　右键菜单诊断在本机检查注册表、菜单文件和桌面资源管理器的组件加载状态。点「开始复现」后，最多 5 分钟内检查当前会话的资源管理器传统菜单是否出现 panZip，汇总菜单组件的调用状态和错误码。结束复现或关闭窗口即停止。不会截图，也不记录选中的文件名。检查时会查询本机 AppLocker、应用控制和 Defender 的相关事件。仅在你选择文件后读取火绒日志，原始日志不会上传或另存。点「复制报告」只复制检查结果，包括时间、组件类别和错误码，不含原始日志、用户名或完整路径。更新成功后，在当前用户注册表中保存版本和程序路径的摘要，供下次启动提示使用。

**查毒**　选择扫描或开启「扫描后解压」会调用 Microsoft Defender。是否使用云保护或提交样本取决于 Windows 的安全设置。[Microsoft 隐私声明](https://privacy.microsoft.com/privacystatement)

**移除程序**　首次打开主窗口或完成自动更新时，panZip 默认给当前用户添加资源管理器子菜单。可在「工具 → 资源管理器右键菜单」选择「移除菜单」。如有需要，在 Windows 设置中改回文件关联，删除已保存的密码，退出后删除 panZip.exe。正在使用的菜单组件可能要等资源管理器释放后才能移除。

## Windows app

panZip processes archives and searches locally. It sends no archive contents, filenames, passwords, search terms or usage analytics to the maintainer.

By default, the main window checks for updates over HTTPS on startup and every 30 minutes. Starting with 3.5.6, it checks both Gitee and GitHub. Both sites and their download providers receive the IP address, requested path and a user agent with the panZip version. The executable downloads only after confirmation. An interrupted download may restart from the other site. If a download stays slow, panZip may download the same version from both sites and use the first verified copy. This can use extra data. Turn off **工具 → 自动检查更新** to stop scheduled checks. Shell and command-line archive tasks skip update checks. See [Gitee’s privacy policy](https://gitee.com/terms) and the [GitHub privacy statement](https://docs.github.com/en/site-policy/privacy-policies/github-general-privacy-statement).

Explicitly saved passwords use Windows Credential Manager. You can remove them in the password manager. Linking a local archive stores a digest of its length and sampled content in the credential comment. Windows Hello checks only apply within panZip. After 30 seconds or on exit, panZip tries to clear a copied password if the clipboard is unchanged. Temporary files and extraction progress stay on the device.

**Recent archives and clipboard.** History is off by default. When enabled, Windows encrypts up to ten archive paths for your account in %LOCALAPPDATA%\panZip\Recent.dat. Clearing or disabling history deletes this file. Toolbar preferences are stored in your user registry. When an application requests copied files, panZip extracts temporary local copies and attempts to remove them when the clipboard changes or panZip exits. Copying paths puts plain text on the system clipboard.

**Shortcuts and comments.** The current user's registry stores shortcut names, destinations, archive settings and the thumbnail preference. Remove shortcuts in **自定义右键菜单**. If you select **记住这条注释**, Windows encrypts the saved comment for your account. Choose **清除记录** to remove that copy. Anyone who receives an archive can read comments you include in it.

**File origin.** Starting with 3.3.1, extracted files and repaired ZIP archives inherit the original archive's Windows Mark of the Web on file systems that support named streams. The `Zone.Identifier` stream can include download and referrer URLs. panZip copies this metadata locally without contacting those URLs.

**Undo extraction.** The app encrypts up to five recent eligible extraction records with Windows Data Protection for the current user. It stores the archive name, output paths and file metadata in %LOCALAPPDATA%\panZip\last-extraction.dat. Choose **工具 → 撤销上次解压 → 仅清除记录** to clear the newest record. Original files backed up during replacement remain alongside the extracted files with a .bak extension.

**File name index.** The index is off by default. Enabling **保存文件名索引** stores one search folder, archive paths, file metadata, entry names, sizes and positions in %LOCALAPPDATA%\panZip\search-index.dat. Windows Data Protection encrypts the index for the current user. Encrypted and split archives and file contents are excluded. Click **清除索引** to delete the index. There is no background scan.

Menu diagnostics check registration, menu files and the desktop Explorer process locally. During reproduction, panZip checks classic Explorer menus for its entry and records component call status and error codes in memory. Sampling stops after five minutes, when you end the test or when you close the dialog. It captures no screenshots or selected filenames. Diagnostics query local AppLocker, Code Integrity and Defender events and read Huorong exports only when you select a file. Raw logs are neither saved nor uploaded. The report is copied only on request. It omits usernames, full paths and raw event text. After an update the current user's registry stores the version and a hash of the executable path for a one-time confirmation.

Optional scans use Microsoft Defender. Cloud protection and sample submission depend on Windows settings. See the [Microsoft privacy statement](https://privacy.microsoft.com/privacystatement).

The main window and automatic updates enable a per-user Explorer submenu by default. To remove panZip, choose **工具 → 资源管理器右键菜单 → 移除菜单**, restore any file associations in Windows Settings, remove saved passwords, exit and delete panZip.exe. Explorer may retain components until it releases them.
