param([switch]$Hardware)
$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$csc=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$folder=Join-Path $root 'test-results'
New-Item -ItemType Directory -Force $folder | Out-Null
$exe=Join-Path $folder 'TestPortable.exe'
& $csc /nologo /target:exe /main:TestPortable /platform:anycpu /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /reference:System.Web.Extensions.dll /reference:System.Core.dll "/out:$exe" "$PSScriptRoot\Configurator.cs" "$PSScriptRoot\NativeHid.cs" "$PSScriptRoot\TestPortable.cs"
if($LASTEXITCODE -ne 0){throw 'Build des Konfiguratortests fehlgeschlagen.'}
if($Hardware){ & $exe --hardware }else{ & $exe }
if($LASTEXITCODE -ne 0){throw 'Konfiguratortest fehlgeschlagen.'}
