$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot
$csc=Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
& $csc /nologo /target:winexe /platform:anycpu /optimize+ /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /reference:System.Web.Extensions.dll /reference:System.Core.dll "/out:$root\FunkPTT-Konfiguration.exe" "$PSScriptRoot\Configurator.cs" "$PSScriptRoot\NativeHid.cs"
if($LASTEXITCODE -ne 0){throw 'Build der Konfigurationsanwendung fehlgeschlagen.'}
