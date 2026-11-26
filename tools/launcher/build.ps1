$ErrorActionPreference = 'Stop'
$launcherRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..\..'))
$output = Join-Path $launcherRoot 'WeaverLoader.exe'
$temporary = Join-Path $launcherRoot 'WeaverLoader.new.exe'
$compiler = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319\csc.exe'
& $compiler /nologo /target:exe /platform:x64 /optimize+ /utf8output /codepage:65001 /reference:System.Web.Extensions.dll ('/out:' + $temporary) (Join-Path $PSScriptRoot 'WeaverLauncher.cs')
if ($LASTEXITCODE -ne 0) {
    Remove-Item -LiteralPath $temporary -Force -ErrorAction SilentlyContinue
    throw 'Ошибка сборки WeaverLoader.exe'
}
$replaced = $false
for ($attempt = 0; $attempt -lt 10 -and -not $replaced; $attempt++) {
    try {
        Move-Item -LiteralPath $temporary -Destination $output -Force -ErrorAction Stop
        $replaced = $true
    } catch {
        if ($attempt -eq 9) {
            throw ('Не удалось заменить WeaverLoader.exe: файл занят. Закрой запущенный WeaverLoader и повтори. ' + $_.Exception.Message)
        }
        Start-Sleep -Milliseconds 300
    }
}
& $output --self-test
if ($LASTEXITCODE -ne 0) { throw 'Проверка лоадера не пройдена' }
