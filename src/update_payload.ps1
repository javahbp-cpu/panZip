# 只生成待签名文本。正式签名和离线测试共用数据校验，不接触任何密钥。
param([Parameter(Mandatory)][IO.FileInfo]$File)
$ErrorActionPreference='Stop'
$version=$File.VersionInfo.FileVersion
$hash=(Get-FileHash -LiteralPath $File.FullName -Algorithm SHA256).Hash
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
$catalog=$utf8.GetString([IO.File]::ReadAllBytes("$PSScriptRoot/locale/messages.json")) | ConvertFrom-Json -AsHashtable
if(($catalog.languages -join ',') -cne 'zh-CN,zh-TW,en,ja,ko,de,fr,es,pt-BR,ru'){throw 'Unexpected language order'}
$rows=@(foreach($note in $notes){
 $matchesForNote=@($catalog.messages.Where({$_.Item(0) -ceq $note}))
 if($matchesForNote.Count -ne 1 -or $matchesForNote[0].Count -ne 10){throw "请补齐更新说明的翻译：$note"}
 ,$matchesForNote[0]
})
$groups=foreach($i in 1..9){
 $translated=foreach($row in $rows){
  $text=$row[$i]
  if($text -isnot [string] -or !$text.Length -or $text.Length -gt 128 -or $text.Trim() -cne $text -or $text -match '[|\p{Cc}\u200B-\u200F\u2028-\u202E\u2066-\u2069\uFEFF]'){throw "请检查 $($catalog.languages[$i]) 更新说明"}
  $text
 }
 $translated -join [char]10
}
$base="$version|$($file.Length)|$hash"
$details=$base+'|'+($notes -join [char]10)
[ordered]@{
 'update'="FengZip-Windows-x64-v1|$base"
 'v2.update'="panZip-Windows-x64-v2|$details"
 'v3.update'="panZip-Windows-x64-v3|$details|"+($groups -join '|')
}
