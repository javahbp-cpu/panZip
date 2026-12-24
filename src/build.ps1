param([string]$OutputName="FengZip.exe")
$ErrorActionPreference="Stop"
Set-Location (Join-Path $PSScriptRoot '../build')
$bin=(Get-Item -Path 'llvm-mingw-*/bin').FullName
$lib='libdeflate-1.25'
& javac -encoding UTF-8 --release 11 -cp '../engine/*' -d ../engine ../src/FengLha.java ../src/FengRead.java
if($LASTEXITCODE){throw "Extra formats build failed"}
if(!(Test-Path 'deflate_decompress.o')){
 & "$bin/clang.exe" -O3 -c "$lib/lib/crc32.c" "$lib/lib/deflate_decompress.c" "$lib/lib/utils.c" "$lib/lib/x86/cpu_features.c"
 if($LASTEXITCODE){throw "libdeflate build failed"}
}
if(Test-Path '../src/app.rc'){
 & "$bin/windres.exe" -c 65001 -I ../src ../src/app.rc -O coff -o app.res
 if($LASTEXITCODE){throw "resource build failed"}
 $res='app.res'
}
& "$bin/clang++.exe" -std=c++20 -O2 -Wall -Wextra -Wno-missing-field-initializers -municode -mwindows -static -D_WIN32_WINNT=0x0A00 -DNOMINMAX -DUNICODE -D_UNICODE "-I$lib" ../src/main.cpp deflate_decompress.o crc32.o utils.o cpu_features.o $res -o "../$OutputName" -lcomctl32 -lcomdlg32 -lgdi32 -lgdiplus -lshell32 -lole32 -luuid -luxtheme -ldwmapi -ladvapi32 -lshlwapi '-Wl,--strip-all'
if($LASTEXITCODE){throw "FengZip build failed"}
