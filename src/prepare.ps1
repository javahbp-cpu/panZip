#Requires -Version 7.0
[CmdletBinding()]
param([string]$Cache = (Join-Path $PSScriptRoot '../build'))
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$build = Join-Path $root 'build'
[void][IO.Directory]::CreateDirectory($build)
[void][IO.Directory]::CreateDirectory($Cache)
function Get-FengZipDependency([string]$File, [string]$Url, [string]$Sha256) {
    $path = [IO.Path]::GetFullPath((Join-Path $Cache $File))
    if (!(Test-Path -LiteralPath $path)) {
        Invoke-WebRequest -Uri $Url -OutFile $path
    }
    if ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash -ne $Sha256) {
        throw "SHA256 mismatch: $File"
    }
    return $path
}
function Expand-FengZipDependency([string]$Path, [string]$Destination, [string]$Member) {
    if (Test-Path -LiteralPath (Join-Path $Destination $Member)) {
        Write-Host "Keeping existing $Member"
        return
    }
    & tar.exe -xf $Path -C $Destination $Member
    if ($LASTEXITCODE) { throw "Cannot extract $Member" }
}
$compiler = Get-FengZipDependency 'compiler.zip' 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-ucrt-x86_64.zip' '3a8a99a53ba23f48e8f9c41214e3170a97aeb1b0b7d9dd2eb4e2c514669a2797'
$library = Get-FengZipDependency 'libdeflate.tar.gz' 'https://codeload.github.com/ebiggers/libdeflate/tar.gz/refs/tags/v1.25' 'd11473c1ad4c57d874695e8026865e38b47116bbcb872bfc622ec8f37a86017d'
$runtime = Get-FengZipDependency 'FengZip-1.1-x64.zip' 'https://github.com/javahbp-cpu/FengZip/releases/download/v1.1.0/FengZip-1.1-x64.zip' '995f746657572e2c2fbc27c2fa3692d0b8d3411369bcee6c3bbac73a718e7b4e'
Expand-FengZipDependency $compiler $build 'llvm-mingw-20261215-ucrt-x86_64'
Expand-FengZipDependency $library $build 'libdeflate-1.25'
# 仅恢复配套的引擎与依赖。主程序和 Java 辅助类由 build.ps1 重新编译。
Expand-FengZipDependency $runtime $root 'engine'
