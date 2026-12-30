#Requires -Version 7.0
param([Parameter(Mandatory)][string]$Source, [Parameter(Mandatory)][string]$Runtime)
$ErrorActionPreference = 'Stop'
$build = (Resolve-Path (Join-Path $PSScriptRoot '../build')).Path
$bin = Join-Path $build 'llvm-mingw-20261215-msvcrt-x86_64/bin'
$engine = Join-Path $build '7zip-26.06-norar'
$work = Join-Path $build ('7z-src-' + [guid]::NewGuid().ToString('N'))
$oldPath = $env:PATH
New-Item -ItemType Directory -Path $work | Out-Null
try {
    # 每次使用干净的源目录。受限源码不解包，处理器、解码器和加密模块均不参与链接。
    & tar.exe -xf $Source -C $work --exclude 'CPP/7zip/Compress/Rar*' CPP C
    if ($LASTEXITCODE -or (Get-ChildItem "$work/CPP/7zip/Compress/Rar*")) { throw 'Unexpected 7-Zip sources' }
    # LPAC 中默认代码页可能与主程序不同。只调整默认 ANSI/OEM 转换，保留显式编码。
    $common = Join-Path $work 'CPP/Common'
    Copy-Item -LiteralPath "$PSScriptRoot/decode_codepage.hpp" -Destination $common
    $file = Join-Path $common 'StringConvert.cpp'
    $code = Get-Content -LiteralPath $file -Raw -Encoding utf8
    $code = $code.Replace('#include "StringConvert.h"', "#include `"StringConvert.h`"`n#include `"decode_codepage.hpp`"")
    foreach ($fn in 'MultiByteToUnicodeString2','UnicodeStringToMultiByte2') {
        $definition = [regex]("(?m)^(?:static )?void " + $fn + '\([^\n]*UINT codePage[^\n]*\r?\n\{')
        if (!$definition.IsMatch($code)) { throw "Unknown 7-Zip source layout for $fn" }
        $code = $definition.Replace($code, ('$0' + "`n  codePage = panZipLocale::resolve(codePage);"), 1)
    }
    Set-Content -LiteralPath $file -Value $code -NoNewline -Encoding utf8NoBOM
    $env:PATH = "$bin;$oldPath"
    Push-Location "$work/CPP/7zip/Bundles/Format7zF"
    try {
        $jobs = [Math]::Min(8, [Environment]::ProcessorCount)
        $flags = @('DISABLE_RAR=1','CC=clang','CXX=clang++','IS_X64=1','IS_MINGW=1','CC_SHARED=',
            'LDFLAGS=-shared ../../Archive/Archive2.def -static -Wl,--strip-all,--no-insert-timestamp',
            'CFLAGS_WARN_WALL=-D_WIN32_WINNT=0x0601 -Wno-unused-command-line-argument')
        & "$bin/mingw32-make.exe" "-j$jobs" -f makefile.gcc @flags > $null
        if ($LASTEXITCODE -or (Get-ChildItem '_o/Rar*.o')) { throw '7-Zip build without RAR failed' }
        Copy-Item -LiteralPath '_o/7z.dll' -Destination $work
    } finally { Pop-Location }

    # 仅复用发行包中的前端、SFX、语言文件和适用声明。绝不从发行包提取 DLL。
    $members = @('7z.exe','7zG.exe','7z.sfx','Lang/zh-cn.txt','Lang/zh-tw.txt','License.txt')
    & tar.exe -xf $Runtime -C $work @members
    if ($LASTEXITCODE) { throw 'Cannot extract 7-Zip frontends' }
    $license = Get-Content -LiteralPath "$work/License.txt" -Raw
    $start = $license.IndexOf('GNU LGPL information')
    $end = $license.IndexOf('unRAR license restriction', $start)
    if ($start -lt 0 -or $end -le $start) { throw 'Unknown upstream license layout' }
    $notice = @"
7-Zip Copyright (C) 1999-2026 Igor Pavlov.
7z.dll built by panZip from 7-Zip 26.06 with DISABLE_RAR=1 (GNU LGPL and BSD terms below).
panZip modification: use the host ANSI/OEM code pages for legacy conversions inside the decoder sandbox.
7z.exe, 7zG.exe, 7z.sfx and translations are unmodified (GNU LGPL).
Source: https://github.com/ip7z/7zip/releases/download/26.06/7z2606-src.tar.xz
Build instructions: https://github.com/javahbp-cpu/panZip/blob/main/src/build_7zip.ps1

$($license.Substring($start, $end - $start).TrimEnd())
"@
    Set-Content -LiteralPath "$work/License.txt" -Value $notice -Encoding utf8NoBOM
    $formats = & "$work/7z.exe" i | Out-String
    if ($LASTEXITCODE -or $formats -match '\bRar5?\b' -or $formats -notmatch '\s7z\s+7z\s' -or $formats -notmatch '\szip\s+zip\s') {
        throw 'Unexpected 7-Zip formats'
    }
    [void][IO.Directory]::CreateDirectory("$engine/Lang")
    foreach ($member in ($members + '7z.dll')) {
        Copy-Item -LiteralPath "$work/$member" -Destination "$engine/$member" -Force
    }
    Write-Host "7-Zip built without RAR: $((Get-FileHash "$engine/7z.dll").Hash)"
} finally {
    $env:PATH = $oldPath
    if ((Resolve-Path -LiteralPath $work).Path -eq $work -and (Split-Path $work) -eq $build) {
        Remove-Item -LiteralPath $work -Recurse -Force
    }
}
