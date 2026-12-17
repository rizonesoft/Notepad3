param([string]$RunDir)

# Twenty-one 200-character folders (A..U) put the file path beyond 4100 characters. The \\?\ prefix
# creates them whether or not the system enables long paths.
$dir = [IO.Path]::GetFullPath($RunDir)
foreach ($i in 1..21) { $dir = $dir + '\' + ([string][char](64 + $i) * 200) }
[void][IO.Directory]::CreateDirectory('\\?\' + $dir)
[IO.File]::WriteAllText('\\?\' + $dir + '\long_mru.txt', "long path file`r`n")
[IO.File]::WriteAllText((Join-Path $RunDir 'long-path.txt'), $dir + '\long_mru.txt', [Text.UTF8Encoding]::new($false))
