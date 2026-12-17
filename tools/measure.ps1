param(
    [Parameter(Mandatory = $true)][string]$Log
)
# Use the most recent session only. Exclude short samples and transition
# windows which may include the first few frames of a different screen.
$ErrorActionPreference = 'Stop'
$culture = [Globalization.CultureInfo]::InvariantCulture
$rows = [Collections.Generic.List[object]]::new()
$linePattern = 'screen=(\w+) pause=(-?\d+) map=(-?\d+) (?:reasons=\d+ )?elapsed_ms=(\d+) frames=(\d+) native_fps=[\d.]+ wait_ms=([\d.]+) flips=(\d+) blocking_origins=(\d+) converted=(\d+)'
$session = $null
$skip = $true
$added = $false
foreach ($line in [IO.File]::ReadLines((Resolve-Path -LiteralPath $Log).Path)) {
    if ($line -match 'Starting .* mode=(unlock|observe)') {
        $session = $Matches[1]
        $rows.Clear()
        $skip = $true
        $added = $false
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
            })
            $added = $true
        }
        $skip = $false
    }
}
if (!$session) { throw 'No session found in this log.' }
Write-Host "Mode $session"
if (!$rows.Count) { Write-Host 'No stable samples yet.' }
foreach ($group in ($rows | Group-Object -Property Screen)) {
    $time = ($group.Group | Measure-Object -Property Ms -Sum).Sum
    $frames = ($group.Group | Measure-Object -Property Frames -Sum).Sum
    $wait = ($group.Group | Measure-Object -Property Wait -Sum).Sum
    [pscustomobject]@{
        Screen = $group.Name
        Samples = $group.Count
        Seconds = [Math]::Round($time / 1000, 2)
        NativeFPS = [Math]::Round(1000 * $frames / $time, 2)
        FrameMs = [Math]::Round($time / $frames, 3)
        WaitMsPerFrame = [Math]::Round($wait / $frames, 3)
        ConvertedWaits = ($group.Group | Measure-Object -Property Converted -Sum).Sum
    }
}
