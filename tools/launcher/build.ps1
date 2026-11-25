$ErrorActionPreference = 'Stop'
$launcherRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
& $compiler /nologo /target:exe /platform:x64 /optimize+ /utf8output /codepage:65001 /reference:System.Web.Extensions.dll ('/out:' + (Join-Path $launcherRoot 'WeaverLoader.exe')) (Join-Path $PSScriptRoot 'WeaverLauncher.cs')
if ($LASTEXITCODE -ne 0) { throw 'Ошибка сборки WeaverLoader.exe' }
& (Join-Path $launcherRoot 'WeaverLoader.exe') --self-test
if ($LASTEXITCODE -ne 0) { throw 'Проверка лоадера не пройдена' }
