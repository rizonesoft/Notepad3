param([string]$RunDir)

# 32 recent files (the MRU maximum) and 300 favorites, with several extensions so their icons differ.
$extensions = '.txt', '.ini', '.cmd', '.xml', '.ps1', '.reg', '.bat', '.json'
$mru = Join-Path $RunDir 'mru'
$favorites = Join-Path $RunDir 'Favorites'
[void](New-Item -ItemType Directory -Force -Path $mru, $favorites)

$section = [Text.StringBuilder]::new("[Recent Files]`r`n")
for ($i = 1; $i -le 32; $i++) {
    $file = Join-Path $mru ('recent{0:D2}{1}' -f $i, $extensions[$i % $extensions.Count])
    Set-Content -LiteralPath $file -Value "recent $i" -Encoding ascii
    [void]$section.Append(('{0:D2}={1}' -f $i, $file) + "`r`n")
}
for ($i = 1; $i -le 300; $i++) {
    $file = Join-Path $favorites ('favorite{0:D3}{1}' -f $i, $extensions[$i % $extensions.Count])
    Set-Content -LiteralPath $file -Value "favorite $i" -Encoding ascii
}
[IO.File]::AppendAllText((Join-Path $RunDir 'settings.ini'), $section.ToString(), [Text.UTF8Encoding]::new($false))
