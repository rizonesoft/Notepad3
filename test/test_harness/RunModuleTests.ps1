$ErrorActionPreference = 'Stop'

$architectureTests = @(
    'TestEditLexer.ps1'
    'TestEncodingUnit.ps1'
    'TestMuiLanguage.ps1'
    'TestPathLib.ps1'
    'TestHelpers.ps1'
    'TestDlapi.ps1'
    'TestStyles.ps1'
    'TestFindReplace.ps1'
    'TestDialogs.ps1'
    'TestEdit.ps1'
    'TestNotepad3.ps1'
    'TestWebTemplates.ps1'
    'TestFileWatcher.ps1'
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

Write-Host "`nAll module regression tests passed."
