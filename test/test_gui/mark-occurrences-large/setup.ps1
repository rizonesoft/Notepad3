param([string]$RunDir)
# 120000 lines (about 6 MB); "needle" on every line i with i % 1200 == 600: 100 matches, the last on line 119400.
$sb = [Text.StringBuilder]::new()
for ($i = 0; $i -lt 120000; $i++) {
    if ($i % 1200 -eq 600) { [void]$sb.Append("line $i the needle is here`n") }
    else { [void]$sb.Append("line $i lorem ipsum dolor sit amet consectetur needles`n") }
}
[IO.File]::WriteAllText((Join-Path $RunDir 'large.txt'), $sb.ToString(), [Text.UTF8Encoding]::new($false))
