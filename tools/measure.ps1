param(
    [Parameter(Mandatory = $true)][string]$Log
)
# Use the most recent session only. Exclude short samples and transition
# windows which may include the first few frames of a different screen.
$ErrorActionPreference = 'Stop'
$culture = [Globalization.CultureInfo]::InvariantCulture
$rows = [Collections.Generic.List[object]]::new()
$linePattern = 'screen=(\w+) pause=(-?\d+) map=(-?\d+) (?:reasons=\d+ )?elapsed_ms=(\d+) frames=(\d+) native_fps=[\d.]+ wait_ms=([\d.]+) flips=(\d+) blocking_origins=(\d+) converted=(\d+)(?: timer_ms=(\d+))?'
$session = $null
$inactive = $false
$skip = $true
$added = $false
# The worker keeps its file open, including while a live session is sampled.
$path = (Resolve-Path -LiteralPath $Log).Path
$sharing = [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete
$stream = [IO.File]::Open($path, [IO.FileMode]::Open, [IO.FileAccess]::Read, $sharing)
$reader = [IO.StreamReader]::new($stream)
try {
    while ($null -ne ($line = $reader.ReadLine())) {
        if ($line -match 'Starting .* mode=(unlock|observe)\b') {
            $session = $Matches[1]
            $inactive = $false
            $rows.Clear()
            $skip = $true
            $added = $false
        } elseif ($line -match '(?:^|\]\s*)(Inactive:|Stopped\.)') {
            # Older builds could fail before writing a Starting line. Do not
            # attribute the preceding successful session to that failed launch.
            $rows.Clear()
            $inactive = $true
            $skip = $true
            $added = $false
        } elseif ($line -match '(?:^|\]\s*)Active on ') {
            # A resident copy can reattach without a new process.
            $rows.Clear()
            $inactive = $false
            $skip = $true
            $added = $false
        } elseif ($inactive -or !$session) {
            continue
        } elseif ($line -match 'UI -> ') {
            if ($added) { $rows.RemoveAt($rows.Count - 1) }
            $added = $false
            $skip = $true
        } elseif ($line -match $linePattern) {
            $added = $false
            $ms = [long]$Matches[4]
            if (!$skip -and $ms -ge 1900 -and [long]$Matches[5] -gt 0) {
                $rows.Add([pscustomobject]@{
                    Screen = $Matches[1]
                    Ms = $ms
                    Frames = [long]$Matches[5]
                    Wait = [double]::Parse($Matches[6], $culture)
                    Converted = [long]$Matches[9]
                    TimerMs = $(if ($Matches.ContainsKey(10) -and [long]$Matches[10] -gt 0) { [long]$Matches[10] })
                })
                $added = $true
            }
            $skip = $false
        }
    }
} finally {
    $reader.Dispose()
}
if ($inactive) { Write-Host 'Latest session inactive or stopped. No FPS summary.'; return }
if (!$session) { throw 'No session found in this log.' }
Write-Host "Mode $session"
if (!$rows.Count) { Write-Host 'No stable samples yet.' }
foreach ($group in ($rows | Group-Object -Property Screen)) {
    $time = ($group.Group | Measure-Object -Property Ms -Sum).Sum
    $frames = ($group.Group | Measure-Object -Property Frames -Sum).Sum
    $wait = ($group.Group | Measure-Object -Property Wait -Sum).Sum
    # A frozen gameplay timer in early logs cannot measure menu speed.
    $timer = $group.Group | Where-Object { $null -ne $_.TimerMs } | Measure-Object -Property TimerMs -Sum
    [pscustomobject]@{
        Screen = $group.Name
        Samples = $group.Count
        Seconds = [Math]::Round($time / 1000, 2)
        NativeFPS = [Math]::Round(1000 * $frames / $time, 2)
        ClockRatio = $(if ($timer.Count -eq $group.Count) { [Math]::Round($timer.Sum / $time, 4) })
        FrameMs = [Math]::Round($time / $frames, 3)
        WaitMsPerFrame = [Math]::Round($wait / $frames, 3)
        ConvertedWaits = ($group.Group | Measure-Object -Property Converted -Sum).Sum
    }
}
