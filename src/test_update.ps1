param(
 [string]$Exe=(Join-Path $PSScriptRoot '../panZip.exe'),
 [string]$Manifest=(Join-Path $PSScriptRoot '../build/panZip.update'),
 [switch]$Live,
 [switch]$LiveRace,
 [switch]$Legacy,
 [switch]$Ephemeral,
 [ValidatePattern('^\d+\.\d+\.\d+$')][string]$ChannelVersion,
 [ValidatePattern('^\d+\.\d+\.\d+$')][string]$FromVersion
)
$ErrorActionPreference='Stop'
$exePath=(Resolve-Path -LiteralPath $Exe).Path
if($FromVersion -and $Legacy){throw 'Specify either FromVersion or Legacy'}
if($ChannelVersion -and (Get-Item -LiteralPath $exePath).VersionInfo.ProductVersion -ne $ChannelVersion){
 throw 'The supplied EXE does not match ChannelVersion'
}
if($Ephemeral){
 if($Live -or $LiveRace){throw 'Offline fixture only'}
 $payloads=& "$PSScriptRoot/update_payload.ps1" -File (Get-Item -LiteralPath $exePath)
}else{
 $manifestPath=(Resolve-Path -LiteralPath $Manifest).Path
 $detailsPath=(Resolve-Path -LiteralPath ([IO.Path]::ChangeExtension($manifestPath,'v2.update'))).Path
}
Set-Location (Join-Path $PSScriptRoot '../build')
$bin=(Get-Item 'llvm-mingw-20261215-msvcrt-x86_64/bin').FullName
$base=(Get-Location).Path
$dir=Join-Path $base ('test-update-'+[guid]::NewGuid())
New-Item -ItemType Directory -Path $dir | Out-Null
try {
 $source='../src/test_update.cpp'
 if($Ephemeral){
  # 测试程序只信任本轮临时公钥，私钥不落盘。不改工作区或正式程序的公钥。
  $signer=[Security.Cryptography.ECDsaCng]::new(256)
  try{
   $pub=[Convert]::ToHexString($signer.Key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob))
   $source=Join-Path $dir 'test_update.cpp'
   Copy-Item ../src/test_update.cpp,../src/update.hpp -Destination $dir
   [IO.File]::WriteAllText("$dir/update_key.hpp",'constexpr char updateKey[]="'+$pub+'";')
   foreach($item in $payloads.GetEnumerator()){
    $sig=$signer.SignData([Text.Encoding]::UTF8.GetBytes($item.Value),[Security.Cryptography.HashAlgorithmName]::SHA256)
    [IO.File]::WriteAllText("$dir/panZip.$($item.Key)",$item.Value+'|'+[Convert]::ToHexString($sig))
   }
   $manifestPath="$dir/panZip.update"
   $detailsPath="$dir/panZip.v2.update"
  }finally{$signer.Dispose()}
 }
 $fixture=Join-Path $dir '旧版 & test.exe'
 $rc=Join-Path $dir 'old.rc'
 $res=Join-Path $dir 'old.res'
 # 默认模拟上一正式版，Legacy 仍保留仅含中文版本资源的旧程序。
 $oldVersion=if($Legacy){'1.6.0'}elseif($FromVersion){$FromVersion}else{'3.6.0'}
 if([version]$oldVersion -ge [version](Get-Item -LiteralPath $exePath).VersionInfo.ProductVersion){throw 'The update fixture must be older than the signed EXE'}
 Write-Output "Testing update from $oldVersion to $((Get-Item -LiteralPath $exePath).VersionInfo.ProductVersion)"
 $meta=(Get-Content ../src/app.rc -Raw) -replace '(?s)^.*?1 VERSIONINFO','1 VERSIONINFO'
 $meta=$meta -replace '(?m)VERSION [0-9,]+',('VERSION '+$oldVersion.Replace('.',',')+',0')
 $meta=$meta -replace '((?:File|Product)Version", ")[0-9.]+',('${1}'+$oldVersion)
 if($Legacy) {
  $meta=$meta -replace '(?s)  BLOCK "040904b0".*?  BLOCK "080404b0"', '  BLOCK "080404b0"' -replace '0x409,1200','0x804,1200'
 }
 [IO.File]::WriteAllText($rc,$meta,[Text.UTF8Encoding]::new($false))
 & "$bin/windres.exe" -c 65001 -I ../src $rc -O coff -o $res
 if($LASTEXITCODE){throw 'fixture rc'}
 & "$bin/clang++.exe" -std=c++20 -O1 -Wall -Wextra -Wno-missing-field-initializers -municode -static -D_WIN32_WINNT=0x0601 -DNOMINMAX -DUNICODE -D_UNICODE '-Ilibdeflate-1.27' '-Ibrotli-1.2.1/c/include' '-Ilz4-1.12.0/lib' '-Iyyjson-0.13.0/src' '-I../src' $source codecs-msvcrt.a $res -o $fixture -lcomctl32 -lcomdlg32 -lgdi32 -lgdiplus -lshell32 -lole32 -luuid -luxtheme -ldwmapi -ladvapi32 -lshlwapi -lwinhttp -lbcrypt -lcrypt32 -lversion
 if($LASTEXITCODE){throw 'fixture build'}
 $info=(Get-Item -LiteralPath $fixture).VersionInfo
 if(($info.FileMajorPart,$info.FileMinorPart,$info.FileBuildPart -join '.') -ne $oldVersion){throw 'fixture version'}
 $inputFile=Join-Path $dir $(if($Live){'live.update'}elseif($LiveRace){'race.update'}else{'test.update'})
 Copy-Item -LiteralPath $manifestPath -Destination $inputFile
 $expected=(Get-FileHash -LiteralPath $exePath).Hash
 $before=(Get-FileHash -LiteralPath $fixture).Hash
 # 模拟另一个窗口占用原文件，释放后才允许原子替换。
 $lock=[IO.File]::Open($fixture,[IO.FileMode]::Open,[IO.FileAccess]::Read,[IO.FileShare]::Read)
 try {
  $params=@($inputFile,$exePath,$detailsPath)
  if($ChannelVersion){$params+=$ChannelVersion}
  & $fixture @params
  if($LASTEXITCODE){throw 'updater checks'}
  Start-Sleep -Milliseconds 400
  if((Get-FileHash -LiteralPath $fixture).Hash -ne $before){throw 'locked file replaced'}
 } finally {$lock.Dispose()}
 $until=[datetime]::UtcNow.AddSeconds(20)
 # 原子替换时更新进程会短暂持有独占句柄，仅在共享冲突时继续等待。
 while($true){
  try {
   if((Get-FileHash -LiteralPath $fixture -ErrorAction Stop).Hash -eq $expected){break}
  } catch [IO.IOException] {
   if(($_.Exception.HResult -band 0xffff) -ne 32){throw}
  }
  if([datetime]::UtcNow -gt $until){throw 'post-exit replacement failed'}
  Start-Sleep -Milliseconds 150
 }
 if(Get-ChildItem -LiteralPath $dir -Force -Filter '.fengzip-*.exe'){throw 'stale updater'}
 Write-Output 'post-exit upgrade and cleanup PASS'
} finally {
 if((Resolve-Path -LiteralPath $dir).Path -eq $dir -and (Split-Path $dir) -eq $base -and (Split-Path $dir -Leaf) -match '^test-update-[a-f0-9-]{36}$'){
  Remove-Item -LiteralPath $dir -Recurse -Force
 }
}
