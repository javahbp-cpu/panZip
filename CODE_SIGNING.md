# Code signing policy

**The panZip 3.3.3 Windows installer and portable executable have no Authenticode signature.** The [Windows release page](https://github.com/javahbp-cpu/panZip/releases/tag/installer-v3.3.3) lists separate SHA-256 checksums. The portable executable is identical to the one in the installer.

Version 3.3.3 is a manual security update for [CVE-2026-111497](https://nvd.nist.gov/vuln/detail/CVE-2026-111497). The [automatic update channel](https://github.com/javahbp-cpu/panZip/releases/latest) uses separate signed manifests. This release leaves those manifests unchanged. The v2 signature also covers the release notes. Windows uses a separate certificate to identify the publisher.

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
