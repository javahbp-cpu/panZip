<p align="right">
  <a href="./README.md"><img src="./assets/buttons/zh.svg" width="82" height="32" alt="简体中文"></a><a href="./README.en.md"><img src="./assets/buttons/en-active.svg" width="82" height="32" alt="English (current)"></a>
</p>

<h1 align="center">
  <img src="./assets/sail.png" width="40" height="40" align="absmiddle" alt="">
  panZip · Portable file archiver for Windows
</h1>

<p align="center">
  Extract ZIP, RAR and 7Z files, compare two archives or find a file across many of them.<br>
  Free and open source. Portable EXE and per-user installer available.
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.4"><img src="https://img.shields.io/badge/installer-v3.5.4-blue" alt="Windows installer 3.5.4"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases"><img src="https://img.shields.io/github/downloads/javahbp-cpu/panZip/panZip.exe?displayAssetName=false&amp;label=EXE%20downloads" alt="Downloads of panZip.exe across releases, including updates"></a>
  <a href="https://github.com/javahbp-cpu/panZip/stargazers"><img src="https://img.shields.io/github/stars/javahbp-cpu/panZip?style=flat" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip-3.5.4-x64-Setup.exe"><img src="./assets/buttons/installer-en.svg" width="224" height="50" alt="Download installer"></a>&ensp;
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip.exe"><img src="./assets/buttons/portable-en.svg" width="224" height="50" alt="Download portable"></a><br>
  Windows x64 · Chinese UI · Update via <strong>工具 → 检查更新</strong>
</p>

<p align="center">
  <a href="#quick-start"><img src="./assets/toolbar/start-en.svg" width="144" height="48" alt="Quick start"></a><a href="#batch"><img src="./assets/toolbar/menu-en.svg" width="144" height="48" alt="Right-click"></a>
  <a href="#resume"><img src="./assets/toolbar/resume-en.svg" width="144" height="48" alt="Resume ZIP"></a><a href="#search"><img src="./assets/toolbar/search-en.svg" width="144" height="48" alt="Find files"></a>
</p>

<details>
<summary align="center">More downloads and support</summary>

<p align="center">
  <a href="#windows-setup"><img src="./assets/toolbar/setup-en.svg" width="140" height="42" alt="Installation"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.4"><img src="./assets/toolbar/verify-en.svg" width="140" height="42" alt="Checksums"></a><br>
  <a href="#linux"><img src="./assets/toolbar/linux-en.svg" width="140" height="42" alt="Linux builds"></a>
  <a href="#compare"><img src="./assets/toolbar/compare-en.svg" width="140" height="42" alt="Compare"></a><br>
  <a href="#benchmark"><img src="./assets/toolbar/speed-en.svg" width="140" height="42" alt="Benchmarks"></a>
  <a href="https://github.com/javahbp-cpu/panZip/issues"><img src="./assets/toolbar/feedback-en.svg" width="140" height="42" alt="Feedback"></a>
</p>

</details>

<a id="compare"></a>

## What changed between two archives?

Last week's warehouse report came as a ZIP. This week's is a 7Z. Open **工具 → 对比压缩包** and drag the two files into the old and new slots. The list shows additions, changes and deletions.

![Comparing two weekly reports, with one new file, three edits and one deletion](./assets/panzip-compare.png)

Click **提取新增和修改** to save the four new or edited spreadsheets in a separate folder. The original files stay in place.

<details>
<summary>How does panZip compare files?</summary>

It compares paths, file sizes and CRCs. It ignores timestamps, comments and empty folders. Nonempty files of the same size without a usable checksum are marked for review and excluded from automatic extraction.

</details>

<a id="windows-setup"></a>

## Install and uninstall on Windows

Double-click [panZip-3.5.4-x64-Setup.exe](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip-3.5.4-x64-Setup.exe) to run the Chinese-language setup wizard. It installs for the current user under `%LOCALAPPDATA%\Programs\panZip` by default, with no admin rights required. Launch panZip from the Start menu and uninstall it from Windows **Installed apps**.

The installer has no Authenticode signature, so Windows may show an unknown publisher. Run `Get-FileHash .\panZip-3.5.4-x64-Setup.exe -Algorithm SHA256` and compare with the checksum on the [installer release page](https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.4) before running it.

**Updated in 3.5.4**　The help guide now answers common questions step by step. Open **工具 → 使用说明** and search for **断点续解** to learn how to resume a ZIP extraction. [View screenshot](./assets/panzip-help.png)

**Open archives by double-clicking**　Choose **去设置** on first launch to set panZip as the default for ZIP, RAR or 7Z in Windows. You can also do this later under **工具 → 文件关联**.

Updating from 3.5.0 also brings libdeflate 1.27 and the [decoder sandbox](#windows-decoder-sandbox) on Windows 10 and 11. Windows 7 SP1, 8 and 8.1 use compatibility mode without sandbox protection.

**Drag to extract**　Drag files from an archive to your desktop or a folder and release the mouse to start extraction.

<details>
<summary>Fixes and tips for the 3.4 series</summary>

**Fixed in 3.4.6**　You can use ordinary Windows paths to open, extract, resume or create ZIP archives in deeply nested folders. When you keep both copies of a long filename, rename an entry or save edited text, panZip leaves room for numbering and backup extensions. Existing backups stay intact.

ZIP repair now keeps each recoverable file that passes its CRC check, even when several entries share a name. It numbers conflicting names and keeps folders such as `Docs` and `docs` separate. The repaired archive is saved as a new `.recover.zip` file. The original stays unchanged.

**Name conflicts across formats since 3.4.5**　When a 7Z, RAR, TAR or compressed TAR archive contains both a file named `docs` and a folder named `docs/`, panZip now extracts both. It also keeps `Docs` and `docs` separate. Standard extraction numbers the later item, skipping names already in use. When you keep both copies of a long filename, panZip shortens the base name to fit the number and keeps extensions such as `.tar.gz` intact.

panZip reads file lists directly from ZIPX, JAR, APK, XPI and CBZ archives that use Store or Deflate. If a confirmed update download is interrupted or incomplete, panZip retries once from the start. Separate messages identify incomplete downloads and SHA-256 mismatches.

**ZIP extraction and setup checks since 3.4.4**　For ZIP archives, panZip has kept conflicting files and folders separate since 3.4.4. Chinese and multiline comments retain their text and line breaks. The installer and uninstaller check program files and Start menu shortcuts before making changes. If a file stays locked, close the program using it and try again.

**Duplicate names since 3.4.3**　If a ZIP contains two copies of `report.txt`, selecting the second copy previews, extracts or drags out that copy. The `[#number]` beside a duplicate name is the original entry number and stays the same after sorting. Extracting both files keeps both copies and skips names already in use, such as `report (2).txt`. This works with stored and Deflate ZIP entries. If the compatibility engine cannot tell identical names apart, select the entire group or extract the whole archive.

Large directories and compatibility formats open faster. If another application locks the archive while you edit text with `Ctrl + Enter`, panZip reopens the editor with your unsaved text. Copy it or retry after releasing the lock.

**File operations since 3.4.2**　Reopen the archive if it was changed or replaced. Double-clicking `Docs` shows just that folder. Typing a search still covers the entire archive. Sorting and closing a preview preserve your selection. Use `F2` to change just the case of a name.

**Editing safeguards since 3.4.1**　Dragging out, deleting and renaming entries match paths by case. Before replacing the archive, panZip checks its full entry list and the sizes and available CRCs of untouched entries. If an older version dropped files during an edit, copy the `.bak` file beside the archive, remove the `.bak` extension from the copy and check its contents.

The compatibility engine handles long lists of paths when packing, extracting or deleting files. Comparing large archives also takes less time and memory.

**Protections introduced in 3.4.0**　For a name like `invoice.pdf.exe`, panZip highlights `.exe` and asks you to confirm before extraction. Windows decoder processes share a memory budget. panZip checks free disk space during extraction and restricts access to temporary copies used for editing and drag-out.

Files extracted to NTFS inherit the archive’s Mark of the Web, including any download URL stored in `Zone.Identifier`. This also applies to Explorer commands, split archives, resumed ZIP extraction and repaired ZIPs. FAT32 and exFAT cannot store the stream.

</details>

**Upgrading with the installer**

Close all panZip windows, install into the same folder, then launch panZip once from the Start menu to refresh an enabled Explorer menu. If Open With still points to another copy of panZip, use **工具 → 文件关联** to change it.

Installers from 3.3.3 onward check the registered version and the installed executable before writing files. You can reinstall the same version. Older installers lack downgrade protection. For the portable edition, close panZip and replace the copy of `panZip.exe` you use with [version 3.5.4](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip.exe).

<a id="quick-start"></a>

## Open ZIP, RAR and 7Z files

Launch panZip from the Start menu or run the portable [panZip.exe](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip.exe), then drop an archive into the window. Press `Ctrl + F` to find a file or `F4` to preview an image or text.

To extract a few files, drag them to a folder in File Explorer and release the mouse. Press `Esc` while dragging to cancel. After you release the mouse, you can still cancel in panZip while it prepares temporary copies. Large files need extra disk space for those copies.

For large ZIP, 7Z and RAR archives, scroll and search the first entries while the rest load. Once the full list is ready, search results update automatically and you can preview or extract files.

<details>
<summary>Where will smart extraction put my files?</summary>

A single image in `photos.zip` goes straight into the destination. Loose photos go into a new `photos` folder. Repeated outer folders such as `reports/reports/` collapse into one when there are no other files at the outer level. To keep the original layout, choose **解压到同名文件夹** in Explorer.

For output of 2 GiB or more, panZip can suggest a separate drive with enough space. You choose the destination. The main window and common dialogs follow the Windows theme and display scaling.

![Viewing a 7Z archive of spreadsheets in panZip](./assets/panzip-7z.png)

</details>

| Task | What to do |
| --- | --- |
| Open archives by double-clicking | Choose **工具 → 文件关联** and set defaults in Windows |
| Extract everything | Choose **解压到** and check the output location and required space |
| Extract multiple archives | Drop them into the window or use the Explorer context menu |
| Create ZIP, 7Z or TAR.GZ | Press `Ctrl + N`, add files and choose a format |
| Check an archive for damage | Select **检查完整性** or press `F5` |
| Scan for malware | Select **病毒扫描** to scan the archive with Microsoft Defender. **工具 → 扫描后解压** also scans the extracted files |

<a id="batch"></a>

### Batch extraction from Windows Explorer

Run panZip once to enable the menu for your Windows account. Select the archives, press `Shift + F10` and choose **panZip → 解压到同名文件夹**. Each archive goes into its own folder. The progress window closes when the job finishes.

On Windows 11, right-click and choose **Show more options**. Windows 10 shows panZip in the classic menu. File associations stay as they were.

<details>
<summary>Customize the Explorer menu</summary>

Open **工具 → 自定义右键菜单**, uncheck commands you rarely use and move the others up or down. Click **保存** to save.

<p align="center"><img src="./assets/panzip-menu.png" width="510" alt="Reordering and hiding commands in the Explorer menu"></p>

</details>

<a id="extract"></a>

### Extracted to the wrong folder?

Press **`Ctrl + Z`** in the main window and check the archive and destination before confirming. Undo deletes unchanged files from the last recorded extraction. It keeps files you have edited and folders that still contain files.

<details>
<summary>What happens if a file already exists?</summary>

Choose **保留两份** to keep both copies. **替换并备份** saves the original alongside the new file with a `.panZip.bak` suffix. Undo checks that both copies are unchanged before restoring the original.

<p align="center"><img src="./assets/panzip-conflict.png" width="612" alt="Comparing two copies of a spreadsheet before extraction"></p>

Only the most recent eligible extraction on a local fixed drive is recorded. A batch counts each archive separately. Previews, drag-out operations and command-line jobs are excluded. Clearing the record leaves backups intact. [Privacy and cleanup](./PRIVACY.md)

</details>

<a id="search"></a>

## Search across archives

Press **`Ctrl + Shift + F`**, choose a folder and enter part of a filename. Here, one search finds five spreadsheets in a ZIP, a 7Z and a TAR.GZ.

![File search results across three archives using the local index](./assets/panzip-search.png)

If you search the same folder often, enable **保存文件名索引**. The next search only rereads changed or unindexed archives. Windows encrypts the index for your account. Choose **清除索引** to remove it.

<details>
<summary>Search by a phrase inside a text file</summary>

Switch to **文本内容**, type a phrase, then double-click a match to preview it. **提取到** extracts just the selected file.

![Finding delivery dates in CSV files inside archives](./assets/panzip-text-search.png)

Text search covers TXT, log, CSV and common source files up to 2 MiB each. It skips encrypted content, Office documents, PDFs, images and nested archives. The filename index covers only the last folder, is limited to 32 MiB and excludes file contents, encrypted archives and split volumes.

</details>

<a id="resume"></a>

## Resume an interrupted ZIP extraction

When extracting an entire supported ZIP from the main window or Explorer, panZip saves progress if the archive or its contents total at least 2 GiB. **Repeat the same action with the original archive and destination.** Verified files are skipped. For a partially written large file, panZip decodes and compares the existing data, then writes from the first mismatched or missing block.

<details>
<summary>Small archives, batch jobs and partial files</summary>

Press `Ctrl + J` and leave **ZIP 断点续解** checked. Add the archive again, choose the original destination and click **开始**. A failed job does not stop the queue. Click **重试失败项** to retry failed archives.

![Batch extraction queue containing ZIP, 7Z and TAR.GZ files](./assets/panzip-tasks.png)

Resume works with ordinary unencrypted ZIPs. The `.panZip-*.partial` folder is removed on success. Selected-file extraction, scan-before-extract and compatibility mode do not save progress. You can pause a native 7Z job, but closing the app discards its progress.

</details>

<a id="pack"></a>

## Create an archive

Drop files into the new archive dialog to combine them. Check **分别压缩** for a separate archive per file. For a `.tar.gz` file, you can also right-click a folder and choose **panZip → 压缩为 TAR.GZ**.

<details>
<summary>Compression levels, encryption and split archives</summary>

<p align="center"><img src="./assets/panzip-pack.png" width="650" alt="Choosing the format and compression level for three spreadsheets"></p>

- Choose **采用推荐** to try suggested settings. You can save your preferred format and compression level.
- For ZIP or 7Z, expand **密码与分卷** to set a password or volume size. ZIP supports AES-256. 7Z can also encrypt filenames.
- In an unencrypted ZIP, ZIPX or 7Z, press `F2` to rename files or `Ctrl + Enter` to edit UTF-8 text. The app backs up the original archive before writing changes.

</details>

<a id="benchmark"></a>

## Benchmarks

### Browsing and extracting large archives in panZip 3.3.0

With the main window open, the first screen of a ZIP with 200,000 entries was readable in **10.5 ms**, down from 103 ms. These are medians from six runs per version.

Extractions of at least 2 GiB each in separate windows take turns writing to the same local drive. Jobs targeting different drives can run together. panZip briefly slows writes when SSD reads repeatedly take longer than usual.

[Same-drive, separate-drive and 20 GiB ZIP results](./benchmarks/README.md#scheduling)

### ZIP and 7Z results for panZip 3.1.0

The same 256 files took **163 ms** to extract in 3.1.0, down from 431 ms in 3.0.1, when the 7Z archive used 16 independent groups. These are medians over six runs. Files in a single solid group still decode in order.

[![Time to compress and extract files with panZip 3.1.0, Bandizip, 7-Zip and WinRAR](./assets/benchmark-en.svg)](./benchmarks/README.md)

The chart uses each tool’s first timed run on the same PC and samples. [All four 20.15 GiB ZIP64 runs, disk latency and raw results](./benchmarks/README.md)

## Archive support

| Action | Common formats |
| --- | --- |
| Create and extract | ZIP, 7Z, ZIPX, TAR, TAR.GZ, TAR.BZ2, TAR.XZ, TGZ, TBZ2, TXZ, GZ, BZ2, XZ, LZH, ISO, self-extracting EXE |
| Open and extract | RAR, RAR5, CAB, WIM, DMG, ZST, ASAR, BR, LZ4, UU, UUE, XXE and others |

**RAR extraction** supports passwords and split volumes. Keep the parts together. You can also start from `.part2.rar` or `.r00`. Choose **工具 → 使用密码打开** to preview encrypted files.

<details>
<summary>How many threads can panZip use for ZIP, RAR5 and 7Z?</summary>

- **ZIP and ZIP64** can extract independent entries in parallel with up to 64 decoding threads. A single large entry streams in blocks. The writer uses ZIP64 when the entry count, sizes or offsets exceed classic ZIP limits.
- **Large ZIPs** use up to four decoders and one writer in automatic mode once the archive or its contents reach 2 GiB. Write speed adjusts to available memory and drive activity.
- **RAR5** can extract up to four independently compressed files at once from an unencrypted, single-volume archive. Solid archives decode in order.
- **7Z** has a native reader and writer for ordinary archives. panZip can extract up to four independent LZMA or LZMA2 groups at once. Files in the same solid group still decode in order.
- **Parallel RAR5 and 7Z extraction** starts at 4 MiB of uncompressed data. For output of 2 GiB or more, parallel decoding requires fast random access on both drives. The thread count also depends on file or group sizes and available memory.
- **TAR and GZIP** stream directly. TAR.GZ, TAR.XZ and TAR.BZ2 operations avoid a full temporary TAR file.

Encryption, split archives, some codecs and editing operations use bundled compatibility components. The app cleans them up on normal exit. No separate 7-Zip or Java installation is required. [User guide in Chinese](./使用说明.txt) · [Test report](./功能对照与实测.txt)

</details>

## Extraction questions

<details>
<summary>Which part of a split archive should I open?</summary>

Keep all parts in one folder under their original names. Open a part such as `photos.7z.002`, `photos.zip.002` or `photos.part2.rar`. panZip locates the first part and reports missing numbers. If the sequence looks complete, check that the last part finished downloading.

</details>

<details>
<summary>How do I fix garbled ZIP filenames?</summary>

panZip checks each filename separately, so a ZIP can contain both GBK and UTF-8 names. If a name still looks wrong, open **工具 → 文件名编码** and try GBK or UTF-8 for Chinese names and Shift-JIS for Japanese names. Check the names in the file list before extracting.

</details>

<details>
<summary>Will 64 threads speed up extraction?</summary>

The ZIP extractor can process multiple files in parallel. It cannot split a single large file across workers. The ZIP thread limit does not affect RAR or 7Z decoding. [Compare extraction times](#benchmark)

</details>

<details>
<summary>What if a ZIP file fails to extract?</summary>

Press `F5` to check the archive. Try **工具 → 兼容模式解压** for compatibility issues. If the ZIP is damaged, download it again if possible. Otherwise, **工具 → 修复 ZIP** can save recoverable files to a new archive. It requires readable file headers and a CRC for each unencrypted Store or Deflate entry. It skips files that fail verification and cannot reconstruct missing data.

</details>

## Downloads and updates

<details>
<summary>Why does Windows show an unknown publisher?</summary>

The installer and portable EXE have no Authenticode signature. Run the command for your download in PowerShell and compare its SHA-256 with the matching file on the [Windows release page](https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.4). If the values differ, do not run the file.

```powershell
Get-FileHash ./panZip-3.5.4-x64-Setup.exe -Algorithm SHA256
Get-FileHash ./panZip.exe -Algorithm SHA256
```

</details>

<details>
<summary>How do I manage automatic updates?</summary>

By default, panZip checks GitHub when you open the main window and every 30 minutes after that. Starting with 3.0.1, the prompt shows what changed and how big the download is. Choose **下载更新** to start the download.

Starting with 3.1.1, the status bar shows download speed alongside progress and the estimated time left. panZip starts timing when data arrives, so the estimate excludes connection time.

Once you see **已验证**, close all panZip windows. If the file is in use, close the program using it and click **Retry**. The next time you open the same EXE, the status bar shows the new version and one highlight. To read the full summary offline, open **工具 → 关于 panZip**.

**暂不更新** skips reminders for that version. To reconsider, use **工具 → 检查更新**. Turn scheduled checks off under **工具 → 自动检查更新**. Explorer compression and extraction jobs and command-line tasks skip these checks.

Starting with 3.3.2, a manual check shows the installed version and the update channel version when no update is available.

After an in-app update, the success message takes priority. If Open With still points to another copy, panZip reminds you on your next normal launch.

The updater checks a signed manifest, version, size and SHA-256 before installing. The app uses the current Windows account's proxy settings.

</details>

<details>
<summary>Can I upgrade directly from an older version?</summary>

Yes. Select **工具 → 检查更新**. Once the update is ready, close all panZip windows and reopen the same copy. You can also run the [new installer](#windows-setup) over your existing installation.

- **3.0.1 and later** show the changes and download size before you decide.
- **2.4.2 through 3.0.0** ask before downloading. These versions cannot show release notes in the prompt.
- **1.6.0 through 2.4.1** download in the background if automatic updates are on and install when you exit.
- **1.5 and earlier** require a [manual download](https://github.com/javahbp-cpu/panZip/releases/download/v3.5.4/panZip.exe). Close the old app and open the new file.

</details>

<details>
<summary>How do I diagnose a missing Explorer menu?</summary>

If the menu is missing or a command fails, open **工具 → 右键菜单诊断**. Choose **开始复现**, select one local ZIP in Explorer and press `Shift + F10`. Leave the menu open for a second. Expand panZip if it appears, then choose **结束复现**. The report separates Explorer calls, detection of the classic menu entry and the result of launching a command. **导入火绒日志** accepts common CSV, TSV and field-based text exports up to 8 MiB. Choose **复制报告** to copy the local report. No logs are uploaded.

Use **菜单设置** to make changes. If files are missing, choose **修复**. If Shift + F10 still shows no panZip entry, choose **切换兼容菜单** for a fixed menu that works with one file or folder at a time. Switch back for multiple selections and custom commands. If you remove the menu, it stays off across updates.

</details>

<details>
<summary>Which versions of Windows are supported?</summary>

3.5.4 passes static import checks for Windows 7 SP1 x64. It has not been tested on actual legacy systems. Decoders on Windows 7 SP1, 8 and 8.1 run with your user permissions. Only open trusted archives there. Older systems need TLS 1.2 for updates. Creating ISO files requires a system `tar.exe` with ISO 9660 support.

</details>

<details>
<summary>Command line</summary>

```powershell
./panZip.exe --pack "reports.zip" "reports"
./panZip.exe --threads=8 --test "reports.zip"
./panZip.exe --extract "photos.7z" "output"
./panZip.exe --resume "reports.zip" "output"
./panZip.exe --compare "old.zip" "new.7z"
./panZip.exe --delta "old.zip" "new.7z" "changes"
./panZip.exe --repair "damaged.zip" "recovered"
```

`--compare` reports changes in UTF-8. `--delta` extracts added and modified files only. Run the same `--resume` command again to resume a supported ZIP. Wait for the process to finish and check for exit code 0. Use the desktop app for encrypted archives.

</details>

<a id="linux"></a>

## Linux desktop preview 1.5.1

Use `uname -m` to choose a build. DEB and RPM packages include DDE and Peony 3 integration. For a local copy, unpack the tarball and run `./panzip` in its panZip folder. All three packages require Qt 5 Widgets, libarchive and a compatible libzip.

| CPU | DEB | RPM | Portable |
| --- | --- | --- | --- |
| Intel / AMD x86_64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-amd64.tar.gz) |
| ARM64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-arm64.tar.gz) |
| LoongArch64 (new ABI) | [DEB](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.tar.gz) |

This preview handles ZIP, 7Z, TAR and TAR.GZ, including parallel ZIP extraction and AES-256 ZIP creation. It uses libarchive for 7Z and has no automatic updater. [Library versions and Linux build instructions in Chinese](./linux/README.md)

## Build and test

### Windows decoder sandbox

3.5.4 includes libdeflate 1.27. Only Windows 7 SP1, 8 and 8.1 use compatibility mode without sandbox protection. The window title shows the warning and the app asks before decoding for the first time in each session. Command-line tasks warn on standard error.

On Windows 10 and 11, extraction, testing, resume, ZIP recovery and the decoding stages of previews and content searches run in [less privileged AppContainers (LPAC)](https://learn.microsoft.com/en-us/windows/win32/secauthz/implementing-an-appcontainer). Each task uses a separate identity without network, general registry read or document library capabilities. The parent verifies the token and applies process and memory limits before the decoder starts. If isolation is unavailable, the task stops with an error.

- Native decoders request handles by volume and entry number. The parent supplies read-only inputs and selected staging files, then handles naming, overwrite decisions and Mark of the Web.
- The 7-Zip compatibility engine needs paths. The parent copies the required components and archive volumes to a temporary volume that supports Windows ACLs. Allow extra space for temporary output. After the engine exits, the parent checks the selection and copies regular files back.
- The window, some directory parsers, archive creation and publication run as the current user. Check the source before opening extracted programs or documents.

<details>
<summary>Build and test the Windows executable</summary>

From the repository root on Windows 10 or 11 x64, run PowerShell 7 with the system `tar.exe` available. The preparation script downloads and verifies LLVM-MinGW, 7-Zip and the C libraries. Python 3.9 or later is required for the tests.

The [build script](./src/build_7zip.ps1) excludes the restricted RAR decoder sources and builds `7z.dll` with `DISABLE_RAR=1`. It applies a [code page adapter](./src/decode_codepage.hpp) so the sandbox uses the host ANSI and OEM encodings for legacy formats. Packaging verifies the rebuilt DLL against its pinned SHA-256.

```powershell
./src/prepare.ps1
pwsh -File ./src/build.ps1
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

`test_stability.py` checks the live decoder token, sandbox startup failure and interrupted extraction. `test_tasks.ps1` checks isolation against a test file, temporary registry key and local loopback listener.

To build the installer after building `panZip.exe`, pass the [NSIS 3.13](https://nsis.sourceforge.io/Download) compiler to the packaging script:

```powershell
./installer/build.ps1 -MakeNsis 'C:\path\to\makensis.exe'
```

The setup EXE is written to `build/installer/`. A dedicated Windows test account with no prior installation can run `./installer/ci.ps1` to test a clean install, upgrade, reinstall, downgrade protection, locked files, Mark of the Web and removal. The upgrade test simulates a 3.4.5 installation locally using a versioned executable and an uninstall entry. It requires no old installer.

</details>

<details>
<summary>Build the standalone RAR decoder</summary>

panZip for Windows reads common RAR archives from 1.x through RAR5 with panZip's own decoder. It supports encrypted files, encrypted filenames in RAR 3.x and later, solid archives and volumes named `.part2.rar` or `.r00`. Enter the password when extracting, or choose **工具 → 使用密码打开** before previewing files. The bundled 7-Zip engine has its RAR module disabled.

The standalone C++17 example checks unencrypted, single-volume archives using only the standard library. It verifies file sizes and checksums without writing files. Exit codes are 0 for success, 2 for an unsupported feature and 3 for a read or verification failure.

```sh
c++ -std=c++17 -O2 src/test_rar.cpp -o test-rar
./test-rar --self-test
./test-rar sample.rar
```

RAR5 supports BLAKE2sp checksums. The decoder accepts dictionaries up to 64 GiB and allocates memory on demand. A full stream test uses a back-reference of 128 MiB plus one byte. A separate test checks the 64 GiB boundary using preloaded dictionary pages.

Tests cover encrypted RAR 1.4, 1.5 and 2.02 files, early split archives, audio compression and PPMd model restarts. Legacy passwords use the system OEM code page. Custom RAR VM filters can be chained and can change the output length. Extraction stops if a filter exceeds its instruction or memory limit.

</details>

<details>
<summary>Build the C++17 7Z decoder separately</summary>

The 7Z reader in [seven.hpp](./src/seven.hpp) and [seven_lz.hpp](./src/seven_lz.hpp) uses only the C++17 standard library. The standalone test prints entry sizes and CRCs without writing the extracted files.

```sh
c++ -std=c++17 -O2 src/test_seven.cpp -o test-seven
./test-seven sample.7z
```

Use a seekable binary stream with `inspect` and a callback with `extract`. The default dictionary limit is 128 MiB. Metadata, filters and buffers use additional memory.

</details>

## Release information

[Code signing policy](./CODE_SIGNING.md) · [Privacy and removal](./PRIVACY.md) · [Windows builds](https://github.com/javahbp-cpu/panZip/actions/workflows/windows.yml)

## License

panZip's own code is licensed under the [GNU General Public License, version 3 only](./LICENSE) (`GPL-3.0-only`). You may use and modify it, including for commercial purposes. When distributing original or modified versions, keep the license and copyright notices and provide corresponding source as required by GPLv3. You do not need to publish changes you make solely for your own use.

Third-party components retain their own license terms. The 7-Zip components bundled with panZip for Windows use LGPL and BSD licenses.

## Third-party components

[7-Zip 26.06](https://github.com/ip7z/7zip) · [libdeflate 1.27](https://github.com/ebiggers/libdeflate/releases/tag/v1.27) · [Brotli 1.2.1](https://github.com/google/brotli/releases/tag/v1.2.1) · [LZ4 1.12.0](https://github.com/lz4/lz4) · [yyjson 0.13.0](https://github.com/ibireme/yyjson)

See **工具 → 第三方许可** for license notices. [Matching 7-Zip source archive](https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz).
