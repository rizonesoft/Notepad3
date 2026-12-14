param([string]$RunDir)

# Shortcuts hold absolute target paths, so they are created in the run dir.
$shell = New-Object -ComObject WScript.Shell
$link = $shell.CreateShortcut((Join-Path $RunDir 'target.lnk'))
$link.TargetPath = Join-Path $RunDir 'target.txt'
$link.Save()
[void][Runtime.InteropServices.Marshal]::ReleaseComObject($shell)
