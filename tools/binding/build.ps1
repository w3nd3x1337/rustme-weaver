$ErrorActionPreference = 'Stop'
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path -LiteralPath $compiler)) { throw 'Не найден компилятор .NET Framework 4 x64.' }
& $compiler /nologo /target:exe /platform:x64 /optimize+ /utf8output /codepage:65001 /reference:System.Windows.Forms.dll /reference:System.Drawing.dll /reference:System.Web.Extensions.dll ('/out:' + (Join-Path $PSScriptRoot 'RustmeEsp.exe')) (Join-Path $PSScriptRoot 'EspClient.cs')
if ($LASTEXITCODE -ne 0) { throw 'Ошибка компиляции.' }
& (Join-Path $PSScriptRoot 'RustmeEsp.exe') --self-test
if ($LASTEXITCODE -ne 0) { throw 'Проверка проекции не пройдена.' }
