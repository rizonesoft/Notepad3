param([string]$RunDir)

# Shortcuts hold absolute target paths, so they are created in the run dir.
$shell = New-Object -ComObject WScript.Shell
$link = $shell.CreateShortcut((Join-Path $RunDir 'docs\link.lnk'))
$link.TargetPath = Join-Path $RunDir 'docs\target.txt'
$link.Save()
$link = $shell.CreateShortcut((Join-Path $RunDir 'docs\direct.lnk'))
$link.TargetPath = Join-Path $RunDir 'tools\marker.cmd'
$link.Save()
[void][Runtime.InteropServices.Marshal]::ReleaseComObject($shell)
