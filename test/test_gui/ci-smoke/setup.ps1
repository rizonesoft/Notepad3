param([string]$RunDir)

# Notepad3 rewrites its INI on exit even with SaveSettings=0: the redirect targets a copy of the tracked distrib INI.
$config = Join-Path $RunDir 'config'
[void](New-Item -ItemType Directory -Force -Path $config)
Copy-Item -LiteralPath (Join-Path $PSScriptRoot '..\..\config\Notepad3_distrib.ini') -Destination $config
