param([switch]$Stop, [switch]$Elevated)
$ErrorActionPreference = 'Stop'
if ($Stop) {
    & (Join-Path $PSScriptRoot 'stop.ps1') -Elevated:$Elevated
    exit $LASTEXITCODE
}
try {
    $clients = @(Get-Process -Name rustme -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowTitle -eq 'RustMe Client' })
    if ($clients.Count -ne 1) { throw 'Запустите игру RustMe и войдите в мир. Нужен ровно один RustMe Client.' }
    $gameProcess = $clients[0]
    $administrator = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $administrator) {
        if ($Elevated) { throw 'Не получены права администратора.' }
        $arguments = '-NoProfile -ExecutionPolicy Bypass -File "' + $PSCommandPath + '" -Elevated'
        if ($Stop) { $arguments += ' -Stop' }
        $helper = Start-Process -FilePath (Join-Path $env:WINDIR 'System32\WindowsPowerShell\v1.0\powershell.exe') -ArgumentList $arguments -Verb RunAs -WindowStyle Hidden -Wait -PassThru
        exit $helper.ExitCode
    }
    $runtimeRoot = Join-Path $PSScriptRoot 'bin\Freecam20261120\Release'
    $loader = Join-Path $runtimeRoot 'Loader.exe'
    $library = Join-Path $runtimeRoot 'weaver.dll'
    foreach ($requiredFile in @($loader, $library)) {
        if (-not (Test-Path -LiteralPath $requiredFile)) { throw "Не найден файл: $requiredFile. Выполните build.cmd." }
    }
    if (-not $Stop) {
        foreach ($legacyRelative in @('bin\ItemESP20261120\Release','bin\Aim20261120\Release','bin\Update20261120r2\Release','bin\Update20261120b\Release','bin\Update20261120\Release','bin\Prediction\Release','bin\Fixes\Release','bin\Modules\Release','bin\ESP\Release','bin\Lunaris\Release','bin\Release')) {
            $legacyRoot = Join-Path $PSScriptRoot $legacyRelative
            $legacyLibrary = Join-Path $legacyRoot 'weaver.dll'
            $gameProcess.Refresh()
            $legacyLoaded = @($gameProcess.Modules | Where-Object { $_.FileName -ieq $legacyLibrary })
            if ($legacyLoaded.Count -gt 0 -and (Test-Path -LiteralPath $legacyLibrary)) {
                $newConfig = Join-Path $runtimeRoot 'client.cfg'
                $oldConfig = Join-Path $legacyRoot 'client.cfg'
                if (-not (Test-Path -LiteralPath $newConfig) -and (Test-Path -LiteralPath $oldConfig)) { Copy-Item -LiteralPath $oldConfig -Destination $newConfig }
                & $loader ([string]$gameProcess.Id) $legacyLibrary stop
                if ($LASTEXITCODE -ne 0) { throw 'Не удалось остановить старую версию weaver.' }
                $legacyDeadline = [datetime]::UtcNow.AddSeconds(10)
                $legacyStopped = $false
                while ([datetime]::UtcNow -lt $legacyDeadline) {
                    try {
                        $legacyStatus = Get-Content -LiteralPath (Join-Path $legacyRoot 'internal-status.json') -Raw | ConvertFrom-Json
                        if ($legacyStatus.processId -eq $gameProcess.Id -and -not $legacyStatus.running) { $legacyStopped = $true; break }
                    } catch { }
                    Start-Sleep -Milliseconds 100
                }
                if (-not $legacyStopped) { throw 'Старая версия ещё не остановилась; новая DLL не загружена.' }
            }
        }
        $binder = Join-Path $PSScriptRoot 'tools\binding\RustmeEsp.exe'
        if (-not (Test-Path -LiteralPath $binder)) { & (Join-Path $PSScriptRoot 'tools\binding\build.ps1') }
        $bindingOutput = & $binder --bind 2> (Join-Path $runtimeRoot 'binding-error.txt')
        if ($LASTEXITCODE -ne 0) { throw 'Не удалось найти метаданные. См. binding-error.txt и tools\binding\binding-log.txt.' }
        $sessionConfig = ($bindingOutput -join "`n") | ConvertFrom-Json
        if ($sessionConfig.processId -ne $gameProcess.Id -or [string]$sessionConfig.processStartUtcTicks -ne [string]$gameProcess.StartTime.ToUniversalTime().Ticks) { throw 'Игра перезапущена во время поиска. Повторите запуск.' }
        Copy-Item -LiteralPath (Join-Path $PSScriptRoot 'tools\binding\icons.txt') -Destination (Join-Path $runtimeRoot 'icons.txt')
        $sessionFile = Join-Path $runtimeRoot 'session.json'
        [IO.File]::WriteAllText($sessionFile, ($sessionConfig | ConvertTo-Json -Depth 8), (New-Object Text.UTF8Encoding($false)))
    }
    $statusFile = Join-Path $runtimeRoot 'internal-status.json'
    $previousWrite = if (Test-Path -LiteralPath $statusFile) { (Get-Item -LiteralPath $statusFile).LastWriteTimeUtc } else { [datetime]::MinValue }
    $loaderArguments = @([string]$gameProcess.Id, $library)
    if ($Stop) { $loaderArguments += 'stop' }
    & $loader @loaderArguments
    if ($LASTEXITCODE -ne 0) { throw 'Загрузчик завершился с ошибкой.' }
    $deadline = [datetime]::UtcNow.AddSeconds(12)
    while ([datetime]::UtcNow -lt $deadline) {
        if ((Test-Path -LiteralPath $statusFile) -and (Get-Item -LiteralPath $statusFile).LastWriteTimeUtc -gt $previousWrite) {
            try { $status = Get-Content -LiteralPath $statusFile -Raw | ConvertFrom-Json } catch { Start-Sleep -Milliseconds 100; continue }
            if ($status.processId -eq $gameProcess.Id) {
                if ($Stop -and -not $status.running) { Write-Output 'Внутренний ESP остановлен.'; exit 0 }
                if (-not $Stop -and $status.running -and $status.guiReady -and (-not $status.error -or $status.error -eq 'waiting for world')) { Write-Output 'weaver запущен. Insert: меню. Средняя кнопка: ESP. F10: остановить.'; exit 0 }
                if (-not $Stop -and -not $status.running) { throw 'DLL остановилась. См. internal-log.txt и internal-status.json.' }
            }
        }
        Start-Sleep -Milliseconds 200
    }
    throw 'Не получено подтверждение состояния DLL. См. internal-status.json.'
} catch {
    $_.Exception.Message | Set-Content -LiteralPath (Join-Path $PSScriptRoot 'launcher-error.txt') -Encoding UTF8
    Write-Error $_.Exception.Message
    exit 1
}
