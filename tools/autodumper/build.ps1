$ErrorActionPreference = 'Stop'
& (Join-Path $PSScriptRoot '..\binding\build-fielddump.ps1')
if ($LASTEXITCODE -ne 0) { throw 'Ошибка сборки FieldDump.exe' }
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
& $compiler /nologo /target:exe /platform:x64 /optimize+ /utf8output /codepage:65001 ('/out:' + (Join-Path $PSScriptRoot 'AutoDumper.exe')) (Join-Path $PSScriptRoot 'AutoDumper.cs')
if ($LASTEXITCODE -ne 0) { throw 'Ошибка сборки AutoDumper.exe' }
& python (Join-Path $PSScriptRoot 'package_runtime.py')
if ($LASTEXITCODE -ne 0) { throw 'Ошибка упаковки Python' }
Write-Output 'AutoDumper.exe готов.'
