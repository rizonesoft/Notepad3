param([string]$RunDir)

# Keys and clicks go only to a Notepad3 started from the run dir, so the baseline build is copied there.
$baseline = Join-Path $PSScriptRoot '..\_baseline_exe\Notepad3.exe'
if (Test-Path -LiteralPath $baseline) {
    $target = Join-Path $RunDir 'baseline'
    New-Item -ItemType Directory -Path $target -Force | Out-Null
    Copy-Item -LiteralPath $baseline -Destination $target
}
