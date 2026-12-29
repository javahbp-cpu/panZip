#Requires -Version 7.0
# The runner needs a clean test account and a previously built panZip.exe.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$stage = Join-Path $root ('build/installer/ci-' + [guid]::NewGuid())
[void][IO.Directory]::CreateDirectory($stage)
function Get-SetupDependency([string]$Name, [string]$Hash, [string[]]$Urls) {
    $file = Join-Path $stage $Name
    foreach ($uri in $Urls) {
        try {
            Invoke-WebRequest -Uri $uri -UserAgent 'curl/8.11.0' -OutFile $file -TimeoutSec 90 -MaximumRetryCount 2
            if ((Get-FileHash -LiteralPath $file).Hash -eq $Hash) { return $file }
            Write-Warning "Checksum mismatch for $Name"
        } catch { Write-Warning $_.Exception.Message }
    }
    throw "Unable to verify $Name"
}
$archive = Get-SetupDependency 'nsis-3.13.zip' 'ba63dffc4410ee89193e1cb5a41989991bd77c61068da17e3156d136b7b0b3d8' @(
    'https://downloads.sourceforge.net/project/nsis/NSIS%203/3.13/nsis-3.13.zip'
    'https://pilotfiber.dl.sourceforge.net/project/nsis/NSIS%203/3.13/nsis-3.13.zip'
    'https://netix.dl.sourceforge.net/project/nsis/NSIS%203/3.13/nsis-3.13.zip'
)
$prior = Get-SetupDependency 'previous-3.3.1.exe' '01044bd09d3197b043b4d5a235b33a35367fa11b6fa830d77592823cdf232525' @(
    'https://github.com/javahbp-cpu/panZip/releases/download/installer-v3.3.1/panZip-3.3.1-x64-Setup.exe'
)
Expand-Archive -LiteralPath $archive -DestinationPath $stage
& (Join-Path $PSScriptRoot 'build.ps1') -MakeNsis (Join-Path $stage 'nsis-3.13/makensis.exe')
$version = (Get-Item -LiteralPath (Join-Path $root 'panZip.exe')).VersionInfo.ProductVersion
$installer = Join-Path $root "build/installer/panZip-$version-x64-Setup.exe"
& (Join-Path $PSScriptRoot 'test_setup.ps1') -Setup $installer -PreviousSetup $prior
