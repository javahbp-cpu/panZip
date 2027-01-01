# 直接打包到已有的 Win32 资源里。运行时只需读取选中的语言，不依赖外部文件。
$ErrorActionPreference='Stop'
$utf8=[Text.UTF8Encoding]::new($false)
$catalog=Get-Content -LiteralPath "$PSScriptRoot/messages.json" -Raw -Encoding UTF8 | ConvertFrom-Json -AsHashtable
if(($catalog.languages -join ',') -cne 'zh-CN,zh-TW,en,ja,ko,de,fr,es,pt-BR,ru'){throw 'Unexpected language order'}
$keys=[Collections.Generic.HashSet[string]]::new([StringComparer]::Ordinal)
[void]$keys.Add('@help')
foreach($row in $catalog.messages){
 if(!$keys.Add($row[0])){throw "Duplicate key: $($row[0])"}
 foreach($text in $row){
  if($text.Contains([char]0)){throw "NUL in $($row[0])"}
  # 仅允许原文使用的时长占位符，避免把译文中的百分号作为额外参数读取。
  if(([regex]::Matches($text,'%\.[12]f|%').Value -join ',') -cne ([regex]::Matches($row[0],'%\.[12]f|%').Value -join ',')){
   throw "Mismatched format: $text"
  }
 }
}
# 221 只存一份原文索引，222 至 230 按完全相同的行序存译文。
$generated=foreach($lang in $catalog.languages){
 $index=[Array]::IndexOf($catalog.languages,$lang)
 $lines=[Text.StringBuilder]::new()
 foreach($row in $catalog.messages){
  if($row.Count -ne $catalog.languages.Count -or !$row[$index]){throw "Missing $lang translation for $($row[0])"}
  [void]$lines.Append($row[$index]).Append([char]0)
 }
 $guide=if(!$index){'@help'}else{Get-Content -LiteralPath "$PSScriptRoot/help/$lang.txt" -Raw -Encoding utf8}
 if(!$guide -or $guide.Contains([char]0)){throw "Invalid guide for $lang"}
 [void]$lines.Append($guide).Append([char]0)
 [IO.File]::WriteAllText((Join-Path $PWD.Path 'locale.bin'),$lines.ToString(),$utf8)
 & ./resource-pack.exe locale.bin "locale-$lang.deflate"
 if($LASTEXITCODE){throw "Cannot compress $lang"}
 "$($index+221) RCDATA ""locale-$lang.deflate"""
}
Set-Content -LiteralPath ./locale.rc -Value $generated -Encoding utf8NoBOM
