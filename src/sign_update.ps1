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
 $payloads=& "$PSScriptRoot/update_payload.ps1" -File $file
 $utf8=[Text.UTF8Encoding]::new($false,$true)
 $legacy=[IO.Path]::GetFullPath($Output,$PWD.Path)
 foreach($item in $payloads.GetEnumerator()){
  $sig=$signer.SignData($utf8.GetBytes($item.Value),[Security.Cryptography.HashAlgorithmName]::SHA256)
  [IO.File]::WriteAllText([IO.Path]::ChangeExtension($legacy,$item.Key),$item.Value+'|'+[Convert]::ToHexString($sig),$utf8)
 }
} finally {
 $signer.Dispose()
 $key.Dispose()
}
