param([string]$RunDir)

# 20000 lines; the bookmarks go on lines 10000 and beyond.
$text = [Text.StringBuilder]::new()
for ($i = 0; $i -lt 20000; $i++) { [void]$text.Append("line $i`n") }
[IO.File]::WriteAllText((Join-Path $RunDir 'big.txt'), $text.ToString(), [Text.UTF8Encoding]::new($false))
