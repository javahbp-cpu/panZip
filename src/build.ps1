param([string]$OutputName="panZip.exe")
$ErrorActionPreference="Stop"
Set-Location (Join-Path $PSScriptRoot '../build')
# 仅打包固定工具链以 DISABLE_RAR=1 重建的 DLL，拒绝原版和过期缓存。
$expectedDLL='FC84B1B14E6E8EC5757E6A14FD33B363F9C17A876D7B0397461BEFA417AB12E3'
if((Get-FileHash -LiteralPath '7zip-26.06-norar/7z.dll' -Algorithm SHA256).Hash -ne $expectedDLL){
 throw 'Unexpected 7z.dll. Rebuild the RAR-free engine with src/prepare.ps1.'
}
$bin=(Get-Item -Path 'llvm-mingw-20261215-msvcrt-x86_64/bin').FullName
# 主程序和内嵌的菜单 DLL 都省略构建时间，便于与独立 CI 构建逐字节核对。
$sections=@('-ffunction-sections','-fdata-sections','-Wl,--gc-sections,--icf=safe,--no-insert-timestamp')
$brotli='brotli-1.2.1'
$includes=@('-Ilibdeflate-1.27',"-I$brotli/c/include",'-Ilz4-1.12.0/lib','-Iyyjson-0.13.0/src')
$sources=@('../src/zip_view.c','libdeflate-1.27/lib/crc32.c','libdeflate-1.27/lib/deflate_compress.c','libdeflate-1.27/lib/deflate_decompress.c',
 'libdeflate-1.27/lib/utils.c','libdeflate-1.27/lib/x86/cpu_features.c','yyjson-0.13.0/src/yyjson.c')
$brotliSources=Get-ChildItem "$brotli/c/common/*.c","$brotli/c/dec/*.c" -File | Select-Object -ExpandProperty FullName
$sources+=$brotliSources
$sources+=@('lz4','lz4frame','lz4hc','xxhash') | ForEach-Object {"lz4-1.12.0/lib/$_.c"}
$buildTime=(Get-Item -LiteralPath $PSCommandPath).LastWriteTimeUtc
$objects=foreach($source in $sources){
 $obj=[IO.Path]::GetFileNameWithoutExtension($source)+'.msvcrt.o'
 # 不能复用旧解码器的同名目标文件，源码包中的时间戳可能早于本地缓存。
 if($source -in $brotliSources){$obj="$brotli-$obj"}
 elseif($source -match '^((?:libdeflate|lz4|yyjson)-[\d.]+)/'){$obj="$($Matches[1])-$obj"}
 if(!(Test-Path $obj) -or (Get-Item $obj).LastWriteTimeUtc -lt $buildTime -or (Get-Item $source).LastWriteTime -gt (Get-Item $obj).LastWriteTime){
  $flags=@(if($source -eq '../src/zip_view.c'){'-fms-extensions'})
  # 让已有的 --gc-sections 也能移除静态库中未引用的编解码函数和表。
  & "$bin/clang.exe" -O3 -ffunction-sections -fdata-sections @flags -D_WIN32_WINNT=0x0601 @includes -c $source -o $obj
  if($LASTEXITCODE){throw "Cannot compile $source"}
 }
 $obj
}
# rcs 会保留本次清单以外的旧成员。每次都从当前目标文件组装静态库。
if(Test-Path -LiteralPath './codecs-msvcrt.a'){Remove-Item -LiteralPath './codecs-msvcrt.a'}
& "$bin/llvm-ar.exe" rcs codecs-msvcrt.a @objects
if($LASTEXITCODE){throw "Cannot archive codecs"}
$licenses=foreach($file in '7zip-26.06-norar/License.txt','libdeflate-1.27/COPYING',"$brotli/LICENSE",'lz4-1.12.0/lib/LICENSE','yyjson-0.13.0/LICENSE'){
 "----- $file -----"
 Get-Content -LiteralPath $file -Raw -Encoding utf8
}
Set-Content -LiteralPath 'licenses.txt' -Value $licenses -Encoding utf8NoBOM
# 单文件版随使用说明附上 GPL 全文，第三方许可仍单独展示。
$helpText=Get-Content -LiteralPath '../使用说明.txt' -Raw -Encoding utf8
$gpl=Get-Content -LiteralPath '../LICENSE' -Raw -Encoding utf8
Set-Content -LiteralPath 'help.txt' -Value ($helpText+"`n【GNU GPL v3】`n`n"+$gpl) -NoNewline -Encoding utf8NoBOM
& "$bin/clang++.exe" -std=c++20 @sections -Oz -Wall -Wextra -Wno-missing-field-initializers -shared -static -D_WIN32_WINNT=0x0601 -DNOMINMAX -DUNICODE -D_UNICODE ../src/shell.cpp ../src/shell.def -o panZipShell.dll -ladvapi32 -lole32 -luuid -lshlwapi '-Wl,--strip-all'
if($LASTEXITCODE){throw "Explorer extension build failed"}
& "$bin/clang.exe" -O2 -static @includes ../src/pack_resources.c codecs-msvcrt.a -o resource-pack.exe
if($LASTEXITCODE){throw 'Resource compressor build failed'}
& ../src/locale/build.ps1
# 从原图标生成等像素的 Win32 图标数据。保留资源 1 供资源管理器使用。
Add-Type -AssemblyName System.Drawing
$ico=[IO.File]::ReadAllBytes((Resolve-Path -LiteralPath '../src/sail.ico'))
$png=[IO.MemoryStream]::new($ico,[BitConverter]::ToInt32($ico,18),[BitConverter]::ToInt32($ico,14),$false)
$bmp=[IO.MemoryStream]::new()
try {
 $image=[Drawing.Bitmap]::new($png)
 try {$image.Save($bmp,[Drawing.Imaging.ImageFormat]::Bmp)} finally {$image.Dispose()}
 $raw=$bmp.ToArray()
} finally {$bmp.Dispose();$png.Dispose()}
if($raw.Length -ne 54+256*256*4 -or [BitConverter]::ToInt32($raw,10) -ne 54 -or
   [BitConverter]::ToInt32($raw,18) -ne 256 -or [BitConverter]::ToInt32($raw,22) -ne 256 -or
   [BitConverter]::ToUInt16($raw,28) -ne 32 -or [BitConverter]::ToInt32($raw,30) -ne 0){throw 'Expected a 256px RGBA icon'}
# BITMAPINFOHEADER 高度包含透明掩码。沿用 BGRA 像素，尾部补全 1 位掩码。
$dib=[byte[]]::new(40+256*256*4+256*32)
[Buffer]::BlockCopy([int[]]@(40,256,512,0x00200001),0,$dib,0,16)
[Buffer]::BlockCopy($raw,54,$dib,40,256*256*4)
[IO.File]::WriteAllBytes((Join-Path $PWD.Path 'startup.dib'),$dib)
foreach($file in '7zip-26.06-norar/Lang/zh-cn.txt','7zip-26.06-norar/Lang/zh-tw.txt','panZipShell.dll','startup.dib','help.txt'){
 & ./resource-pack.exe $file "$([IO.Path]::GetFileName($file)).deflate"
 if($LASTEXITCODE){throw "Cannot compress component $file"}
}
# 兼容引擎的两个前端共用一份字典。普通启动和右键菜单不需要加载它们。
$encoder='7zip-26.06-norar/7z.exe'
if((Get-FileHash -LiteralPath $encoder).Hash -ne 'DC0493429FE28136FCB177A0E77C9875CBB3B0BFF5F2F8EEBA4DF302E98CEF76'){
 throw 'Unexpected 7z.exe. Rebuild the RAR-free engine with src/prepare.ps1.'
}
Push-Location (Split-Path $encoder)
try {
 foreach($file in '7z-tools','7z.dll','7z.sfx'){
  $parts=@(if($file -eq '7z-tools'){'7z.exe','7zG.exe'}else{$file})
  $packed="../$file.7z"
  if(Test-Path -LiteralPath $packed){Remove-Item -LiteralPath $packed}
  & ./7z.exe a -t7z -mx=9 -m0=BCJ -m1=LZMA2:d=4m -ms=on -mmt=1 -mtc=off -mtm=off -mta=off -mhc=off -bso0 -bsp0 $packed @parts
  if($LASTEXITCODE){throw "Cannot pack component $file"}
 }
} finally {Pop-Location}
if(Test-Path '../src/app.rc'){
 & "$bin/windres.exe" -c 65001 -I ../src -I . ../src/app.rc -O coff -o app.res
 if($LASTEXITCODE){throw "resource build failed"}
 $res='app.res'
}
& "$bin/clang++.exe" -std=c++20 @sections -O2 -Wall -Wextra -Wno-missing-field-initializers -municode -mwindows -static -D_WIN32_WINNT=0x0601 -DNOMINMAX -DUNICODE -D_UNICODE @includes ../src/main.cpp codecs-msvcrt.a $res -o "../$OutputName" -lcomctl32 -lcomdlg32 -lgdi32 -lgdiplus -lshell32 -lole32 -luuid -luxtheme -ldwmapi -ladvapi32 -lshlwapi -lwinhttp -lwevtapi -lbcrypt -lcrypt32 -lversion '-Wl,--strip-all'
if($LASTEXITCODE){throw "panZip build failed"}
