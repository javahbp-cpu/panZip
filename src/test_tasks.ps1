$ErrorActionPreference="Stop"
Set-Location (Join-Path $PSScriptRoot '../build')
$bin=(Get-Item 'llvm-mingw-20261215-msvcrt-x86_64/bin').FullName
& "$bin/clang++.exe" -std=c++20 -O1 -Wall -Wextra -Wno-missing-field-initializers -municode -static -D_WIN32_WINNT=0x0601 -DNOMINMAX -DUNICODE -D_UNICODE '-Ilibdeflate-1.25' '-Ibrotli-1.2.0/c/include' '-Ilz4-1.10.0/lib' '-Iyyjson-0.12.0/src' ../src/test_tasks.cpp codecs-msvcrt.a app.res -o test_tasks.exe -lcomctl32 -lcomdlg32 -lgdi32 -lgdiplus -lshell32 -lole32 -luuid -luxtheme -ldwmapi -ladvapi32 -lshlwapi -lwinhttp -lwevtapi -lbcrypt -lcrypt32 -lversion
if($LASTEXITCODE){throw 'smoke build failed'}
./test_tasks.exe
if($LASTEXITCODE){throw "Task dialog tests failed"}
