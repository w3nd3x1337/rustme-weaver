param([switch]$Elevated)
$ErrorActionPreference = 'Stop'
try {
    $administrator = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $administrator) {
        if ($Elevated) { throw 'Не получены права администратора.' }
        $arguments = '-NoProfile -ExecutionPolicy Bypass -File "' + $PSCommandPath + '" -Elevated'
        $helper = Start-Process -FilePath (Join-Path $env:WINDIR 'System32\WindowsPowerShell\v1.0\powershell.exe') -ArgumentList $arguments -Verb RunAs -WindowStyle Hidden -Wait -PassThru
        exit $helper.ExitCode
    }
    $loader = Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot 'bin') -Filter Loader.exe -Recurse -File |
        Sort-Object LastWriteTimeUtc -Descending | Select-Object -First 1
    if (-not $loader) { throw 'Не найден bin\…\Loader.exe. Распакуйте скрипты в папку сборки Weaver.' }
    $targets = @()
    foreach ($game in @(Get-Process -Name rustme -ErrorAction SilentlyContinue)) {
        $game.Refresh()
        foreach ($module in @($game.Modules)) {
            if ($module.ModuleName -ieq 'weaver.dll') {
                $targets += [pscustomobject]@{ Process=$game; Library=$module.FileName; Status=(Join-Path (Split-Path -Parent $module.FileName) 'internal-status.json') }
            }
        }
    }
    if (-not $targets.Count) { Write-Output 'Загруженных weaver.dll нет.'; exit 0 }
    $failures = @()
    foreach ($target in $targets) {
        try {
            & $loader.FullName ([string]$target.Process.Id) $target.Library stop
            if ($LASTEXITCODE -ne 0) { throw 'Загрузчик не принял команду остановки.' }
            $deadline = [datetime]::UtcNow.AddSeconds(20)
            $confirmed = $false
            while ([datetime]::UtcNow -lt $deadline) {
                $target.Process.Refresh()
                if ($target.Process.HasExited) { $confirmed=$true; break }
                if (Test-Path -LiteralPath $target.Status) {
                    try {
                        $file = Get-Item -LiteralPath $target.Status
                        $status = Get-Content -LiteralPath $target.Status -Raw | ConvertFrom-Json
                        if ($file.LastWriteTimeUtc -ge $target.Process.StartTime.ToUniversalTime() -and $status.processId -eq $target.Process.Id -and $status.running -eq $false -and $status.error -eq 'stopped') { $confirmed=$true; break }
                    } catch { }
                }
                Start-Sleep -Milliseconds 100
            }
            if (-not $confirmed) { throw 'Нет подтверждения остановки за 20 секунд. См. internal-status.json и internal-log.txt рядом с этой DLL.' }
            Write-Output ('Остановлен Weaver: ' + $target.Library)
        } catch { $failures += ($target.Library + ': ' + $_.Exception.Message) }
    }
    if ($failures.Count) { throw ($failures -join [Environment]::NewLine) }
    Write-Output 'Все найденные версии Weaver остановлены. DLL остаются в памяти до выхода из игры.'
    exit 0
} catch {
    $_.Exception.Message | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'stop-error.txt') -Encoding UTF8
    Write-Error $_.Exception.Message
    exit 1
}
