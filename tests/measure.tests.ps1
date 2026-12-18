$ErrorActionPreference = 'Stop'
$tool = Join-Path $PSScriptRoot '..\tools\measure.ps1'
$tempLog = [IO.Path]::GetTempFileName()
function Test-LogSummary([string[]]$Lines, [int]$Expected, [string]$Message) {
    Set-Content -LiteralPath $tempLog -Value $Lines -Encoding ascii
    # Mirror the sharing mode of the ASI while the game is still running.
    $writer = [IO.File]::Open($tempLog, [IO.FileMode]::Append, [IO.FileAccess]::Write, [IO.FileShare]::ReadWrite)
    try {
        $result = @(& $tool -Log $tempLog 6>&1)
    } finally {
        $writer.Dispose()
    }
    $summary = @($result | Where-Object { $_.PSObject.Properties['NativeFPS'] })
    if (($result -join ' ') -notmatch $Message) { throw "Missing $Message" }
    if ($Expected -eq 0) {
        if ($summary.Count) { throw 'Reported stale measurements.' }
    } elseif ($summary.Count -ne 1 -or $summary[0].NativeFPS -ne $Expected -or
              $summary[0].Samples -ne 2 -or $summary[0].Screen -ne 'map') {
        throw 'Incorrect FPS, session or transition handling.'
    }
}
try {
    $old = 'screen=map pause=2 map=2 reasons=1 elapsed_ms=2000 frames=140 native_fps=70.00 wait_ms=2.2 flips=140 blocking_origins=0 converted=140'
    $new = 'screen=map pause=2 map=2 elapsed_ms=2000 frames=60 native_fps=30.00 wait_ms=100 flips=60 blocking_origins=0 converted=0 timer_ms=1998 clock_ratio=0.999'
    $previous = @('Starting TEST mode=unlock', 'UI -> map', $old, $old, $old, $old, 'UI -> other')
    $inactive = '[2026-01-02 03:04:05.000] Inactive: unsupported runtime or modified device table.'
    $stop = 'Stopped. Slot restored=1 wait errors=0'
    $fresh = @('Active on 1.0.2.1.', 'UI -> map', $new, $new, $new, $new, 'UI -> other')
    Test-LogSummary $previous 70 'Mode unlock'
    if ($null -ne (& $tool -Log $tempLog).ClockRatio) { throw 'Legacy log has no timer.' }
    $frozen = $new.Replace('timer_ms=1998 clock_ratio=0.999', 'timer_ms=0 clock_ratio=0.000')
    Test-LogSummary @('Starting TEST mode=unlock', 'UI -> map', $frozen, $frozen, $new, $new, 'UI -> other') 30 'Mode unlock'
    if ($null -ne (& $tool -Log $tempLog).ClockRatio) { throw 'Frozen clock reported as a valid speed.' }
    Test-LogSummary ($previous + $inactive) 0 'inactive'
    Test-LogSummary ($previous + $stop + $old + $old) 0 'inactive'
    Test-LogSummary ($previous + $stop + $fresh) 30 'Mode unlock'
    Test-LogSummary ($previous + $inactive + 'Starting MenuFPSUnlocker v0.1.2 mode=observe timer=continuous' + $fresh) 30 'Mode observe'
    if ((& $tool -Log $tempLog).ClockRatio -ne 0.999) { throw 'Incorrect timer vs wall time ratio.' }
    Test-LogSummary ($previous + 'Starting MenuFPSUnlocker v0.1.2 mode=unlock' + 'Inactive: missing game') 0 'inactive'
    Test-LogSummary ($previous + 'Starting MenuFPSUnlocker v0.1.2 mode=observe') 0 'No stable samples'
    Write-Host 'PASS current and legacy sessions, failures, unload, reactivation and transitions'
} finally {
    Remove-Item -LiteralPath $tempLog
}
