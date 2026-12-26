<p align="right">
  <a href="./README.md">简体中文</a> · English
</p>

<h1 align="center">
  <img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/sail.png" width="40" height="40" align="absmiddle" alt="">
  panZip · Portable file archiver for Windows
</h1>

<p align="center">
  Batch extract ZIP, RAR and 7Z files, search inside archives or resume a ZIP extraction.<br>
  Free to use. Run the EXE without installing anything or asking for admin rights.
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest"><img src="https://img.shields.io/github/v/release/javahbp-cpu/panZip" alt="Latest release"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases"><img src="https://img.shields.io/github/downloads/javahbp-cpu/panZip/panZip.exe?displayAssetName=false&amp;label=EXE%20downloads" alt="Downloads of panZip.exe across releases, including updates"></a>
  <a href="https://github.com/javahbp-cpu/panZip/stargazers"><img src="https://img.shields.io/github/stars/javahbp-cpu/panZip?style=flat" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip.exe"><img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/download-en.svg" width="224" height="50" alt="Download panZip.exe for Windows x64"></a><br>
  Windows x64 · 6.6 MiB · Chinese UI · <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v2.5.5">SHA-256</a>
</p>

<p align="center">
  <a href="#quick-start">Quick start</a> &nbsp;·&nbsp;
  <a href="#batch">Batch extraction</a> &nbsp;·&nbsp;
  <a href="#resume">Resume</a> &nbsp;·&nbsp;
  <a href="#search">Search</a> &nbsp;·&nbsp;
  <a href="#benchmark">Benchmarks</a> &nbsp;·&nbsp;
  <a href="#linux">Linux</a> &nbsp;·&nbsp;
  <a href="https://github.com/javahbp-cpu/panZip/issues">Issues</a>
</p>

## See where files will go

Click **解压到** to see the expected output name, file count and size in the folder picker. Smart extraction turns `docs/docs/list.csv` into `docs/list.csv` if the outer folder contains nothing else.

If a file already exists, compare the sizes and timestamps. Choose **保留两份** to keep both, **跳过** to skip or **替换文件** to replace the file.

<p align="center"><img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/panzip-conflict.png" width="625" alt="Comparing the existing file and the archived copy"></p>

Folders are never merged. Batch extraction, the task queue and the CLI keep both copies automatically.

## One archive or one per file?

Drag files into the window to create a single archive. Select **分别压缩** to create one per item, using each original name.

<p align="center"><img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/panzip-pack.png" width="663" alt="Choosing an archive format and compression level for three spreadsheets"></p>

- Choose a format and compression level, or click **采用推荐** to apply the suggestion. panZip can remember both settings.
- Expand **密码与分卷** to encrypt a ZIP or 7Z archive or set the volume size in MiB. Each set of volumes goes into its own folder.

<details>
<summary>Customize the Explorer menu</summary>

Open **工具 → 自定义右键菜单**. Uncheck commands you rarely use, move the others up or down and click **保存**.

<p align="center"><img src="https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/panzip-menu.png" width="523" alt="Explorer command visibility and order"></p>

</details>

<a id="resume"></a>

## Resume an interrupted ZIP extraction

When a supported ZIP or its contents reach 2 GiB, panZip saves progress automatically for full extractions from the main window or Explorer. Repeat the same command with the same archive and destination to resume. panZip skips completed files after checking their size and CRC.

For smaller ZIPs, press **Ctrl + J** to open the task window. Add a ZIP, leave **ZIP 断点续解** checked and click **开始** (Start). If panZip closes, add the same ZIP again, choose the same destination and click Start.

You can queue several archives. If one fails, panZip moves on to the next. Double-click a task for details and click **重试失败项** to retry only failed entries.

<details>
<summary>Which archives support resume? Where is progress stored?</summary>

- The parallel ZIP engine supports unencrypted Store and Deflate entries up to 256 MiB each, both compressed and uncompressed. Incomplete files restart from the beginning.
- The destination folder holds a `.panZip-*.partial` directory until extraction succeeds. Keep other files out of it. To discard progress, stop the task and delete its partial directory.
- You can pause the built-in 7Z decoder during a session. After exit, 7Z starts over. Compatibility mode cannot pause. Extracting a selection, scanning before extraction and compatibility mode do not save progress.

</details>

<a id="search"></a>

## Search inside ZIP, RAR and 7Z archives

Press **Ctrl + Shift + F**, choose a folder, enter part of a filename or an extension such as `.xlsx`, and click **搜索**.

Switch **文件名** to **文本内容** to search inside plain text files such as CSVs, logs and source code. Each file can be up to 2 MiB. Encrypted contents, Office documents, PDFs and images are skipped.

![Text search in CSV and TXT files across ZIP and 7Z archives](https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.3.1/assets/panzip-text-search.png)

Double-click to preview an image or text file. **提取到** extracts the selected file with its directory structure. **打开原包** opens the source archive and selects the matching entry.

<details>
<summary>Which files does search cover?</summary>

The Windows app searches filenames in ZIP, 7Z, RAR, ZIPX, TAR, JAR and APK files, including subfolders by default. It skips archives with encrypted or unreadable directories. It skips nested archives. You can stop and keep the results so far. Results are capped at 10,000 entries and may stop earlier for long paths.

</details>

<a id="benchmark"></a>

## Benchmarks

The chart compares creation and extraction times for panZip 2.4.3 and three other tools on the same PC.

[![Archive creation and extraction times for panZip 2.4.3, Bandizip, 7-Zip and WinRAR](https://cdn.jsdelivr.net/gh/javahbp-cpu/panZip@v2.4.3/assets/benchmark-en.svg)](https://github.com/javahbp-cpu/panZip/blob/v2.4.3/benchmarks/README.md)

One timed run per tool on the same PC and samples. Other tools use earlier results. [Test setup and raw data](https://github.com/javahbp-cpu/panZip/blob/v2.4.3/benchmarks/README.md)

<a id="quick-start"></a>

## How to open RAR, 7Z and ZIP files

On Windows 7 SP1, 10 or 11 (x64), download [panZip.exe](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip.exe) and run it from a folder you can write to. Drag an archive into the window or press `Ctrl + O` to open it. The Simplified Chinese interface follows your Windows light or dark theme and adjusts to the display scale of each monitor.

| Task | How |
| --- | --- |
| Open archives with a double-click | Choose **工具 → 文件关联**, then set panZip as the default for ZIP, RAR or 7Z in Windows Settings. |
| Extract a few files | Search with `Ctrl + F`, preview images or text with `F4` and drag files into Explorer. |
| Extract everything | Click **解压到** and choose a folder. This extracts the whole archive even when the list is filtered. |
| Choose a drive for a large extraction | If the files total at least 2 GiB, click **解压到**. The folder picker offers a shortcut to a separate drive if one has enough space. You choose where to save the files. |
| Extract several archives | Drag them in together and pick a destination. panZip sorts the files automatically. |
| Create a ZIP or 7Z archive | Click **新建**, add files or folders and choose the format. Use **加密压缩** to set a password. |
| Create a `.tar.gz` archive | Right-click a folder and choose **panZip → 压缩为 TAR.GZ**. |

<a id="batch"></a>

### How to extract multiple archives in Windows File Explorer

Run panZip once. Select the archives in Explorer, press `Shift + F10` and choose **panZip → 解压到同名文件夹**. Each archive gets its own folder.

On Windows 11, you can also right-click and choose **Show more options**. On Windows 10, look for panZip directly in the context menu. The menu applies only to your Windows account and leaves file associations unchanged.

When you compress or extract files from the Explorer menu, panZip shows a progress window only for longer tasks. It closes when the job finishes. Choose **打开压缩包** to browse an archive.

[Code signing policy](./CODE_SIGNING.md) · [Privacy and removal](./PRIVACY.md) · [Windows builds](https://github.com/javahbp-cpu/panZip/actions/workflows/windows.yml)

## Archive support

- Create ZIP, 7Z, ZIPX, TAR, TAR.GZ, TAR.BZ2, TAR.XZ, TGZ, TBZ2 and TXZ archives. Read RAR and RAR5, CAB, WIM, DMG, Zstandard, LZ4 and more. ISO creation depends on a compatible system `tar.exe`.
- Encrypt ZIP files with AES-256, hide file names in encrypted 7Z archives, split large archives into volumes or recover intact entries from damaged ZIP files.
- Rename entries with `F2` or edit UTF-8 text with `Ctrl + Enter` in unencrypted ZIP, ZIPX and 7Z archives. panZip keeps a backup before writing changes.

Windows 2.5.5 opens encrypted and split RAR archives directly. Keep the parts together and open any volume. Choose **工具 → 使用密码打开** to preview encrypted files.

Parallel ZIP extraction supports up to 64 workers for archives with multiple files. The ZIP worker limit does not apply to 7Z.

<details>
<summary>How ZIP and 7Z extraction work</summary>

panZip reads standard ZIP directories directly. It handles single-volume ZIP64 offsets and NTFS timestamps. Other ZIP64 layouts, unrecognized extra fields and some filename encodings use the bundled engine. For ZIP files that use Store or Deflate, panZip can extract independent entries in parallel and check their CRCs. Automatic extraction uses up to 12 workers when every entry fits within 1 MiB both before and after compression. You can set a limit of up to 64 decoding threads under **工具 → ZIP 解压线程**. A single large file cannot be split across workers. Encrypted ZIPs, entries over 256 MiB and some other methods use the bundled engine.

When a ZIP or its selected contents reach 2 GiB, automatic mode uses up to four decoding threads and one writer. panZip limits queued data based on available memory and slows down writes when the drive is busy.

The status bar reads **panZip 7Z 解码** when the built-in C++17 decoder handles a 7Z archive. It supports Copy, LZMA, LZMA2, solid blocks, compressed headers and a number of filters, including Delta, BCJ, BCJ2, ARM, Thumb and ARM64. Extracting one file near the end of a solid block can require decoding the preceding data. For 7Z blocks of 4 MiB or more, a second thread can check file CRCs and write output while decoding continues. The ZIP worker setting does not apply to 7Z.

Encrypted or split 7Z archives, PPMd, unsupported methods and archives over the decoder's resource limits use the bundled 7-Zip engine. Creating or editing 7Z files also uses that engine. panZip unpacks it to a temporary directory on demand and cleans up on normal exit.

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

The ZIP extractor can process multiple files in parallel. It cannot split a single large file across workers. The ZIP thread limit does not affect 7Z decoding. [Compare extraction times](#benchmark)

</details>

<details>
<summary>What if a ZIP file fails to extract?</summary>

Press `F5` to check the archive. Try **工具 → 兼容模式解压** for compatibility issues. If the ZIP is damaged, download it again if possible. Otherwise, **工具 → 修复 ZIP** can save entries that pass verification to a new archive.

</details>

## Downloads and updates

<details>
<summary>Why does Windows show an unknown publisher?</summary>

Windows may show an unknown publisher warning because the EXE has no Authenticode signature. Before running it, compare the result of the following command with the [release checksum](https://github.com/javahbp-cpu/panZip/releases/tag/v2.5.5).

```powershell
Get-FileHash ./panZip.exe -Algorithm SHA256
```

</details>

<details>
<summary>How do I manage automatic updates?</summary>

The app checks GitHub on startup and every 30 minutes. Choose **下载更新** to download the new version. The status bar shows download progress and an estimated time remaining. Once it shows **已验证**, close all panZip windows. The next time you launch the updated EXE, panZip confirms the new version. If the file is in use, close the program using it and click **Retry**.

**暂不更新** skips reminders for that version. To reconsider, use **工具 → 检查更新**. Turn scheduled checks off under **工具 → 自动检查更新**. Explorer compression and extraction jobs and command-line tasks skip these checks.

If the menu is missing or a command fails, open **工具 → 右键菜单诊断**. Choose **开始复现**, select one local ZIP in Explorer and press `Shift + F10`. Leave the menu open for a second. Expand panZip if it appears, then choose **结束复现**. The report separates Explorer calls, detection of the classic menu entry and the result of launching a command. **导入火绒日志** accepts common CSV, TSV and field-based text exports up to 8 MiB. Choose **复制报告** to copy the local report. No logs are uploaded.

Use **菜单设置** to make changes. If files are missing, choose **修复**. If Shift + F10 still shows no panZip entry, choose **切换兼容菜单** for a fixed menu that works with one file or folder at a time. Switch back for multiple selections and custom commands. Removing the menu keeps it off across updates since 2.4.1.

panZip uses the current Windows user’s manual proxy and bypass list. If an older version times out, download the new EXE once.

</details>

<details>
<summary>Command line</summary>

```powershell
./panZip.exe --pack "reports.zip" "reports"
./panZip.exe --threads=8 --test "reports.zip"
./panZip.exe --extract "photos.7z" "output"
./panZip.exe --resume "reports.zip" "output"
./panZip.exe --repair "damaged.zip" "recovered"
```

Run the same `--resume` command again to resume a supported ZIP. Wait for the process to finish and check for exit code 0. Use the desktop app for encrypted archives.

</details>

<a id="linux"></a>

## Linux desktop preview 1.5.1

Use `uname -m` to choose a build. DEB and RPM packages include DDE and Peony 3 integration. For a local copy, unpack the tarball and run `./panzip` in its panZip folder. All three packages require Qt 5 Widgets, libarchive and a compatible libzip.

| CPU | DEB | RPM | Portable |
| --- | --- | --- | --- |
| Intel / AMD x86_64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-amd64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-amd64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-amd64.tar.gz) |
| ARM64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-arm64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-arm64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-arm64.tar.gz) |
| LoongArch64 (new ABI) | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-loong64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-loong64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v2.5.5/panZip-1.5.1-linux-loong64.tar.gz) |

This preview handles ZIP, 7Z, TAR and TAR.GZ, including parallel ZIP extraction and AES-256 ZIP creation. It uses libarchive for 7Z and has no automatic updater. [Library versions and Linux build instructions in Chinese](./linux/README.md)

## Build and test

<details>
<summary>Build and test the Windows executable</summary>

From the repository root on Windows 10 or 11 x64, run PowerShell 7 with the system `tar.exe` available. The preparation script downloads and verifies LLVM-MinGW, 7-Zip and the C libraries. Python 3.9 or later is required for the tests.

The [build script](./src/build_7zip.ps1) excludes the restricted RAR decoder sources and builds `7z.dll` with `DISABLE_RAR=1`. Packaging checks the DLL's SHA-256 and rejects the stock DLL.

```powershell
./src/prepare.ps1
pwsh -File ./src/build.ps1
python src/test_win7.py
python src/prepare_samples.py
python src/test_portable.py
python src/test_resume.py
./src/test_tasks.ps1
python src/test_seven.py
python src/test_rar.py
./src/test_pro.ps1
```

</details>

<details>
<summary>Build the standalone RAR decoder</summary>

Windows 2.5.5 reads common RAR archives from 1.x through RAR5 with panZip's own decoder. It supports encrypted files, encrypted filenames in RAR 3.x and later, solid archives and volumes named `.part2.rar` or `.r00`. Enter the password when extracting, or choose **工具 → 使用密码打开** before previewing files. The bundled 7-Zip engine has its RAR module disabled.

The standalone C++17 example checks unencrypted, single-volume archives using only the standard library. It verifies file sizes and checksums without writing files. Exit codes are 0 for success, 2 for an unsupported feature and 3 for a read or verification failure.

```sh
c++ -std=c++17 -O2 src/test_rar.cpp -o test-rar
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

## License

panZip's own code is licensed under the [GNU General Public License, version 3 only](./LICENSE) (`GPL-3.0-only`). You may use and modify it, including for commercial purposes. When distributing original or modified versions, keep the license and copyright notices and provide corresponding source as required by GPLv3. You do not need to publish changes you make solely for your own use.

Third-party components retain their own license terms. The 7-Zip components bundled with Windows 2.5.5 use LGPL and BSD licenses.

## Third-party components

[7-Zip 26.06](https://github.com/ip7z/7zip) · [libdeflate 1.25](https://github.com/ebiggers/libdeflate) · [Brotli 1.2.0](https://github.com/google/brotli) · [LZ4 1.10.0](https://github.com/lz4/lz4) · [yyjson 0.12.0](https://github.com/ibireme/yyjson)

See **工具 → 第三方许可** for license notices. [Matching 7-Zip source archive](https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz).
