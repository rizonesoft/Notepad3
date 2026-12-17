param([string]$RunDir)
# Each fixture's setup, unchanged, writes into files\<case>; $RunDir inside a block is that folder.

# --- encoding-load
& {
    param([string]$RunDir)
    # Files for encoding detection on load. .NET Core needs the code-page provider for Windows-1251.
    if ('System.Text.CodePagesEncodingProvider' -as [type]) { [Text.Encoding]::RegisterProvider([Text.CodePagesEncodingProvider]::Instance) }
    function Put([string]$name, [byte[]]$bytes) { [IO.File]::WriteAllBytes((Join-Path $RunDir $name), $bytes) }
    # \uXXXX escapes keep this file ASCII (Windows PowerShell 5.1 has no `u{} escape).
    function U([string]$s) { [regex]::Unescape($s) }

    $le = [Text.Encoding]::Unicode
    $be = [Text.Encoding]::BigEndianUnicode
    [byte[]]$bomLE = 0xFF, 0xFE
    [byte[]]$bomBE = 0xFE, 0xFF

    # With a BOM the text may hold a surrogate pair (U+1F600).
    $withBom = U 'Hello, world! Gr\u00FC\u00DFe, \u041F\u0440\u0438\u0432\u0435\u0442 \uD83D\uDE00\r\n'
    Put 'utf16le-bom.txt' ([byte[]]($bomLE + $le.GetBytes($withBom)))
    Put 'utf16be-bom.txt' ([byte[]]($bomBE + $be.GetBytes($withBom)))
    Put 'bom-only.txt' $bomLE

    # Without a BOM, mostly ASCII text: NUL bytes at every odd (LE) or even (BE) offset are strong UTF-16
    # evidence (DetectUTF16ByNullDistribution); no code unit of the text has a zero low byte.
    $noBom = (U 'Hello, world! Gr\u00FC\u00DFe, \u041F\u0440\u0438\u0432\u0435\u0442!\r\n') * 3
    Put 'utf16le.txt' $le.GetBytes($noBom)
    Put 'utf16be.txt' $be.GetBytes($noBom)

    # UTF-8 lines and one byte that is never valid UTF-8 (0xFF). All bytes >= 0xA0 decode alike in
    # Windows-1252 and ISO-8859-1.
    [byte[]]$line = 0x43, 0x61, 0x66, 0xC3, 0xA9, 0x20, 0xC3, 0xB6, 0x6C, 0x0D, 0x0A
    Put 'invalid-utf8.txt' ([byte[]]($line + $line + $line + [byte[]](0xFF, 0x0D, 0x0A)))

    # Every byte value except TAB, LF and CR (no line-ending or indentation warning), four times.
    $bin = New-Object System.Collections.Generic.List[byte]
    for ($r = 0; $r -lt 4; $r++) {
        for ($b = 0; $b -lt 256; $b++) { if ($b -ne 9 -and $b -ne 10 -and $b -ne 13) { $bin.Add([byte]$b) } }
    }
    Put 'binary.txt' $bin.ToArray()

    # Russian prose in Windows-1251, long enough for a reliable detection.
    $prose = [IO.File]::ReadAllText((Join-Path $RunDir 'cyrillic-prose-utf8.txt'), [Text.Encoding]::UTF8).Replace("`n", "`r`n")
    Put 'detected-1251.txt' ([Text.Encoding]::GetEncoding(1251).GetBytes($prose * 20))
} (Join-Path $RunDir 'files\encoding-load')

# --- modelines-encoding
& {
    param([string]$RunDir)
    # Two files of about 5.5 MB with German text: UTF-8 without signature, and Windows-1252.
    # .NET Core needs the code-page provider for Windows-1252; .NET Framework (Windows PowerShell 5.1) has neither.
    if ('System.Text.CodePagesEncodingProvider' -as [type]) { [Text.Encoding]::RegisterProvider([Text.CodePagesEncodingProvider]::Instance) }
    # [char] instead of the `u{} escape, which Windows PowerShell 5.1 does not know.
    $oUml = [char]0xF6; $sz = [char]0xDF; $aUmlCap = [char]0xC4; $uUml = [char]0xFC; $aUml = [char]0xE4
    # The euro sign (0x80) exists only in Windows-1252; without it the detector reads the umlauts as ISO-8859-1.
    $euro = [char]0x20AC
    $line = "Gr$oUml${sz}ere ${aUmlCap}nderungen f${uUml}r ${uUml}berm$aUml${sz}ig sch${oUml}ne B${uUml}cher, flie${sz}end ${uUml}bersetzt, 5 $euro.`n"
    $text = [Text.StringBuilder]::new()
    for ($i = 0; $i -lt 80000; $i++) { [void]$text.Append($line) }
    $s = $text.ToString()
    [IO.File]::WriteAllText((Join-Path $RunDir 'large-utf8.txt'), $s, [Text.UTF8Encoding]::new($false))
    [IO.File]::WriteAllBytes((Join-Path $RunDir 'large-ansi.txt'), [Text.Encoding]::GetEncoding(1252).GetBytes($s))
} (Join-Path $RunDir 'files\modelines-encoding')
