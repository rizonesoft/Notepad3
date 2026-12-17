param([string]$RunDir)
# files\regex-backward\large.txt: 350000 lines (about 22 MB); "needle 42" only on line 349900, 100 lines before the end.
# files\mark-occurrences-large\large.txt: 120000 lines (about 6 MB); "needle" on every line i with i % 1200 == 600:
# 100 matches, the last on line 119400.
function Write-Large([string]$case, [int]$count, [scriptblock]$line) {
    $dir = Join-Path $RunDir "files\$case"
    [void](New-Item -ItemType Directory -Force -Path $dir)
    $sb = [Text.StringBuilder]::new()
    for ($i = 0; $i -lt $count; $i++) { [void]$sb.Append((& $line $i)) }
    [IO.File]::WriteAllText((Join-Path $dir 'large.txt'), $sb.ToString(), [Text.UTF8Encoding]::new($false))
}
Write-Large 'regex-backward' 350000 {
    param($i)
    if ($i -eq 349900) { "line $i the needle 42 is here`n" } else { "line $i lorem ipsum dolor sit amet consectetur adipiscing elit`n" }
}
Write-Large 'mark-occurrences-large' 120000 {
    param($i)
    if ($i % 1200 -eq 600) { "line $i the needle is here`n" } else { "line $i lorem ipsum dolor sit amet consectetur needles`n" }
}
