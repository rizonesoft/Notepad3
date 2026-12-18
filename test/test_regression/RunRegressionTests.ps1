$ErrorActionPreference = 'Stop'

foreach ($test in @('TestCreateDirectory.ps1', 'TestZoomTooltipPosition.ps1')) {
    Write-Host "`n=== $test (x64) ==="
    try {
        & (Join-Path $PSScriptRoot $test)
    } catch {
        throw "$test (x64) failed: $_"
    }
}

Write-Host "`nAll regression tests passed."
