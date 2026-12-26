param([string]$OutputName="panZip.exe")
$ErrorActionPreference="Stop"
Set-Location (Join-Path $PSScriptRoot '../build')
# 仅打包固定工具链以 DISABLE_RAR=1 重建的 DLL，拒绝原版和过期缓存。
$expectedDLL='81B7BC75F2657573F91427FE45D59E9EA2CB2783CF769660E6DD38FE92724095'
if((Get-FileHash -LiteralPath '7zip-26.06-norar/7z.dll' -Algorithm SHA256).Hash -ne $expectedDLL){
 throw 'Unexpected 7z.dll. Rebuild the RAR-free engine with src/prepare.ps1.'
}
$bin=(Get-Item -Path 'llvm-mingw-20261215-msvcrt-x86_64/bin').FullName
$sections=@('-ffunction-sections','-fdata-sections','-Wl,--gc-sections,--icf=safe')
$includes=@('-Ilibdeflate-1.25','-Ibrotli-1.2.0/c/include','-Ilz4-1.10.0/lib','-Iyyjson-0.12.0/src')
$sources=@('../src/zip_view.c','libdeflate-1.25/lib/crc32.c','libdeflate-1.25/lib/deflate_compress.c','libdeflate-1.25/lib/deflate_decompress.c',
 'libdeflate-1.25/lib/utils.c','libdeflate-1.25/lib/x86/cpu_features.c','yyjson-0.12.0/src/yyjson.c')
$sources+=Get-ChildItem 'brotli-1.2.0/c/common/*.c','brotli-1.2.0/c/dec/*.c' -File | Select-Object -ExpandProperty FullName
$sources+=@('lz4','lz4frame','lz4hc','xxhash') | ForEach-Object {"lz4-1.10.0/lib/$_.c"}
$objects=foreach($source in $sources){
 $obj=[IO.Path]::GetFileNameWithoutExtension($source)+'.msvcrt.o'
 if(!(Test-Path $obj) -or (Get-Item $source).LastWriteTime -gt (Get-Item $obj).LastWriteTime){
  $flags=@(if($source -eq '../src/zip_view.c'){'-fms-extensions'})
  & "$bin/clang.exe" -O3 @flags -D_WIN32_WINNT=0x0601 @includes -c $source -o $obj
  if($LASTEXITCODE){throw "Cannot compile $source"}
 }
 $obj
}
& "$bin/llvm-ar.exe" rcs codecs-msvcrt.a @objects
if($LASTEXITCODE){throw "Cannot archive codecs"}
$licenses=foreach($file in '7zip-26.06-norar/License.txt','libdeflate-1.25/COPYING','brotli-1.2.0/LICENSE','lz4-1.10.0/lib/LICENSE','yyjson-0.12.0/LICENSE'){
 "----- $file -----"
 Get-Content -LiteralPath $file -Raw -Encoding utf8
}
Set-Content -LiteralPath 'licenses.txt' -Value $licenses -Encoding utf8NoBOM
# 单文件版随使用说明附上 GPL 全文，第三方许可仍单独展示。
$helpText=Get-Content -LiteralPath '../使用说明.txt' -Raw -Encoding utf8
$gpl=Get-Content -LiteralPath '../LICENSE' -Raw -Encoding utf8
Set-Content -LiteralPath 'help.txt' -Value ($helpText+"`n"+$gpl) -NoNewline -Encoding utf8NoBOM
& "$bin/clang++.exe" -std=c++20 @sections -O2 -Wall -Wextra -Wno-missing-field-initializers -shared -static -D_WIN32_WINNT=0x0601 -DNOMINMAX -DUNICODE -D_UNICODE ../src/shell.cpp ../src/shell.def -o panZipShell.dll -ladvapi32 -lole32 -luuid -lshlwapi '-Wl,--strip-all'
if($LASTEXITCODE){throw "Explorer extension build failed"}
& "$bin/clang.exe" -O2 -static @includes ../src/pack_resources.c codecs-msvcrt.a -o resource-pack.exe
if($LASTEXITCODE){throw 'Resource compressor build failed'}
foreach($file in '7z.exe','7z.dll','7zG.exe','7z.sfx','panZipShell.dll'){
 $source=if($file -eq 'panZipShell.dll'){$file}else{"7zip-26.06-norar/$file"}
 & ./resource-pack.exe $source "$file.deflate"
 if($LASTEXITCODE){throw "Cannot compress component $file"}
}
if(Test-Path '../src/app.rc'){
 & "$bin/windres.exe" -c 65001 -I ../src ../src/app.rc -O coff -o app.res
 if($LASTEXITCODE){throw "resource build failed"}
 $res='app.res'
}
& "$bin/clang++.exe" -std=c++20 @sections -O2 -Wall -Wextra -Wno-missing-field-initializers -municode -mwindows -static -D_WIN32_WINNT=0x0601 -DNOMINMAX -DUNICODE -D_UNICODE @includes ../src/main.cpp codecs-msvcrt.a $res -o "../$OutputName" -lcomctl32 -lcomdlg32 -lgdi32 -lgdiplus -lshell32 -lole32 -luuid -luxtheme -ldwmapi -ladvapi32 -lshlwapi -lwinhttp -lwevtapi -lbcrypt -lcrypt32 -lversion '-Wl,--strip-all'
if($LASTEXITCODE){throw "panZip build failed"}
