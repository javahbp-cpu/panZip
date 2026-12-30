#Requires -Version 7.0
[CmdletBinding()]
param([string]$Cache = (Join-Path $PSScriptRoot '../build'))
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$build = Join-Path $root 'build'
[void][IO.Directory]::CreateDirectory($build)
[void][IO.Directory]::CreateDirectory($Cache)
function Get-PanZipDependency([string]$File, [string]$Url, [string]$Sha256) {
    $path = [IO.Path]::GetFullPath((Join-Path $Cache $File))
    if ((Test-Path -LiteralPath $path -PathType Leaf) -and
        (Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -eq $Sha256) {
        return $path
    }
    # 同目录下载并校验，避免中断留下的半个文件阻塞后续构建。
    $partial = "$path.$([guid]::NewGuid()).partial"
    try {
        Invoke-WebRequest -Uri $Url -OutFile $partial
        if ((Get-FileHash -LiteralPath $partial -Algorithm SHA256).Hash -ne $Sha256) {
            throw "SHA256 mismatch: $File"
        }
        [IO.File]::Move($partial, $path, $true)
    } finally {
        [IO.File]::Delete($partial)
    }
    return $path
}
function Expand-PanZipDependency([string]$Path, [string]$Destination, [string]$Member) {
    if (Test-Path -LiteralPath (Join-Path $Destination $Member)) {
        Write-Host "Keeping existing $Member"
        return
    }
    & tar.exe -xf $Path -C $Destination $Member
    if ($LASTEXITCODE) { throw "Cannot extract $Member" }
}
$compiler = Get-PanZipDependency 'compiler-msvcrt.zip' 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-msvcrt-x86_64.zip' 'e390be04258b2d8b18d9c62b4cbdca0e91cc590201f4a3ecf0572a14d5c14278'
$library = Get-PanZipDependency 'libdeflate-1.27.tar.gz' 'https://codeload.github.com/ebiggers/libdeflate/tar.gz/refs/tags/v1.27' 'ba2050017be82bac2b18b0bb0e27f1991fc2365cbe5ad5582e05371c617ab1cb'
$runtime = Get-PanZipDependency '7zip.exe' 'https://github.com/ip7z/7zip/releases/download/26.06/7z2606-x64.exe' '9b697f65ecc2d9b0152f5ee96d72dde522a7827690349d9307935dacf40f42ec'
$brotli = Get-PanZipDependency 'brotli-1.2.1.tar.gz' 'https://codeload.github.com/google/brotli/tar.gz/refs/tags/v1.2.1' '98d35d11a78dc453aebb7d10c3748f3f73ff78c8267c0dc697b8631f67bf7e8f'
$lz4 = Get-PanZipDependency 'lz4-1.12.0.tar.gz' 'https://codeload.github.com/lz4/lz4/tar.gz/refs/tags/v1.12.0' '90da509d3f0e5d4c6457ab1046a32c986a8e0785ab899086df1cffbcc2220954'
$json = Get-PanZipDependency 'yyjson-0.13.0.tar.gz' 'https://codeload.github.com/ibireme/yyjson/tar.gz/refs/tags/0.13.0' '34e0f62a2bc11ab20d601e8ca1cc2b2079503aa45119a19133d89d19b94a0fae'
# 只解出 x64 所需工具和库，避免给 Win7 引入额外的 UCRT 安装要求。
foreach ($part in 'bin','include','lib','x86_64-w64-mingw32','LICENSE.TXT') {
    Expand-PanZipDependency $compiler $build "llvm-mingw-20261215-msvcrt-x86_64/$part"
}
Expand-PanZipDependency $library $build 'libdeflate-1.27'
Expand-PanZipDependency $brotli $build 'brotli-1.2.1'
Expand-PanZipDependency $lz4 $build 'lz4-1.12.0'
Expand-PanZipDependency $json $build 'yyjson-0.13.0'
$source = Get-PanZipDependency '7z2606-src.tar.xz' 'https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz' 'a4e374c8f864f51df48c2cfd0e1413ec3b2ea030deae852d6a655402ebb61ac4'
& "$PSScriptRoot/build_7zip.ps1" -Source $source -Runtime $runtime
