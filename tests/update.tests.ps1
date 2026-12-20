param(
    [Parameter(Mandatory)][string]$Plugin,
    [Parameter(Mandatory)][string]$Tests
)
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$root = Join-Path ([IO.Path]::GetTempPath()) ("MenuFPSTest-" + [Guid]::NewGuid().ToString('N'))
$null = [IO.Directory]::CreateDirectory($root)

function Add-FixtureEntry([string]$Name, [byte[]]$Data) {
    $stream = $archive.CreateEntry($Name).Open()
    try { $stream.Write($Data, 0, $Data.Length) }
    finally { $stream.Dispose() }
}

function New-FixtureZip([string]$Name, [byte[]]$Data) {
    $archive = [IO.Compression.ZipFile]::Open((Join-Path $root "$Name.zip"), 'Create')
    try {
        $hash = [BitConverter]::ToString($sha.ComputeHash($Data)).Replace('-', '').ToLowerInvariant()
        if ($Name -eq 'corrupt') { $hash = '0' * 64 }
        if ($Name -ne 'missing') {
            Add-FixtureEntry 'SHA256SUMS.txt' ([Text.Encoding]::ASCII.GetBytes("$hash  MenuFPSUnlocker.asi"))
        }
        Add-FixtureEntry 'MenuFPSUnlocker.asi' $Data
        if ($Name -eq 'duplicate') { Add-FixtureEntry 'MenuFPSUnlocker.asi' $Data }
    } finally { $archive.Dispose() }
}

$sha = [Security.Cryptography.SHA256]::Create()
try {
    $asi = [IO.File]::ReadAllBytes($Plugin)
    foreach ($case in 'good', 'corrupt', 'missing', 'duplicate') { New-FixtureZip $case $asi }
    New-FixtureZip 'badpe' ([byte[]]::new(1024))
    New-FixtureZip 'large' ([byte[]]::new(4MB + 1))
    [IO.File]::WriteAllText((Join-Path $root 'junk.zip'), 'Not a ZIP')
    # A PE overlay makes the fixture distinct while preserving its image mapping.
    [IO.File]::WriteAllBytes((Join-Path $root 'MenuFPSUnlocker.asi'), [byte[]]($asi + 0))
    & $Tests $root
    if ($LASTEXITCODE) { throw "Updater tests failed ($LASTEXITCODE)" }
} finally {
    $sha.Dispose()
    # Only this invocation's files, never subdirectories.
    Get-ChildItem -LiteralPath $root -File | Remove-Item -Force
    Remove-Item -LiteralPath $root
}
