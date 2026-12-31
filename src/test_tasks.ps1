param([switch]$ListOnly)
$ErrorActionPreference="Stop"
Set-Location (Join-Path $PSScriptRoot '../build')
$bin=(Get-Item 'llvm-mingw-20261215-msvcrt-x86_64/bin').FullName
& "$bin/clang++.exe" -std=c++20 -O1 -Wall -Wextra -Wno-missing-field-initializers -municode -static -D_WIN32_WINNT=0x0601 -DNOMINMAX -DUNICODE -D_UNICODE '-Ilibdeflate-1.27' '-Ibrotli-1.2.1/c/include' '-Ilz4-1.12.0/lib' '-Iyyjson-0.13.0/src' ../src/test_tasks.cpp codecs-msvcrt.a app.res -o test_tasks.exe -lcomctl32 -lcomdlg32 -lgdi32 -lgdiplus -lshell32 -lole32 -luuid -luxtheme -ldwmapi -ladvapi32 -lshlwapi -lwinhttp -lwevtapi -lbcrypt -lcrypt32 -lversion -lws2_32
if($LASTEXITCODE){throw 'smoke build failed'}
if ($ListOnly) { ./test_tasks.exe --list-only } else { ./test_tasks.exe }
if($LASTEXITCODE){throw "Task dialog tests failed"}
