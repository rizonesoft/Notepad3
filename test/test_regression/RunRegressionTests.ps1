$ErrorActionPreference = 'Stop'

$architectureTests = @(
    'TestResample.ps1'
    'TestLexerLayout.ps1'
    'TestEncodingDetection.ps1'
    'TestIniFileLock.ps1'
    'TestSimpleIni.ps1'
    'TestTinyExpr.ps1'
    'TestUchardet.ps1'
)

foreach ($test in $architectureTests) {
    foreach ($architecture in @('x86', 'x64')) {
        Write-Host "`n=== $test ($architecture) ==="
        try {
            & (Join-Path $PSScriptRoot $test) -Architecture $architecture
        } catch {
            throw "$test ($architecture) failed: $_"
        }
    }
}

foreach ($test in @('TestOpenDialogDirectory.ps1', 'TestCreateDirectory.ps1', 'TestLexerDialogSorting.ps1', 'TestZoomTooltipPosition.ps1')) {
    Write-Host "`n=== $test (x64) ==="
    try {
        & (Join-Path $PSScriptRoot $test)
    } catch {
        throw "$test (x64) failed: $_"
    }
}

Write-Host "`nAll regression tests passed."
