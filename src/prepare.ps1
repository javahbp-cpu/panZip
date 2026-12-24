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
$compiler = Get-FengZipDependency 'compiler-msvcrt.zip' 'https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/llvm-mingw-20261215-msvcrt-x86_64.zip' 'e390be04258b2d8b18d9c62b4cbdca0e91cc590201f4a3ecf0572a14d5c14278'
$library = Get-FengZipDependency 'libdeflate.tar.gz' 'https://codeload.github.com/ebiggers/libdeflate/tar.gz/refs/tags/v1.25' 'd11473c1ad4c57d874695e8026865e38b47116bbcb872bfc622ec8f37a86017d'
$runtime = Get-FengZipDependency '7zip.exe' 'https://github.com/ip7z/7zip/releases/download/26.06/7z2606-x64.exe' '9b697f65ecc2d9b0152f5ee96d72dde522a7827690349d9307935dacf40f42ec'
$brotli = Get-FengZipDependency 'brotli.tar.gz' 'https://codeload.github.com/google/brotli/tar.gz/refs/tags/v1.2.0' '816c96e8e8f193b40151dad7e8ff37b1221d019dbcb9c35cd3fadbfe6477dfec'
$lz4 = Get-FengZipDependency 'lz4.tar.gz' 'https://codeload.github.com/lz4/lz4/tar.gz/refs/tags/v1.10.0' '537512904744b35e232912055ccf8ec66d768639ff3abe5788d90d792ec5f48b'
$json = Get-FengZipDependency 'yyjson.tar.gz' 'https://codeload.github.com/ibireme/yyjson/tar.gz/refs/tags/0.12.0' 'b16246f617b2a136c78d73e5e2647c6f1de1313e46678062985bdcf1f40bb75d'
# 只解出 x64 所需工具和库，避免给 Win7 引入额外的 UCRT 安装要求。
foreach ($part in 'bin','include','lib','x86_64-w64-mingw32','LICENSE.TXT') {
    Expand-FengZipDependency $compiler $build "llvm-mingw-20261215-msvcrt-x86_64/$part"
}
Expand-FengZipDependency $library $build 'libdeflate-1.25'
Expand-FengZipDependency $brotli $build 'brotli-1.2.0'
Expand-FengZipDependency $lz4 $build 'lz4-1.10.0'
Expand-FengZipDependency $json $build 'yyjson-0.12.0'
# 只从官方包解出原版引擎和语言文件，不运行安装程序。
$engine = Join-Path $build '7zip-26.06'
[void][IO.Directory]::CreateDirectory($engine)
foreach ($member in '7z.exe','7z.dll','7zG.exe','7z.sfx','License.txt','Lang/zh-cn.txt','Lang/zh-tw.txt') {
    Expand-FengZipDependency $runtime $engine $member
}
