# Restores the user's %APPDATA% INI when the test was killed before its OnExit ran.
param([string]$RunDir)
$appIni = Join-Path $env:APPDATA 'Rizonesoft\Notepad3\Notepad3.ini'
$backup = "$appIni.np3guitest-backup"
if (!(Test-Path -LiteralPath $backup)) { return }
if ((Test-Path -LiteralPath $appIni) -and (Select-String -LiteralPath $appIni -SimpleMatch 'np3guitest-ini-discovery' -Quiet)) {
    Remove-Item -LiteralPath $appIni
}
if (Test-Path -LiteralPath $appIni) {
    Write-Host "  FAIL teardown: $appIni and $backup both exist; resolve by hand" -ForegroundColor Red
} else {
    Move-Item -LiteralPath $backup -Destination $appIni
    Write-Host "  WARN teardown: restored $appIni after an aborted run" -ForegroundColor Yellow
}
