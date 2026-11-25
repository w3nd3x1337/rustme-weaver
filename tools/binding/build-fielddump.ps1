param([string]$OutputPath = (Join-Path $PSScriptRoot 'FieldDump.exe'))
$ErrorActionPreference = 'Stop'
$OutputPath = [IO.Path]::GetFullPath($OutputPath)
[IO.Directory]::CreateDirectory((Split-Path $OutputPath)) | Out-Null
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
if (-not (Test-Path -LiteralPath $compiler)) { throw 'Не найден компилятор .NET Framework 4 x64.' }
& $compiler /nologo /target:exe /platform:x64 /optimize+ /utf8output /codepage:65001 /reference:System.Web.Extensions.dll ('/out:' + $OutputPath) (Join-Path $PSScriptRoot 'FieldDump.cs') (Join-Path $PSScriptRoot 'MethodDump.cs')
if ($LASTEXITCODE -ne 0) { throw 'Ошибка компиляции FieldDump.' }
Write-Output 'FieldDump.exe собран.'

& $OutputPath --self-test-methods
if ($LASTEXITCODE -ne 0) { throw 'Проверка парсера методов не пройдена.' }
