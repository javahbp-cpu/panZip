$ErrorActionPreference="Stop"
Set-Location (Join-Path $PSScriptRoot '../build')
$bin=(Get-Item -Path 'llvm-mingw-*/bin').FullName
& "$bin/clang++.exe" -std=c++20 -O1 -Wall -Wextra -Wno-missing-field-initializers -municode -static -D_WIN32_WINNT=0x0A00 -DNOMINMAX -DUNICODE -D_UNICODE '-Ilibdeflate-1.25' ../src/test_pro.cpp deflate_decompress.o crc32.o utils.o cpu_features.o -o v11/pro.exe -lcomctl32 -lcomdlg32 -lgdi32 -lgdiplus -lshell32 -lole32 -luuid -luxtheme -ldwmapi -ladvapi32 -lshlwapi
if($LASTEXITCODE){throw "Build failed"}
& ./v11/pro.exe (Resolve-Path ..).Path
if($LASTEXITCODE){throw "Test failed"}
