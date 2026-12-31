#Requires -Version 7.0
# Never upgrade or uninstall a pre-existing installation.
param(
    [Parameter(Mandatory)][string]$Setup,
    [string]$PreviousSetup
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$version = (Get-Item -LiteralPath (Join-Path $root 'panZip.exe')).VersionInfo.ProductVersion
$previousVersion = '3.5.2'
if ([version]$previousVersion -ge [version]$version) { throw 'Upgrade test requires an older version' }
$key = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\panZip.Setup'
$menu = Join-Path ([Environment]::GetFolderPath('Programs')) 'panZip 安装版'
if ((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $menu)) {
    throw 'Existing panZip installation or shortcuts found. Use a clean test account.'
}
$work = Join-Path $root ('build/installer/smoke-' + [guid]::NewGuid())
$dest = Join-Path $work '中文 & 한글 spaces'
$exe = Join-Path $dest 'panZip.exe'
$remove = Join-Path $dest 'Uninstall.exe'
$keep = Join-Path $dest 'keep.txt'
[void][IO.Directory]::CreateDirectory($work)
function Invoke-SetupProcess([string]$Path, [string]$Arguments, [int]$Code = 0) {
    $p = Start-Process -FilePath $Path -ArgumentList $Arguments -PassThru -Wait -WindowStyle Hidden
    if ($p.ExitCode -ne $Code) { throw "$Path exited with $($p.ExitCode), expected $Code" }
}
function Confirm-SetupVersion([string]$Expected) {
    $entry = Get-ItemProperty -LiteralPath $key
    $info = (Get-Item -LiteralPath $exe).VersionInfo
    if ($entry.InstallLocation -ne $dest -or $entry.DisplayVersion -ne $Expected -or
        $entry.UninstallString -ne ('"' + $remove + '"') -or
        $info.ProductVersion -ne $Expected -or $info.FileVersionRaw -ne [version]"$Expected.0") {
        throw 'Incorrect installation directory, uninstaller or version'
    }
    # WScript.Shell can return an empty target for paths outside the system code page.
    $shell = New-Object -ComObject Shell.Application
    $programs = $shell.NameSpace($menu)
    if (!$programs) { throw "Missing Start menu folder $menu" }
    $links = @{ 'panZip.lnk' = $exe; '卸载 panZip.lnk' = $remove }
    foreach ($name in $links.Keys) {
        $item = $programs.ParseName($name)
        if (!$item -or !$item.IsLink) { throw "Missing Start menu shortcut $name" }
        $actual = $item.GetLink().Path
        if ($actual -ne $links[$name]) { throw "Incorrect shortcut $name, got '$actual', expected '$($links[$name])'" }
    }
}
function Confirm-InstalledFiles {
    foreach ($name in 'panZip.exe','LICENSE','使用说明.txt') {
        if ((Get-FileHash -LiteralPath (Join-Path $dest $name)).Hash -ne
            (Get-FileHash -LiteralPath (Join-Path $root $name)).Hash) { throw "Wrong installed $name" }
    }
}
function Uninstall-TestCopy {
    if (!(Test-Path -LiteralPath $key)) { return }
    if ((Get-ItemPropertyValue -LiteralPath $key -Name InstallLocation) -ne $dest -or
        (Get-Item -LiteralPath $remove).Attributes.HasFlag([IO.FileAttributes]::ReparsePoint)) {
        throw 'Test installation has changed'
    }
    Invoke-SetupProcess $remove '/S'
    if ((Test-Path -LiteralPath $key) -or (Test-Path -LiteralPath $menu) -or
        (Test-Path -LiteralPath $exe) -or (Test-Path -LiteralPath $remove)) {
        throw 'Uninstall left program files, shortcuts or the uninstall entry'
    }
}
function Get-SetupFiles {
    $exe, $remove, (Join-Path $dest 'LICENSE'), (Join-Path $dest '使用说明.txt'),
        (Join-Path $menu 'panZip.lnk'), (Join-Path $menu '卸载 panZip.lnk')
}
function Confirm-BlockedSetup([int]$ExitCode, [string]$Path = $Setup, [string]$Arguments = "/S /D=$dest") {
    $before = Get-ItemProperty -LiteralPath $key
    $files = @(Get-SetupFiles) + $keep
    $hashes = (Get-FileHash -LiteralPath $files).Hash
    Invoke-SetupProcess $Path $Arguments $ExitCode
    $after = Get-ItemProperty -LiteralPath $key
    if ($after.DisplayVersion -ne $before.DisplayVersion -or $after.InstallLocation -ne $dest -or
        $after.UninstallString -ne $before.UninstallString -or
        ($hashes -join ',') -ne ((Get-FileHash -LiteralPath $files).Hash -join ',')) {
        throw 'Blocked setup changed an installed file or registration'
    }
}
function Set-TestProgramVersion([version]$TestVersion) {
    $bin = Join-Path $root 'build/llvm-mingw-20261215-msvcrt-x86_64/bin'
    # Only the version resource matters. The test program is never launched.
    $rc = Join-Path $work 'version.rc'
    $res = Join-Path $work 'version.res'
    $source = Join-Path $work 'version.c'
    $fixture = Join-Path $work 'version.exe'
    $number = $TestVersion.ToString().Replace('.', ',') + ',0'
    [IO.File]::WriteAllText($rc, @"
1 VERSIONINFO
FILEVERSION $number
PRODUCTVERSION $number
BEGIN
    BLOCK "StringFileInfo" BEGIN
        BLOCK "040904b0" BEGIN
            VALUE "FileVersion", "$TestVersion"
            VALUE "ProductVersion", "$TestVersion"
        END
    END
    BLOCK "VarFileInfo" BEGIN
        VALUE "Translation", 0x409,1200
    END
END
"@)
    [IO.File]::WriteAllText($source, 'int main(void){return 1;}')
    & "$bin/windres.exe" $rc -O coff -o $res
    if ($LASTEXITCODE) { throw 'Cannot create test version resource' }
    & "$bin/clang.exe" $source $res -o $fixture
    if ($LASTEXITCODE) { throw 'Cannot compile test version fixture' }
    $info = (Get-Item -LiteralPath $fixture).VersionInfo
    if ($info.FileVersionRaw -ne [version]"$TestVersion.0" -or $info.ProductVersion -ne $TestVersion.ToString()) {
        throw 'Incorrect test program version'
    }
    [IO.File]::Copy($fixture, $exe, $true)
}
function Test-Downgrade {
    $v = [version]$version
    $later = [version]::new($v.Major, $v.Minor, ($v.Build + 10))
    try {
        Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value $later.ToString()
        Confirm-BlockedSetup 6
        Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value $previousVersion
        Set-TestProgramVersion $later
        Confirm-BlockedSetup 6
        [IO.File]::WriteAllText($exe, 'unreadable version')
        Confirm-BlockedSetup 7
    } finally {
        [IO.File]::Copy((Join-Path $root 'panZip.exe'), $exe, $true)
        Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value $version
    }
    Confirm-SetupVersion $version
    Write-Output "Downgrade $later to $version blocked using registry or EXE version, unknown version refused PASS"
}
$collision = Join-Path $work 'LICENSE'
[IO.File]::WriteAllText($collision, 'existing')
Invoke-SetupProcess $Setup "/S /D=$work" 3
if ((Test-Path -LiteralPath $key) -or [IO.File]::ReadAllText($collision) -ne 'existing') {
    throw 'Setup overwrote an unrelated file'
}
try {
    Invoke-SetupProcess $Setup "/S /D=$dest"
    Confirm-SetupVersion $version
    Uninstall-TestCopy
    Write-Output 'Conflict, clean install, shortcuts and clean removal PASS'

    if ($PreviousSetup) {
        Invoke-SetupProcess $PreviousSetup "/S /D=$dest"
    } else {
        # Seed real shortcuts and uninstall data without downloading a retired installer.
        Invoke-SetupProcess $Setup "/S /D=$dest"
        Confirm-SetupVersion $version
        Set-TestProgramVersion $previousVersion
        Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value $previousVersion
        foreach ($name in 'LICENSE','使用说明.txt') {
            [IO.File]::WriteAllText((Join-Path $dest $name), 'previous version')
        }
        Write-Output "Simulated $previousVersion installation with local version resource and uninstall entry"
    }
    Confirm-SetupVersion $previousVersion
    [IO.File]::WriteAllText($keep, 'keep')
    foreach ($file in Get-SetupFiles) {
        $lock = [IO.File]::Open($file, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
        try { Confirm-BlockedSetup 4 } finally { $lock.Dispose() }
    }
    Write-Output 'Locked application, documents, uninstaller and shortcuts left old installation intact PASS'
    Invoke-SetupProcess $Setup "/S /D=$dest"
    Confirm-SetupVersion $version
    Confirm-InstalledFiles
    Invoke-SetupProcess $Setup "/S /D=$dest"
    Confirm-SetupVersion $version
    Confirm-InstalledFiles
    # Run the worker directly. The NSIS launcher only reports whether it started the worker.
    $worker = Join-Path $work 'uninstall-worker.exe'
    [IO.File]::Copy($remove, $worker)
    foreach ($file in Get-SetupFiles) {
        $lock = [IO.File]::Open($file, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
        try { Confirm-BlockedSetup 5 $worker "/S _?=$dest" } finally { $lock.Dispose() }
    }
    Write-Output 'Blocked uninstall preserved all installed files, shortcuts and registration PASS'
    Test-Downgrade
    $zip = Join-Path $work 'sample.zip'
    $archive = [IO.Compression.ZipFile]::Open($zip, [IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach ($i in 1..300) {
            $entry = $archive.CreateEntry("items/$i.txt").Open()
            try { $entry.WriteByte($i % 251) } finally { $entry.Dispose() }
        }
    } finally { $archive.Dispose() }
    $zone = "[ZoneTransfer]" + [char]13 + [char]10 + "ZoneId=3" + [char]13 + [char]10
    [IO.File]::WriteAllText($zip + ':Zone.Identifier', $zone)
    $output = Join-Path $work 'output'
    Invoke-SetupProcess $exe ('--extract "' + $zip + '" "' + $output + '"')
    foreach ($i in 1..300) {
        $p = Join-Path $output "items/$i.txt"
        $bytes = [IO.File]::ReadAllBytes($p)
        if ($bytes.Length -ne 1 -or $bytes[0] -ne ($i % 251) -or
            [IO.File]::ReadAllText($p + ':Zone.Identifier') -cne $zone) { throw "Wrong output for $i" }
    }
    Write-Output "Upgrade $previousVersion to $version, reinstall, installed hashes and Mark of the Web PASS"
} finally {
    Uninstall-TestCopy
}
if ([IO.File]::ReadAllText($keep) -ne 'keep') { throw 'Uninstall removed an unrelated file' }
Write-Output 'Uninstall preserved unrelated files PASS'
