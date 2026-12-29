#Requires -Version 7.0
# Never upgrade or uninstall a pre-existing installation.
param(
    [Parameter(Mandatory)][string]$Setup,
    [Parameter(Mandatory)][string]$PreviousSetup
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$version = (Get-Item -LiteralPath (Join-Path $root 'panZip.exe')).VersionInfo.ProductVersion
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
    if ($entry.InstallLocation -ne $dest -or $entry.DisplayVersion -ne $Expected -or
        $entry.UninstallString -ne ('"' + $remove + '"') -or
        (Get-Item -LiteralPath $exe).VersionInfo.ProductVersion -ne $Expected) {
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
function Confirm-BlockedSetup([int]$ExitCode) {
    $before = Get-ItemProperty -LiteralPath $key
    $files = @($exe, $remove, (Join-Path $dest 'LICENSE'), (Join-Path $dest '使用说明.txt'), $keep)
    $hashes = (Get-FileHash -LiteralPath $files).Hash
    Invoke-SetupProcess $Setup "/S /D=$dest" $ExitCode
    $after = Get-ItemProperty -LiteralPath $key
    if ($after.DisplayVersion -ne $before.DisplayVersion -or $after.InstallLocation -ne $dest -or
        $after.UninstallString -ne $before.UninstallString -or
        ($hashes -join ',') -ne ((Get-FileHash -LiteralPath $files).Hash -join ',')) {
        throw 'Blocked setup changed an installed file or registration'
    }
}
function Test-Downgrade {
    $bin = Join-Path $root 'build/llvm-mingw-20261215-msvcrt-x86_64/bin'
    $v = [version]$version
    $later = [version]::new($v.Major, $v.Minor, ($v.Build + 10))
    # Real version resource, independent of the uninstall entry. The fixture is never launched.
    $rc = Join-Path $work 'newer.rc'
    $res = Join-Path $work 'newer.res'
    $source = Join-Path $work 'newer.c'
    $newer = Join-Path $work 'newer.exe'
    $number = $later.ToString().Replace('.', ',') + ',0'
    [IO.File]::WriteAllLines($rc, @('1 VERSIONINFO', "FILEVERSION $number", "PRODUCTVERSION $number", 'BEGIN', 'END'))
    [IO.File]::WriteAllText($source, 'int main(void){return 1;}')
    & "$bin/windres.exe" $rc -O coff -o $res
    if ($LASTEXITCODE) { throw 'Cannot create test version resource' }
    & "$bin/clang.exe" $source $res -o $newer
    if ($LASTEXITCODE -or (Get-Item -LiteralPath $newer).VersionInfo.FileBuildPart -ne $later.Build) {
        throw 'Incorrect test program version'
    }
    try {
        Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value $later.ToString()
        Confirm-BlockedSetup 6
        Set-ItemProperty -LiteralPath $key -Name DisplayVersion -Value '3.3.2'
        [IO.File]::Copy($newer, $exe, $true)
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

    Invoke-SetupProcess $PreviousSetup "/S /D=$dest"
    Confirm-SetupVersion '3.3.2'
    [IO.File]::WriteAllText($keep, 'keep')
    Invoke-SetupProcess $Setup "/S /D=$dest"
    Confirm-SetupVersion $version
    Invoke-SetupProcess $Setup "/S /D=$dest"
    Confirm-SetupVersion $version
    foreach ($name in 'panZip.exe','LICENSE','使用说明.txt') {
        if ((Get-FileHash -LiteralPath (Join-Path $dest $name)).Hash -ne
            (Get-FileHash -LiteralPath (Join-Path $root $name)).Hash) { throw "Wrong installed $name" }
    }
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
    Write-Output "Upgrade 3.3.2 to $version, reinstall, installed hashes and Mark of the Web PASS"
} finally {
    Uninstall-TestCopy
}
if ([IO.File]::ReadAllText($keep) -ne 'keep') { throw 'Uninstall removed an unrelated file' }
Write-Output 'Uninstall preserved unrelated files PASS'
