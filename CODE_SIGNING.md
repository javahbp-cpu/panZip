# Code signing policy

**The Windows installer and portable executable have no Authenticode signature.** Check the SHA-256 for your download on the [3.9.0 Windows release page](https://github.com/javahbp-cpu/panZip/releases/tag/v3.9.0). Both editions use the same panZip.exe.

The [signed update channel](https://github.com/javahbp-cpu/panZip/releases/tag/v3.9.0) offers 3.9.0 for both editions. Versions 2.4.2 and later ask before downloading. Versions 1.6.0 through 2.4.1 download automatically if automatic updates are enabled.

From 3.5.6 onward, panZip checks [Gitee](https://gitee.com/hu_bao_pan/panZip/releases/tag/v3.9.0) and GitHub. Both sites publish the same signed manifests and Windows binaries. Switching sites keeps the approved version, size and SHA-256.

The maintainer signs the version, file size and SHA-256 of panZip.exe in each update manifest. Version 3.9.0 ships v1 and v2. The next release adds v3 for all ten languages while keeping the two older formats. The v2 signature covers the Chinese notes. The v3 signature covers all translations together. Windows uses a separate certificate to identify the publisher.

Publishing a stable Windows release on GitHub triggers the [Gitee mirror workflow](.github/workflows/gitee-release.yml). It checks the tag commit, GitHub asset digests and all manifest signatures with the public key. It downloads each mirrored file from Gitee and compares them byte for byte before marking the release stable. The signing key stays with the maintainer.

panZip is seeking [SignPath Foundation](https://signpath.org/) approval. If approved, releases signed through this program will carry the following credit.

> Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).

## Roles and approval

- Author, reviewer and signing approver for this individual project — [@javahbp-cpu](https://github.com/javahbp-cpu).
- The maintainer reviews outside contributions, including changes to dependencies and build scripts. Repository and signing accounts must use multifactor authentication.
- Only the maintainer may approve a release signature. Approval requires checking the source commit, test results, version and build origin. The project will cooperate with the Foundation on incident investigations.

## What can be signed

The [Windows workflow](.github/workflows/windows.yml) builds from the public source on a GitHub-hosted runner. A signing request can only use the panZip.exe artifact from that run on main. The signing job requires an explicit request and manual approval in SignPath. It cannot publish a release.

The request covers panZip.exe only. The executable contains panZip's Explorer extension and open-source dependencies, including 7-Zip components. No upstream executable or library is submitted separately for signing. The Windows build disables the 7-Zip RAR module. See the [dependency sources](src/prepare.ps1), [7-Zip build](src/build_7zip.ps1) and [packaging steps](src/build.ps1).

The Windows update key stays with the maintainer. After any Authenticode signing, run `src/sign_update.ps1` on the final executable. Verify and attach panZip.update, panZip.v2.update and panZip.v3.update before publishing. Each entry in src/update_notes.txt must have a matching row in src/locale/messages.json. Do not replace an existing release with different bytes.

## Package managers

The [package workflow](.github/workflows/windows-packages.yml) checks the latest stable release, verifies the signed portable executable and checks both downloads against GitHub's asset digests. It updates the [Scoop bucket](bucket/panzip.json) in this repository. WinGet uses the x64 installer and waits for [Microsoft's first review](https://github.com/microsoft/winget-pkgs/pull/524100) before proposing new versions.

For automatic WinGet pull requests, configure a dedicated WINGET_TOKEN repository secret with permission to push to the maintainer's winget-pkgs fork and open pull requests upstream. To check locally with GitHub CLI and WinGet on Windows, run `node .github/scripts/windows-packages.mjs winget`. Append `--publish` to submit after review. A manual workflow run defaults to read-only checks.

[Privacy policy and removal instructions](PRIVACY.md)
