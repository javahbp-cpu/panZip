<p align="right">
  <a href="./README.md"><img src="./assets/buttons/zh.svg" width="82" height="32" alt="简体中文"></a><a href="./README.en.md"><img src="./assets/buttons/en-active.svg" width="82" height="32" alt="English (current)"></a>
</p>

<h1 align="center">
  <img src="./assets/sail.png" width="40" height="40" align="absmiddle" alt="">
  panZip · Free ZIP and RAR extractor for Windows
</h1>

<p align="center">
  Extract ZIP, RAR and 7Z files in batches. Undo if you picked the wrong folder.<br>
  Free, open source and ad-free. Run the portable app without admin rights.
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases"><img src="./assets/downloads-en.svg" width="464" alt="GitHub app downloads including updates, Windows portable size and interface languages"></a>
</p>

<p align="center">
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip-3.12.0-x64-Setup.exe"><img src="./assets/buttons/installer-en.svg" width="224" height="50" alt="Download installer"></a>&ensp;
  <a href="https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip.exe"><img src="./assets/buttons/portable-en.svg" width="224" height="50" alt="Download portable"></a><br>
  Windows x64 · <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v3.12.0">v3.12.0</a> · <a href="https://gitee.com/hu_bao_pan/panZip/releases/tag/v3.12.0">Gitee mirror</a>
</p>

<p align="center">
  <a href="#quick-start"><img src="./assets/toolbar/start-en.svg" width="144" height="48" alt="Quick start"></a><a href="#batch"><img src="./assets/toolbar/menu-en.svg" width="144" height="48" alt="Right-click"></a>
  <a href="#resume"><img src="./assets/toolbar/resume-en.svg" width="144" height="48" alt="Resume ZIP"></a><a href="#search"><img src="./assets/toolbar/search-en.svg" width="144" height="48" alt="Find files"></a>
</p>

<p align="center">
  <a href="#search">
    <picture>
      <source media="(prefers-reduced-motion: reduce)" srcset="./assets/panzip-search-en.png">
      <img src="./assets/find-invoice.gif" width="760" alt="Search three archives for invoice, select Invoice 181.csv in the Lisbon folder of February.7z, then choose Extract to.">
    </picture>
  </a><br>
  <em>Find one invoice across three archives and extract just that file.</em>
</p>

<details>
<summary align="center">More downloads and support</summary>

Updated daily. Downloads count Windows and Linux apps across GitHub releases, including updates and repeat downloads. Update manifests, source archives and Gitee downloads are excluded.

<p align="center">
  <a href="#windows-setup"><img src="./assets/toolbar/setup-en.svg" width="140" height="42" alt="Installation"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/tag/v3.12.0"><img src="./assets/toolbar/verify-en.svg" width="140" height="42" alt="Checksums"></a><br>
  <a href="#linux"><img src="./assets/toolbar/linux-en.svg" width="140" height="42" alt="Linux builds"></a>
  <a href="#compare"><img src="./assets/toolbar/compare-en.svg" width="140" height="42" alt="Compare"></a><br>
  <a href="#benchmark"><img src="./assets/toolbar/speed-en.svg" width="140" height="42" alt="Benchmarks"></a>
  <a href="https://github.com/javahbp-cpu/panZip/issues"><img src="./assets/toolbar/feedback-en.svg" width="140" height="42" alt="Feedback"></a>
</p>

</details>

<a id="quick-start"></a>

## <img src="./assets/sections/start.svg" width="26" height="26" align="absmiddle" alt=""> How to unzip files on Windows 10 and 11

Open `panZip.exe` and drag a ZIP, RAR or 7Z file into the window. Choose **Extract**, pick a folder and confirm.

**To extract just a few files**, select them in panZip and press <kbd>Ctrl</kbd> + <kbd>C</kbd>. Paste them into a folder in File Explorer. Extraction starts when you paste, so keep panZip open until the copy finishes.

| Task | Action |
| --- | --- |
| Find a file | Press <kbd>Ctrl</kbd> + <kbd>F</kbd> and type its name |
| Preview images, text or DOCX body text | Press <kbd>Space</kbd> to open or close the preview. Use ← and → to switch files |
| Go back | Use **←** and **→** to move through your history or **Up** to open the parent folder |
| Extract everything | Choose **Extract** and check the destination and space required |
| Extract several archives | Press <kbd>Ctrl</kbd> + <kbd>J</kbd>, add the archives, choose a folder and click **Start** |
| Check for damage | Open the archive and press <kbd>F5</kbd> |
| Scan for malware | Choose **Scan** to scan the archive with Microsoft Defender |

<details>
<summary>Which folders take up the most space? Are there duplicate files?</summary>

Open **Tools → Disk usage** for a breakdown by folder. Choose **All files** to sort individual files by size. Double-click a row to locate it.

<p align="center"><img src="./assets/panzip-space-en.png" width="690" alt="Disk usage by folder in Travel.zip. Europe accounts for 46.8% of the archive."></p>

**Tools → Find duplicate files** groups nonempty files by their SHA-256 digest, even if the names differ. Choose **Extract one per group** to extract the first copy in each group and the remaining unique files. The archive stays intact.

</details>

<details>
<summary>How do I get back to a folder or my search results?</summary>

Click a folder name in the path to jump to it. Click **…** to see hidden folders. To return to your search results, click **←**, press <kbd>Backspace</kbd> in the file list or use your mouse’s back button.

<p align="center"><img src="./assets/panzip-navigation-en.png" width="820" alt="The path bar in Travel.zip shows the route from the archive root to Europe and Lisbon."></p>

</details>

<details>
<summary>How do I extract just the search results?</summary>

Search filters the list. **Extract** still extracts the whole archive. Select the files you want, then right-click and choose **Extract selected** or drag them out.

Drag onto the background of a local File Explorer folder. Wait for the path beside the pointer, then release. Once panZip verifies the folder, it extracts on that drive. The desktop, folder icons and unverified locations still use temporary copies. Press <kbd>Esc</kbd> to cancel.

You can search the first entries while a large archive loads. Once the list is complete, the results refresh and you can preview or extract files.

</details>

<details>
<summary>Where can I find a command?</summary>

Open **Tools → Help** to search the built-in guide. You can also read the [English guide](./src/locale/help/en.txt) or the full manual in [Simplified Chinese](./使用说明.txt) or [Traditional Chinese](./src/locale/help/zh-TW.txt).

panZip uses your Windows display language by default. Choose **Tools → Language** to switch between English, Simplified Chinese, Traditional Chinese, Japanese, Korean, German, French, Spanish, Brazilian Portuguese and Russian. Your archive stays open and file names keep their original encoding.

<p align="center"><img src="./assets/panzip-help-en.png" width="680" alt="English help with instructions for opening archives, navigating folders and previewing files"></p>

</details>

<a id="batch"></a>

## <img src="./assets/sections/menu.svg" width="26" height="26" align="absmiddle" alt=""> Extract multiple archives at once in File Explorer

Open panZip once. Select multiple archives in Explorer, press <kbd>Shift</kbd> + <kbd>F10</kbd> and choose **panZip → Extract to named folder**. Each archive gets its own folder. The progress window closes when extraction finishes.

On Windows 11, right-click and choose **Show more options**. On Windows 10, look for panZip directly in the context menu.

<details>
<summary>Which extraction option should I use for photos.zip?</summary>

| Explorer command | What you get on the desktop |
| --- | --- |
| Extract here | The files and folders go straight onto the desktop |
| Extract to named folder | Everything goes inside a new **photos** folder |
| Smart extract | A single photo goes on the desktop. Several loose photos go into a **photos** folder |

Smart extraction also shortens `photos/photos/group.jpg` to `photos/group.jpg` if the outer folder contains nothing else.

</details>

<details>
<summary>Customize the Explorer menu</summary>

To save a preset, choose **Tools → Customize context menu → Add**. To drop files onto a ZIP icon, set panZip as the default ZIP app and choose **Tools → Explorer context menu → Enable ZIP drop**. panZip asks before adding files and keeps a backup.

Open **Tools → Customize context menu**, uncheck commands you rarely use and move the others up or down. Click **Save**.

<p align="center"><img src="./assets/panzip-menu-en.png" width="510" alt="Choose which panZip commands appear in the File Explorer context menu"></p>

</details>

<details>
<summary>Missing Explorer menu or unresponsive command?</summary>

1. Open **Tools → Menu diagnostics** and click **Start capture**.
2. Select a local ZIP in Explorer, press <kbd>Shift</kbd> + <kbd>F10</kbd> and wait a second. If panZip appears, expand it and try the failing command.
3. Return to panZip and click **Stop capture**. Check whether Explorer showed the menu, called the extension and launched the command.

**Import Huorong log** accepts Huorong CSV, TSV and field-based logs up to 8 MiB. Choose **Copy report** to copy a local report. Logs stay on your PC.

Use **Menu settings** to make changes. If files are missing, choose **Repair**. If Shift + F10 still shows no panZip entry, choose **Use compatibility menu** for a fixed menu that works with one file or folder at a time. Switch back for multiple selections and custom commands. If you remove the menu, it stays off across updates.

</details>

<a id="extract"></a>

### Extracted to the wrong folder?

Press <kbd>Ctrl</kbd> + <kbd>Z</kbd> in the main window and check the archive and destination before confirming. Undo permanently deletes unchanged files from the last recorded extraction. It keeps files you have edited and folders that still contain files.

<details>
<summary>Can I check the destination before extracting?</summary>

Select **Preview folders before extraction** in the destination picker. If a top-level name already exists in a local folder, you can change the destination or keep both. If **Skip the enclosing folder** is available, select it to handle conflicts in bulk. You can keep both, skip, or replace files with backups when safe. Folders stay separate. For files, choose **Extract and compare** to check sizes and dates first.

Choose **Keep both** to keep both copies. **Replace + backup** saves the original alongside the new file with a `.panZip.bak` suffix. Undo checks that both copies are unchanged before restoring the original.

<p align="center"><img src="./assets/panzip-conflict-en.png" width="612" alt="Compare file sizes before keeping both copies of Sales.csv or replacing the original with a backup"></p>

You can undo up to five recent extractions on a local fixed drive, newest first. A batch counts as one extraction. A retry counts separately. Previews, drag-out operations and command-line jobs are excluded. Clearing the record leaves backups intact. [Privacy and cleanup](./PRIVACY.md)

</details>

<details>
<summary>What if the archive contains another archive?</summary>

Choose **Tools → More extraction options → Extract nested archives**. panZip continues while each layer contains just one ZIP, 7Z or RAR. When it finds other files, it extracts that layer together. The original stays intact. Each run is limited to 8 layers and 32 GiB of total output.

</details>

<details>
<summary>Can I enter one password for several archives?</summary>

Select **Use this password for this batch** when prompted. If the next archive needs a different password, panZip asks again. Stopping, finishing or retrying ends the batch.

In **Tools → Password manager**, select a saved password and choose **Link archive** to recognize a local archive after you rename or move it. Unlinked passwords are suggested by name. Confirm before use.

After 30 seconds, panZip tries to clear a copied password if the clipboard is unchanged. On Windows 11, you can turn on Windows Hello to verify your identity before opening the vault in panZip.

</details>

<a id="resume"></a>

## <img src="./assets/sections/resume.svg" width="26" height="26" align="absmiddle" alt=""> Resume an interrupted ZIP extraction

**Use the same ZIP and destination.** If you chose `D:\Photos` last time, choose it again. Leave the original archive in place.

- **Main window or Explorer** — Repeat the original extraction command. When extracting an entire supported, unencrypted ZIP, panZip saves progress if the archive or its contents total at least 2 GiB.
- **Task window** — Press <kbd>Ctrl</kbd> + <kbd>J</kbd>, add the same ZIP, leave **Resume ZIP** checked, select the original destination and click **Start**. This also works for smaller ZIPs.

<details>
<summary>What gets skipped? Can I delete the .partial folder?</summary>

panZip skips complete files that pass verification. For a partially written file, it checks the existing data and writes from the first missing or mismatched block.

The `.panZip-*.partial` folder holds your progress. Keep it until extraction finishes and panZip removes it. To abandon the job, stop it first, then delete its progress folder.

Selected files, scan-before-extract and compatibility mode do not save progress. You can pause a native 7Z job, but it starts over after you exit. A failed archive won't stop a batch. Choose **Retry failed** to retry only the failed jobs.

<p align="center"><img src="./assets/panzip-tasks-en.png" width="720" alt="Five archives queued for extraction with Resume ZIP enabled"></p>

</details>

<a id="search"></a>

## <img src="./assets/sections/search.svg" width="26" height="26" align="absmiddle" alt=""> Search inside multiple archives without extracting them first

Press <kbd>Ctrl</kbd> + <kbd>Shift</kbd> + <kbd>F</kbd>, choose a folder and type part of a filename. Double-click an image or text file to preview it. Select **Extract to** to extract just that file.

[View the search results at full size](./assets/panzip-search-en.png)

<details>
<summary>Search for a phrase inside a file</summary>

Switch **File name** to **Contents** and enter a phrase. Text search covers TXT, logs, CSV and common source files up to 2 MiB each.

<p align="center"><img src="./assets/panzip-text-search-en.png" width="720" alt="Five CSV files containing the phrase “delivery date”"></p>

Search skips encrypted content, Word documents, PDFs, images and archives inside another archive.

</details>

<details>
<summary>Speed up repeat searches</summary>

Enable **Index file names** to reread only changed or unindexed archives next time. Windows encrypts the index for your account. It covers the last folder only, is limited to 32 MiB and excludes file contents, encrypted archives and split volumes. **Clear index** removes it.

</details>

<a id="compare"></a>

## <img src="./assets/sections/compare.svg" width="26" height="26" align="absmiddle" alt=""> Compare two archives

Last week’s reports came in a ZIP and this week’s in a 7Z. Open **Tools → Compare archives**, drag the archives into **Old** and **New**, then click **Compare**.

<p align="center"><img src="./assets/panzip-compare-en.png" width="720" alt="Compare weekly ZIP and 7Z reports. One file was added, three changed and one was removed."></p>

Choose **Extract changes** to extract the four new or updated CSV files into a separate folder. The originals stay in place.

<details>
<summary>How does panZip compare files?</summary>

It compares paths, file sizes and CRCs. It ignores timestamps, comments and empty folders. Nonempty files of the same size without a usable checksum are marked for review and excluded from automatic extraction.

</details>

<a id="pack"></a>

## <img src="./assets/sections/pack.svg" width="26" height="26" align="absmiddle" alt=""> Create ZIP, 7Z and TAR.GZ archives

Press <kbd>Ctrl</kbd> + <kbd>N</kbd> to select files or drag a folder into the window. Pick a format and destination, then click **Create**.

| Goal | Setting |
| --- | --- |
| One archive per folder | Select several folders and check **Separate archives** |
| Create a TAR.GZ | Right-click a folder and choose **panZip → Compress to TAR.GZ** |
| Use a Chinese password or hide filenames | Choose 7Z, open **Password / split** and check **Encrypt** |
| Split an archive | Choose ZIP or 7Z and enter a limit such as 100 MB to see the estimated part count. Bare numbers use MiB |

<details>
<summary>Compression levels, encryption and split archives</summary>

<p align="center"><img src="./assets/panzip-pack-en.png" width="650" alt="Create Reports.zip from three CSV files and choose a compression level"></p>

- Select **Test after compression** to verify the archive after creation.
- Choose **Use preset** to try suggested settings. You can save your preferred format and compression level.
- For ZIP or 7Z, expand **Password / split** to set a password or volume size. ZIP supports AES-256. 7Z can also encrypt filenames.
- In an unencrypted ZIP, ZIPX or 7Z, press <kbd>F2</kbd> to rename files or <kbd>Ctrl</kbd> + <kbd>Enter</kbd> to edit UTF-8 text. The original archive is saved as a backup.

</details>

<a id="benchmark"></a>

## <img src="./assets/sections/speed.svg" width="26" height="26" align="absmiddle" alt=""> Benchmarks

Full extraction times on the same PC, measured during development of 3.6.0.

| Archive | Before | After |
| --- | ---: | ---: |
| Solid RAR5 · 2.25 GiB | 4.40 s | **2.30 s** |
| 7Z · 2.25 GiB, 9 groups | 2.49 s | **2.10 s** |
| 7Z · 2.25 GiB, 1 group | 3.04 s | **2.81 s** |
| ZIP · 12,000 small files | 2.99 s | **2.77 s** |
| ZIP64 · 20.15 GiB | 226.70 s | **143.01 s** |

The first four rows show medians of three runs. We ran the large ZIP test once per build. During extraction, median read latency for another file on the same drive fell from 28.56 ms to 2.25 ms. [Results and test method](./benchmarks/README.md)

<details>
<summary>Comparison with Bandizip, 7-Zip and WinRAR using panZip 3.1.0</summary>

<p align="center"><a href="./benchmarks/README.md"><img src="./assets/benchmark-en.svg" width="720" alt="Time to compress and extract files with panZip 3.1.0, Bandizip, 7-Zip and WinRAR"></a></p>

The chart uses each tool’s first timed run on the same PC and samples. [Versions and test files](./benchmarks/README.md#310-压缩与解压对照)

</details>

<details>
<summary>Why does a second large extraction wait?</summary>

If each window needs to write at least 2 GiB to the same identified local drive, the second job waits. Separate drives can write concurrently. panZip temporarily slows writes when an SSD repeatedly takes longer to serve reads.

For output of 2 GiB or more, panZip can suggest another physical drive with enough room. [Same-drive, separate-drive and 20 GiB ZIP tests](./benchmarks/README.md#scheduling)

</details>

## <img src="./assets/sections/formats.svg" width="26" height="26" align="absmiddle" alt=""> Archive support

| Action | Common formats |
| --- | --- |
| Create and extract | ZIP, 7Z, ZIPX, TAR, TAR.GZ, TAR.BZ2, TAR.XZ, TGZ, TBZ2, TXZ, GZ, BZ2, XZ, LZH, ISO, self-extracting EXE |
| Open and extract | RAR, RAR5, CAB, WIM, DMG, ZST, ASAR, BR, LZ4, UU, UUE, XXE and others |

**RAR extraction** supports passwords and split volumes. Keep the parts together. You can also start from `.part2.rar` or `.r00`. Choose **Tools → Open with password** to preview encrypted files.

<details>
<summary>How many threads can panZip use for ZIP, RAR5 and 7Z?</summary>

- **ZIP and ZIP64** can extract independent entries in parallel with up to 64 decoding threads. A single large entry streams in blocks. The writer uses ZIP64 when the entry count, sizes or offsets exceed classic ZIP limits.
- **Large ZIPs** use up to four decoders and one writer in automatic mode once the archive or its contents reach 2 GiB. Write speed adjusts to available memory and drive activity.
- **RAR5** can extract up to four independently compressed files at once from an unencrypted, single-volume archive. Solid archives decode in order.
- **7Z** has a native reader and writer for ordinary archives. panZip can extract up to four independent LZMA or LZMA2 groups at once. Files that depend on earlier data in a solid group decode in sequence.
- **Parallel RAR5 and 7Z extraction** starts at 4 MiB of uncompressed data. For output of 2 GiB or more, parallel decoding requires fast random access on both drives. The thread count also depends on file or group sizes and available memory.
- **TAR and GZIP** stream directly. TAR.GZ, TAR.XZ and TAR.BZ2 operations avoid a full temporary TAR file.

Encryption, split archives, some codecs and editing operations use bundled compatibility components. The app cleans them up on normal exit. No separate 7-Zip or Java installation is required. [User guide in Chinese](./使用说明.txt) · [Test report](./功能对照与实测.txt)

</details>

## <img src="./assets/sections/feedback.svg" width="26" height="26" align="absmiddle" alt=""> Extraction questions

<details>
<summary>How do I open RAR files without WinRAR?</summary>

Run the portable edition and drop the RAR file into panZip. Double-click a folder to browse it, or drag the files you want into File Explorer. You don’t need to install WinRAR or 7-Zip.

For a password-protected RAR, enter the password when prompted. For a split archive, keep all the parts in one folder.

panZip can extract RAR files but cannot create them. Choose ZIP or 7Z when you create an archive.

</details>

<details>
<summary>Can I scan files before extracting them?</summary>

Open **Tools → More extraction options → Scan and extract**. Microsoft Defender checks the archive and the temporary files before panZip moves them to your destination. If the scan fails, panZip stops before moving the files.

</details>

<details>
<summary>How do I extract 7Z or RAR files split into parts?</summary>

Keep all parts in one folder under their original names. Open a part such as `photos.7z.002`, `photos.zip.002` or `photos.part2.rar`. panZip locates the first part and reports missing numbers. If the sequence looks complete, check that the last part finished downloading.

</details>

<details>
<summary>How do I fix garbled ZIP filenames?</summary>

Open **Tools → Encoding → Compare encodings** to compare filenames side by side. Try GBK or GB18030 for Chinese and Shift-JIS for Japanese. Click **Apply** when the names look right, then extract.

</details>

<details>
<summary>Should I use 64 threads for ZIP extraction?</summary>

Leave the thread count on Auto for most archives. If a ZIP contains thousands of photos, panZip can extract several at once. Extra threads won’t help if it contains a single large video.

The ZIP extractor supports up to 64 decoding threads. This setting has no effect on RAR or 7Z decoding. [Compare extraction times](#benchmark)

</details>

<details>
<summary>What if a ZIP file fails to extract?</summary>

If the archive opens, press <kbd>F5</kbd> to check its integrity. Try **Tools → More extraction options → Extract in compatibility mode** for compatibility issues. If the ZIP is damaged, download it again if possible. Otherwise, **Tools → Repair ZIP** can save recoverable files to a new archive. It requires readable file headers and a CRC for each unencrypted Store or Deflate entry. It skips files that fail verification and cannot reconstruct missing data.

</details>

<a id="windows-setup"></a>

## <img src="./assets/sections/setup.svg" width="26" height="26" align="absmiddle" alt=""> Install and uninstall on Windows

Both editions use the same free file archiver and run without administrator rights. We recommend 64-bit Windows 10 or 11.

- **[Installer](https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip-3.12.0-x64-Setup.exe)** — Run setup and open panZip from Start. The default location is `%LOCALAPPDATA%\Programs\panZip`.
- **[Portable](https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip.exe)** — Save `panZip.exe` on your PC or a USB drive and double-click it.

Neither download has an Authenticode signature. Use the steps below to verify your download before you run it.

<details>
<summary>Install the portable edition with Scoop</summary>

```powershell
scoop bucket add panzip https://github.com/javahbp-cpu/panZip.git
scoop install panzip/panzip
```

To upgrade, close panZip and run `scoop update panzip`. To uninstall, run `scoop uninstall panzip`.

</details>

<details>
<summary>How do I remove panZip?</summary>

For the installer, select panZip in Windows **Installed apps**. For the portable edition, open **Tools → Explorer context menu**, remove the menu if enabled, close panZip and delete the EXE. [Settings and cleanup](./PRIVACY.md)

</details>

<details>
<summary>Why does Windows show an unknown publisher?</summary>

Run the command for your download in PowerShell and compare its SHA-256 with the matching file on the [Windows release page](https://github.com/javahbp-cpu/panZip/releases/tag/v3.12.0). If the values differ, do not run the file.

```powershell
Get-FileHash ./panZip-3.12.0-x64-Setup.exe -Algorithm SHA256
Get-FileHash ./panZip.exe -Algorithm SHA256
```

</details>

<details>
<summary>Make panZip the default for ZIP, RAR or 7Z</summary>

Select **Open settings** on first launch or **Tools → File associations** later. Choose panZip for each extension in Windows settings. Repeat this step if you move the portable EXE.

</details>

<details>
<summary>Which versions of Windows are supported?</summary>

3.12.0 passes static import checks for Windows 7 SP1 x64. It has not been tested on actual legacy systems. Decoders on Windows 7 SP1, 8 and 8.1 run with your user permissions. Only open trusted archives there. Older systems need TLS 1.2 for updates. Creating ISO files requires a system `tar.exe` with ISO 9660 support.

</details>

<a id="updates"></a>

## <img src="./assets/sections/update.svg" width="26" height="26" align="absmiddle" alt=""> Downloads and updates

panZip checks Gitee and GitHub in parallel. As soon as either site returns a verified update, panZip asks whether you want to download it. Starting with 3.6.0, panZip checks the public Gitee release page first and uses the Gitee API only if it cannot read the version there.

Once you confirm, panZip downloads the release attachment directly. If the download stays slow, panZip can try both sites and use the first copy that passes verification. This may use extra data.

1. Open **Tools → Check for updates**. Review the changes and download size, then select **Download update**.
2. Wait for **Update ready** or **Verified** in the status bar. Close **all** panZip windows.
3. Reopen the same copy and check **Tools → About panZip** for the version and release notes.

<details>
<summary>Still seeing the old version?</summary>

If Windows says the file is in use, close the program using it and choose **Retry**. If you have copies in Downloads and the Start menu, check each version. If double-clicking an archive opens the older copy, set the default again under **Tools → File associations** in the newer copy.

The updater in 3.5.5 and earlier still needs GitHub. If you cannot connect, [download from Gitee](https://gitee.com/hu_bao_pan/panZip/releases/tag/v3.12.0). Updates require write access to the program folder. panZip uses the current account's proxy settings. It checks the signed manifest, version, size and SHA-256 before installation. An interrupted download or failed verification leaves the original copy in place.

**Upgrading with the installer**

Close all panZip windows, install into the same folder, then launch panZip once from the Start menu to refresh an enabled Explorer menu. If Open With still points to another copy of panZip, use **Tools → File associations** to change it.

Installers from 3.3.3 onward check the registered version and the installed executable before writing files. You can reinstall the same version. Older installers lack downgrade protection. For the portable edition, close panZip and replace the copy of `panZip.exe` you use with [version 3.12.0](https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip.exe).

</details>

<details>
<summary>Change update reminders</summary>

panZip checks when the main window opens and every 30 minutes after that. Choose **Skip version** to skip this version or uncheck **Tools → Check for updates automatically** to stop scheduled checks. Explorer and command-line jobs skip update checks.

You can still check manually. If no update is available, the dialog lists your version and the channel version. When a download begins receiving data, the status bar shows speed and estimated time left.

</details>

<details>
<summary>Can I upgrade directly from an older version?</summary>

Yes. Select **Tools → Check for updates**. Once the update is ready, close all panZip windows and reopen the same copy. You can also run the [new installer](#windows-setup) over your existing installation.

- **3.0.1 and later** show the changes and download size before you decide.
- **2.4.2 through 3.0.0** ask before downloading. These versions cannot show release notes in the prompt.
- **1.6.0 through 2.4.1** download in the background if automatic updates are on and install when you exit.
- **1.5 and earlier** require a [manual download](https://github.com/javahbp-cpu/panZip/releases/download/v3.12.0/panZip.exe). Close the old app and open the new file.

</details>

<a id="linux"></a>

## <img src="./assets/sections/linux.svg" width="26" height="26" align="absmiddle" alt=""> Linux desktop preview 1.5.1

Run `uname -m` to find your processor architecture. DEB and RPM packages include DDE and Peony 3 integration. For a local copy, unpack the tarball and run `./panzip` in its panZip folder. All three packages require Qt 5 Widgets, libarchive and a compatible libzip.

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
  <strong>LoongArch64 · loongarch64 (new ABI)</strong><br>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.deb"><img src="./assets/buttons/deb.svg" width="68" height="28" alt="LoongArch64 DEB"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.rpm"><img src="./assets/buttons/rpm.svg" width="68" height="28" alt="LoongArch64 RPM"></a>
  <a href="https://github.com/javahbp-cpu/panZip/releases/latest/download/panZip-1.5.1-linux-loong64.tar.gz"><img src="./assets/buttons/tar.svg" width="68" height="28" alt="LoongArch64 tar.gz"></a>
</p>

Linux builds from the current source support English, Simplified Chinese and Traditional Chinese. Choose **Language** and reopen panZip to apply your choice.

This preview handles ZIP, 7Z, TAR and TAR.GZ, including parallel ZIP extraction and AES-256 ZIP creation. It uses libarchive for 7Z and has no automatic updater. [Library versions and Linux build instructions in Chinese](./linux/README.md)

## <img src="./assets/sections/build.svg" width="26" height="26" align="absmiddle" alt=""> Build and test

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

<a id="windows-decoder-sandbox"></a>

<details>
<summary>Windows decoder sandbox</summary>

3.12.0 includes libdeflate 1.27. Only Windows 7 SP1, 8 and 8.1 use compatibility mode without sandbox protection. The window title shows the warning and the app asks before decoding for the first time in each session. Command-line tasks warn on standard error.

On Windows 10 and 11, extraction, testing, resume, ZIP recovery and the decoding stages of previews and content searches run in [less privileged AppContainers (LPAC)](https://learn.microsoft.com/en-us/windows/win32/secauthz/implementing-an-appcontainer). Each task uses a separate identity without network, general registry read or document library capabilities. The parent verifies the token and applies process and memory limits before the decoder starts. If isolation is unavailable, the task stops with an error.

- Native decoders request handles by volume and entry number. The parent supplies read-only inputs and selected staging files, then handles naming, overwrite decisions and Mark of the Web.
- The 7-Zip compatibility engine needs paths. The parent copies the required components and archive volumes to a temporary volume that supports Windows ACLs. Allow extra space for temporary output. After the engine exits, the parent checks the selection and copies regular files back.
- The window, some directory parsers, archive creation and publication run as the current user. Check the source before opening extracted programs or documents.

</details>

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

After building, run `./src/test_tasks.ps1 -ListOnly` for list filtering, sorting, folder navigation, selection after preview, loading the full directory, cancellation and undo. These tests create their own archives and do not need the RAR samples.

`test_stability.py` checks the live decoder token, sandbox startup failure and interrupted extraction. `test_tasks.ps1` checks isolation against a test file, temporary registry key and local loopback listener.

To build the installer after building `panZip.exe`, pass the [NSIS 3.13](https://nsis.sourceforge.io/Download) compiler to the packaging script:

```powershell
./installer/build.ps1 -MakeNsis 'C:\path\to\makensis.exe'
```

The setup EXE is written to `build/installer/`. A dedicated Windows test account with no prior installation can run `./installer/ci.ps1` to test a clean install, upgrade, reinstall, downgrade protection, locked files, Mark of the Web and removal. The upgrade test simulates a 3.6.0 installation locally using a versioned executable and an uninstall entry. It requires no old installer.

</details>

<details>
<summary>Build the standalone RAR decoder</summary>

panZip for Windows reads common RAR archives from 1.x through RAR5 with panZip's own decoder. It supports encrypted files, encrypted filenames in RAR 3.x and later, solid archives and volumes named `.part2.rar` or `.r00`. Enter the password when extracting, or choose **Tools → Open with password** before previewing files. The bundled 7-Zip engine has its RAR module disabled.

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

## <img src="./assets/sections/verify.svg" width="26" height="26" align="absmiddle" alt=""> Release information

- [Code signing policy](./CODE_SIGNING.md)
- [Privacy and removal](./PRIVACY.md)
- [Windows builds](https://github.com/javahbp-cpu/panZip/actions/workflows/windows.yml)

## <img src="./assets/sections/license.svg" width="26" height="26" align="absmiddle" alt=""> License

panZip's own code is licensed under the [GNU General Public License, version 3 only](./LICENSE) (`GPL-3.0-only`). You may use and modify it, including for commercial purposes. When distributing original or modified versions, keep the license and copyright notices and provide corresponding source as required by GPLv3. You do not need to publish changes you make solely for your own use.

Third-party components retain their own license terms. The 7-Zip components bundled with panZip for Windows use LGPL and BSD licenses.

<details>
<summary>Third-party components</summary>

- [7-Zip 26.06](https://github.com/ip7z/7zip)
- [libdeflate 1.27](https://github.com/ebiggers/libdeflate/releases/tag/v1.27)
- [Brotli 1.2.1](https://github.com/google/brotli/releases/tag/v1.2.1)
- [LZ4 1.12.0](https://github.com/lz4/lz4)
- [yyjson 0.13.0](https://github.com/ibireme/yyjson)

See **Tools → Third-party licenses** for license notices. [Matching 7-Zip source archive](https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz).

</details>
