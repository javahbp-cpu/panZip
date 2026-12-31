# Code signing policy

**The Windows installer and portable executable have no Authenticode signature.** Check the SHA-256 for your download on the [3.5.7 Windows release page](https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.7). Both editions use the same panZip.exe.

The [signed update channel](https://github.com/javahbp-cpu/panZip/releases/tag/v3.5.7) offers 3.5.7 for both editions. Versions 2.4.2 and later ask before downloading. Versions 1.6.0 through 2.4.1 download automatically if automatic updates are enabled.

From 3.5.6 onward, panZip checks [Gitee](https://gitee.com/hu_bao_pan/panZip/releases/tag/v3.5.7) and GitHub. Both sites publish the same signed manifests and Windows binaries. Switching sites keeps the approved version, size and SHA-256.

panZip signs two update manifests with the maintainer's update key. Both cover the version, file size and SHA-256 of panZip.exe. The v2 signature also covers the release notes. Windows uses a separate certificate to identify the publisher.

Publishing a stable Windows release on GitHub triggers the [Gitee mirror workflow](.github/workflows/gitee-release.yml). It checks the tag commit, GitHub asset digests and both signatures with the public key. It downloads the five mirrored files from Gitee and compares them byte for byte before marking the release stable. The signing key stays with the maintainer.

panZip is seeking [SignPath Foundation](https://signpath.org/) approval. If approved, releases signed through this program will carry the following credit.

> Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).

## Roles and approval

- Author, reviewer and signing approver for this individual project — [@javahbp-cpu](https://github.com/javahbp-cpu).
- The maintainer reviews outside contributions, including changes to dependencies and build scripts. Repository and signing accounts must use multifactor authentication.
- Only the maintainer may approve a release signature. Approval requires checking the source commit, test results, version and build origin. The project will cooperate with the Foundation on incident investigations.

## What can be signed

The [Windows workflow](.github/workflows/windows.yml) builds from the public source on a GitHub-hosted runner. A signing request can only use the panZip.exe artifact from that run on main. The signing job requires an explicit request and manual approval in SignPath. It cannot publish a release.

The request covers panZip.exe only. The executable contains panZip's Explorer extension and open-source dependencies, including 7-Zip components. No upstream executable or library is submitted separately for signing. The Windows build disables the 7-Zip RAR module. See the [dependency sources](src/prepare.ps1), [7-Zip build](src/build_7zip.ps1) and [packaging steps](src/build.ps1).

The Windows update key stays with the maintainer. After any Authenticode signing, generate both signed update manifests from the final executable and verify them before publishing. Do not replace an existing release with different bytes.

[Privacy policy and removal instructions](PRIVACY.md)
