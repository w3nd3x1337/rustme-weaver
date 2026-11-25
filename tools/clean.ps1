$ErrorActionPreference = 'Stop'
$projectRoot = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$prefix = $projectRoot.TrimEnd('\') + '\'
$candidates = @(Get-ChildItem -LiteralPath $projectRoot -Recurse -File -Force | Where-Object {
    $_.Extension -in @('.obj','.pdb','.ilk','.exp','.tlog','.pyc') -or
    $_.Name -eq 'launcher-error.txt' -or
    $_.FullName -eq (Join-Path $projectRoot 'Loader\Acid.Loader.exe') -or
    ($_.FullName.StartsWith((Join-Path $projectRoot 'bin\'), [StringComparison]::OrdinalIgnoreCase) -and
     -not $_.FullName.StartsWith((Join-Path $projectRoot 'bin\FreeCum\Release\'), [StringComparison]::OrdinalIgnoreCase) -and
     $_.Extension -in @('.dll','.exe','.lib'))
})
$removed = @()
foreach ($file in $candidates) {
    $resolved = [IO.Path]::GetFullPath($file.FullName)
    if (-not $resolved.StartsWith($prefix, [StringComparison]::OrdinalIgnoreCase)) { throw "Outside project: $resolved" }
    try {
        Remove-Item -LiteralPath $resolved -Force -ErrorAction Stop
        $removed += [pscustomobject]@{ Path=$resolved.Substring($prefix.Length); Bytes=$file.Length }
    } catch { Write-Warning "Kept busy file: $resolved" }
}
$removed | ConvertTo-Json -Depth 3 | Set-Content -LiteralPath (Join-Path $projectRoot 'cleanup-report.json') -Encoding UTF8
Write-Host ('Removed {0} files, {1:N1} MiB' -f $removed.Count, (($removed | Measure-Object Bytes -Sum).Sum / 1MB))
