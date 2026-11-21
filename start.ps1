param([switch]$Stop, [switch]$Elevated)
$ErrorActionPreference = 'Stop'
if ($Stop) {
    & (Join-Path $PSScriptRoot 'stop.ps1') -Elevated:$Elevated
    exit $LASTEXITCODE
}
try {
    if (-not ('WeaverGameWindow' -as [type])) {
        Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
public static class WeaverGameWindow {
    private delegate bool EnumProc(IntPtr window, IntPtr parameter);
    [DllImport("user32.dll")] private static extern bool EnumWindows(EnumProc callback, IntPtr parameter);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr window, out uint processId);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] private static extern int GetWindowText(IntPtr window, StringBuilder text, int length);
    [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr window);
    public static int[] Find(string title) {
        var found = new List<int>();
        EnumWindows(delegate(IntPtr window, IntPtr parameter) {
            if (!IsWindowVisible(window)) return true;
            var text = new StringBuilder(512);
            GetWindowText(window, text, text.Capacity);
            if (!string.Equals(text.ToString(), title, StringComparison.Ordinal)) return true;
            uint processId;
            GetWindowThreadProcessId(window, out processId);
            int id = unchecked((int)processId);
            if (!found.Contains(id)) found.Add(id);
            return true;
        }, IntPtr.Zero);
        return found.ToArray();
    }
}
'@
    }
    $gameWindowIds = @([WeaverGameWindow]::Find('RustMe Client'))
    if ($gameWindowIds.Count -ne 1) { throw 'Запустите игру RustMe и войдите в мир. Нужен ровно один RustMe Client.' }
    $gameProcess = Get-Process -Id $gameWindowIds[0] -ErrorAction Stop
    $administrator = ([Security.Principal.WindowsPrincipal][Security.Principal.WindowsIdentity]::GetCurrent()).IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)
    if (-not $administrator) {
        if ($Elevated) { throw 'Не получены права администратора.' }
        $arguments = '-NoProfile -ExecutionPolicy Bypass -File "' + $PSCommandPath + '" -Elevated'
        if ($Stop) { $arguments += ' -Stop' }
        $helper = Start-Process -FilePath (Join-Path $env:WINDIR 'System32\WindowsPowerShell\v1.0\powershell.exe') -ArgumentList $arguments -Verb RunAs -WindowStyle Hidden -Wait -PassThru
        exit $helper.ExitCode
    }
    $runtimeRoot = Join-Path $PSScriptRoot 'bin\PressModules20261121\Release'
    $loader = Join-Path $runtimeRoot 'Loader.exe'
    $library = Join-Path $runtimeRoot 'weaver.dll'
    foreach ($requiredFile in @($loader, $library)) {
        if (-not (Test-Path -LiteralPath $requiredFile)) { throw "Не найден файл: $requiredFile. Выполните build.cmd." }
    }
    if (-not $Stop) {
        foreach ($legacyRelative in @('bin\Freecam20261120\Release','bin\HudAim\Release','bin\ItemESP20261120\Release','bin\Aim20261120\Release','bin\Update20261120r2\Release','bin\Update20261120b\Release','bin\Update20261120\Release','bin\Prediction\Release','bin\Fixes\Release','bin\Modules\Release','bin\ESP\Release','bin\Lunaris\Release','bin\Release')) {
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
        $bindingResult = Start-Process -FilePath $binder -ArgumentList '--bind' -WindowStyle Hidden -Wait -PassThru -RedirectStandardOutput (Join-Path $runtimeRoot 'binding-session.json') -RedirectStandardError (Join-Path $runtimeRoot 'binding-error.txt')
        if ($bindingResult.ExitCode -ne 0) { throw 'Не удалось найти метаданные. См. binding-error.txt и tools\binding\binding-log.txt.' }
        $sessionConfig = Get-Content -LiteralPath (Join-Path $runtimeRoot 'binding-session.json') -Raw -Encoding UTF8 | ConvertFrom-Json
        if ($sessionConfig.processId -ne $gameProcess.Id -or [string]$sessionConfig.processStartUtcTicks -ne [string]$gameProcess.StartTime.ToUniversalTime().Ticks) { throw 'Игра перезапущена во время поиска. Повторите запуск.' }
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
