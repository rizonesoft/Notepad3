param([string]$RunDir)
# 350000 lines (about 22 MB); "needle 42" only on line 349900, 100 lines before the end.
$sb = [Text.StringBuilder]::new()
for ($i = 0; $i -lt 350000; $i++) {
    if ($i -eq 349900) { [void]$sb.Append("line $i the needle 42 is here`n") }
    else { [void]$sb.Append("line $i lorem ipsum dolor sit amet consectetur adipiscing elit`n") }
}
[IO.File]::WriteAllText((Join-Path $RunDir 'large.txt'), $sb.ToString(), [Text.UTF8Encoding]::new($false))
