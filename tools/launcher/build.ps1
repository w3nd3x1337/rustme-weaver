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
            $archive = Join-Path $PSScriptRoot 'previous'
            [IO.Directory]::CreateDirectory($archive) | Out-Null
            $previous = Join-Path $archive ('WeaverLoader-' + [DateTime]::UtcNow.Ticks + '.exe')
            try {
                Move-Item -LiteralPath $output -Destination $previous -ErrorAction Stop
                try { Move-Item -LiteralPath $temporary -Destination $output -ErrorAction Stop }
                catch { Move-Item -LiteralPath $previous -Destination $output -ErrorAction Stop; throw }
                $replaced = $true
            } catch {
                throw ('Не удалось обновить открытый WeaverLoader. Закрой его окно и повтори сборку. ' + $_.Exception.Message)
            }
        }
        Start-Sleep -Milliseconds 300
    }
}
& $output --self-test
if ($LASTEXITCODE -ne 0) { throw 'Проверка лоадера не пройдена' }
