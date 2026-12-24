<h1 align="center">
  <img src="./assets/sail.png" width="42" height="42" align="absmiddle" alt="">
  panZip
</h1>

<p align="center">
  <a href="./README.md">简体中文</a> · English
</p>

<p align="center">
  A portable file archiver for Windows x64. Open ZIP, 7Z and RAR files, preview their contents and drag out just the files you need.<br>One EXE. No installer, admin rights or separate runtime required.
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest"><img src="https://img.shields.io/github/v/release/javahbp-cpu/panZip" alt="Latest release"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases"><img src="https://img.shields.io/github/downloads/javahbp-cpu/panZip/total" alt="Downloads of all release assets"></a>
  <a href="https://github.com/javahbp-cpu/panZip/stargazers"><img src="https://img.shields.io/github/stars/javahbp-cpu/panZip?style=flat" alt="GitHub Stars"></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip.exe"><img src="./assets/download-en.svg" width="224" height="50" alt="Download panZip.exe"></a>
</p>

<p align="center">
  Windows x64 · <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v1.8.2">v1.8.2 release notes and SHA-256</a>
  &nbsp; · &nbsp; <a href="#linux">Linux preview</a>
  &nbsp; · &nbsp; <a href="#benchmark">Benchmarks</a>
</p>

![panZip 1.7.1 browsing a 7z archive of its own source files on Windows 11](./assets/panzip-7z.png)

## Getting started

Download [panZip.exe](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip.exe) and save it in a folder you can write to. You only need that one file. The current interface is in Simplified Chinese.

Drag an archive into the window. Press `Ctrl + F` to find a file, `F4` to preview text or an image, or `F5` to test the archive. Drag selected files into Explorer to extract them. The **解压到** button extracts the entire archive, even if you have filtered the list.

To add the Explorer submenu, open **工具 → 资源管理器右键菜单** and confirm. On Windows 11, choose **Show more options** or press `Shift + F10`. The menu is optional, applies to the current user and leaves file associations alone. Use the same setting to upgrade an older menu or remove it.

## Archive support

- Create ZIP, 7Z, ZIPX, TAR, TGZ, TBZ2 and TXZ archives. Read RAR and RAR5, CAB, WIM, DMG, Zstandard, LZ4 and more. ISO creation depends on a compatible system `tar.exe`.
- Encrypt ZIP files with AES-256, hide file names in encrypted 7Z archives, split large archives into volumes or recover intact entries from damaged ZIP files.
- Rename entries with `F2` or edit UTF-8 text with `Ctrl + Enter` in unencrypted ZIP, ZIPX and 7Z archives. panZip keeps a backup before writing changes.

### ZIP and 7Z use different decoders

Version 1.8 reads standard ZIP directories directly. It handles single-volume ZIP64 offsets and NTFS timestamps. Other ZIP64 layouts, unrecognized extra fields and some filename encodings use the bundled engine. For ZIP files that use Store or Deflate, panZip can extract independent entries in parallel and check their CRCs. Automatic extraction uses up to 12 workers when every entry fits within 1 MiB both before and after compression. You can set a limit of up to 64 workers under **工具 → ZIP 解压线程**. A single large file cannot be split across workers. Encrypted ZIPs, entries over 256 MiB and some other methods use the bundled engine.

The status bar reads **panZip 7Z 解码** when the built-in C++17 decoder handles a 7Z archive. It supports Copy, LZMA, LZMA2, solid blocks, compressed headers and a number of filters, including Delta, BCJ, BCJ2, ARM, Thumb and ARM64. Extracting one file near the end of a solid block can require decoding the preceding data. For 7Z blocks of 4 MiB or more, a second thread can check file CRCs and write output while decoding continues. The ZIP worker setting does not apply to 7Z.

Encrypted or split 7Z archives, PPMd, unsupported methods and archives over the decoder's resource limits use the bundled 7-Zip engine. Creating or editing 7Z files also uses that engine. panZip unpacks it to a temporary directory on demand and cleans up on normal exit.

<a id="benchmark"></a>

## Extraction benchmarks

The two small archives contain the same 256 files totaling 128 MiB. The 20.15 GiB ZIP64 archive contains 10,695 files. Timing stops at process exit without forcing a disk flush.

| Windows x64 | ZIP · 128 MiB | 7Z · 128 MiB | ZIP64 · 20.15 GiB |
| --- | ---: | ---: | ---: |
| panZip 1.8.2 | 0.074 s | 0.407 s | 58.65 s |
| Bandizip 8.03 Beta | 0.114 s | 0.530 s | 140.80 s |
| 7-Zip 26.06 | 0.346 s | 0.410 s | 167.10 s |
| WinRAR 7.30 | 0.324 s | 1.058 s | 202.95 s |

The table compares the first timed run of each competing tool with a separate run of the updated panZip on identical archives. The PC was in normal use. Results can vary with disk activity and cache state. [Test conditions, script and raw timings](./benchmarks/README.md)

## Windows compatibility and updates

Version 1.8.1 uses the current Windows user’s manual proxy and bypass list when checking for updates. If an older version times out, download the new EXE once. Version 1.8.2 uses memory-mapped output for large ZIP entries on fixed drives and prioritizes small files on fast random-access storage.

The x64 build targets Windows 7 SP1, 10 and 11. It was tested on Windows 11. The binaries passed a static import check against Windows 7 APIs. They have not been tested on a Windows 7 machine.

Windows may show an unknown publisher warning because the EXE has no Authenticode signature. Before running it, compare the result of the following command with the [release checksum](https://github.com/javahbp-cpu/panZip/releases/tag/v1.8.2).

```powershell
Get-FileHash ./panZip.exe -Algorithm SHA256
```

Starting with Windows version 1.6, the desktop app checks GitHub on launch and every 30 minutes. It verifies a signed update manifest and the SHA-256 of the download, then replaces the executable after a normal exit. You can turn checks off under **工具 → 自动更新**. The Explorer submenu runs its own copy. Command-line tasks do not check for updates.

### Command line

```powershell
./panZip.exe --pack "reports.zip" "reports"
./panZip.exe --threads=8 --test "reports.zip"
./panZip.exe --extract "photos.7z" "output"
./panZip.exe --repair "damaged.zip" "recovered"
```

Wait for the process to finish and check for exit code 0. Use the desktop app for encrypted archives.

<a id="linux"></a>

## Linux desktop preview 1.5.1

Use `uname -m` to choose a build. DEB and RPM packages include DDE and Peony 3 integration. For a local copy, unpack the tarball and run `./panzip` in its panZip folder. All three packages require Qt 5 Widgets, libarchive and a compatible libzip.

| CPU | DEB | RPM | Portable |
| --- | --- | --- | --- |
| Intel / AMD x86_64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-amd64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-amd64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-amd64.tar.gz) |
| ARM64 | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-arm64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-arm64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-arm64.tar.gz) |
| LoongArch64 (new ABI) | [DEB](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-loong64.deb) | [RPM](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-loong64.rpm) | [tar.gz](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/panZip-1.5.1-linux-loong64.tar.gz) |

This preview handles ZIP, 7Z, TAR and TAR.GZ, including parallel ZIP extraction and AES-256 ZIP creation. It uses libarchive for 7Z and has no automatic updater. Tests ran under WSL and QEMU user mode. Installation and desktop integration on UOS and Kylin hardware remain unverified. [Library versions and Linux build instructions in Chinese](./linux/README.md)

## Build and test

From the repository root on Windows 10 or 11 x64, run PowerShell 7 with the system `tar.exe` available. The preparation script downloads and verifies LLVM-MinGW, 7-Zip and the C libraries. Python 3.9 or later is required for the tests.

```powershell
./src/prepare.ps1
pwsh -File ./src/build.ps1
python src/test_win7.py
python src/prepare_samples.py
python src/test_portable.py
python src/test_seven.py
./src/test_pro.ps1
```

The 7Z reader in [seven.hpp](./src/seven.hpp) and [seven_lz.hpp](./src/seven_lz.hpp) uses only the C++17 standard library. The standalone test prints entry sizes and CRCs without writing the extracted files.

```sh
c++ -std=c++17 -O2 src/test_seven.cpp -o test-seven
./test-seven sample.7z
```

Use a seekable binary stream with `inspect` and a callback with `extract`. The default dictionary limit is 128 MiB. Metadata, filters and buffers use additional memory. The reader has been compiled on Windows and Linux. Android and iOS builds have not been tested.

## Third-party components

[7-Zip 26.06](https://github.com/ip7z/7zip) · [libdeflate 1.25](https://github.com/ebiggers/libdeflate) · [Brotli 1.2.0](https://github.com/google/brotli) · [LZ4 1.10.0](https://github.com/lz4/lz4) · [yyjson 0.12.0](https://github.com/ibireme/yyjson)

See **工具 → 第三方许可** for license notices. [Matching 7-Zip source archive](https://github.com/javahbp-cpu/panZip/releases/download/v1.8.2/7z2606-src.tar.xz).
