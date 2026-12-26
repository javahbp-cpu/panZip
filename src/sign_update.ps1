# 仅发布者需要。签名密钥保存在当前用户的 Windows CNG 密钥存储中。
param(
 [string]$Exe = (Join-Path $PSScriptRoot '../panZip.exe'),
 [string]$Output = (Join-Path $PSScriptRoot '../build/panZip.update')
)
$ErrorActionPreference='Stop'
$keyName='FengZip.Release.v1'
if(![Security.Cryptography.CngKey]::Exists($keyName)){throw '缺少 panZip 的更新签名密钥。'}
$key=[Security.Cryptography.CngKey]::Open($keyName)
$signer=[Security.Cryptography.ECDsaCng]::new($key)
try {
 $public=[Convert]::ToHexString($key.Export([Security.Cryptography.CngKeyBlobFormat]::EccPublicBlob))
 if(!(Get-Content (Join-Path $PSScriptRoot 'update_key.hpp') -Raw).Contains($public)){throw '签名密钥与程序内置公钥不匹配。'}
 $file=Get-Item -LiteralPath $Exe
 $version=$file.VersionInfo.FileVersion
 if($file.VersionInfo.ProductName -cne 'panZip' -or $version -notmatch '^\d+\.\d+\.\d+$'){throw '请检查程序名称和版本资源。'}
 $hash=(Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash
 # 同一份短说明供更新前的提示和更新后的“关于”使用，拒绝签署与 EXE 不一致的文本。
 $utf8=[Text.UTF8Encoding]::new($false,$true)
 $raw=[IO.File]::ReadAllBytes((Join-Path $PSScriptRoot 'update_notes.txt'))
 $lines=$utf8.GetString($raw).Split([char]10)
 if($lines.Count -lt 3 -or $lines.Count -gt 5 -or $lines[0] -cne $version -or $lines[-1] -ne ''){throw '请核对 update_notes.txt 的版本号、1 至 3 条说明和末尾换行。'}
 $notes=$lines[1..($lines.Count-2)]
 foreach($line in $notes){
  if(!$line.Length -or $line.Length -gt 36 -or $line.Trim() -cne $line -or $line -match '[|\p{Cc}\u200B-\u200F\u2028-\u202E\u2066-\u2069\uFEFF]'){throw '每条说明限 1 至 36 个字符，不能包含竖线或控制字符。'}
 }
 $binary=[Text.Encoding]::Latin1.GetString([IO.File]::ReadAllBytes($file.FullName))
 if(!$binary.Contains([Text.Encoding]::Latin1.GetString($raw))){throw '更新说明与内置版本不一致，请重新编译。'}
 $legacy=[IO.Path]::GetFullPath($Output,$PWD.Path)
 $detailed=[IO.Path]::ChangeExtension($legacy,'v2.update')
 $payload="FengZip-Windows-x64-v1|$version|$($file.Length)|$hash"
 $payload2="panZip-Windows-x64-v2|$version|$($file.Length)|$hash|"+($notes -join [char]10)
 $sig=$signer.SignData($utf8.GetBytes($payload),[Security.Cryptography.HashAlgorithmName]::SHA256)
 $sig2=$signer.SignData($utf8.GetBytes($payload2),[Security.Cryptography.HashAlgorithmName]::SHA256)
 [IO.File]::WriteAllText($legacy,$payload+'|'+[Convert]::ToHexString($sig),$utf8)
 [IO.File]::WriteAllText($detailed,$payload2+'|'+[Convert]::ToHexString($sig2),$utf8)
} finally {
 $signer.Dispose()
 $key.Dispose()
}
