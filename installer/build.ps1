#Requires -Version 7.0
[CmdletBinding()]
param(
    [Parameter(Mandatory)]
    [string]$MakeNsis
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$nsis = (Get-Command $MakeNsis -CommandType Application).Source
$app = Get-Item -LiteralPath (Join-Path $root 'panZip.exe')
$version = $app.VersionInfo.ProductVersion
if ($app.VersionInfo.ProductName -cne 'panZip' -or $version -notmatch '^\d+\.\d+\.\d+$' -or
    $app.VersionInfo.FileVersion -ne $version) {
    throw 'Build panZip.exe with src/build.ps1 before packaging it.'
}

$compiler = Join-Path $root 'build/llvm-mingw-20261215-msvcrt-x86_64/bin/clang++.exe'
$build = Join-Path $root 'build/installer'
[void][IO.Directory]::CreateDirectory($build)
$cleanup = Join-Path $build 'cleanup.exe'
$output = Join-Path $build "panZip-$version-x64-Setup.exe"

& $compiler -std=c++20 -O2 -static -municode -mwindows -D_WIN32_WINNT=0x0601 "-DPANZIP_VERSION=$version" `
    (Join-Path $PSScriptRoot 'cleanup.cpp') -o $cleanup -ladvapi32 -lshell32 -lole32 -luuid '-Wl,--strip-all'
if ($LASTEXITCODE) { throw 'Cannot build the panZip uninstaller helper.' }

& $nsis /V2 /INPUTCHARSET UTF8 "/DPANZIP_REPO=$root" "/DAPP_VERSION=$version" "/DCLEANUP_EXE=$cleanup" `
    "/DSETUP_OUTPUT=$output" (Join-Path $PSScriptRoot 'panZip.nsi')
if ($LASTEXITCODE) { throw 'Cannot build the panZip installer.' }

Get-Item -LiteralPath $output
