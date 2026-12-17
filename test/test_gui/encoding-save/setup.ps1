param([string]$RunDir)
# Documents to save and the expected bytes. .NET Core needs the code-page provider for Windows-1251/1252.
if ('System.Text.CodePagesEncodingProvider' -as [type]) { [Text.Encoding]::RegisterProvider([Text.CodePagesEncodingProvider]::Instance) }
function Put([string]$name, [byte[]]$bytes) { [IO.File]::WriteAllBytes((Join-Path $RunDir $name), $bytes) }
# \uXXXX escapes keep this file ASCII (Windows PowerShell 5.1 has no `u{} escape).
function U([string]$s) { [regex]::Unescape($s) }

$le = [Text.Encoding]::Unicode
$be = [Text.Encoding]::BigEndianUnicode
$cp1251 = [Text.Encoding]::GetEncoding(1251)
$cp1252 = [Text.Encoding]::GetEncoding(1252)
[byte[]]$bomLE = 0xFF, 0xFE
[byte[]]$bomBE = 0xFE, 0xFF
$appended = U 'Ende \u00E4\r\n'

# Pure ASCII loads as UTF-8 (LoadASCIIasUTF8); the test replaces the text before converting.
Put 'convert-ansi.txt' ([Text.Encoding]::ASCII.GetBytes("x`r`n"))
Put 'convert-1251.txt' ([Text.Encoding]::ASCII.GetBytes("x`r`n"))
# The CJK character has no counterpart in either code page and becomes '?'.
Put 'expected-convert-ansi.txt' $cp1252.GetBytes((U 'Gr\u00FC\u00DFe \u20AC caf\u00E9 ?\r\n'))
Put 'expected-convert-1251.txt' $cp1251.GetBytes((U '\u041F\u0440\u0438\u0432\u0435\u0442, \u043C\u0438\u0440! \u2116 \u20AC ?\r\n'))

# Round trips: the text before the edit includes a surrogate pair (UTF-16) and 0x80-0x9F characters (Windows-1252).
$utf16 = U 'Hello, world! Gr\u00FC\u00DFe, \u041F\u0440\u0438\u0432\u0435\u0442 \uD83D\uDE00\r\n'
$ansi = U 'Gr\u00FC\u00DFe \u20AC \u201EZitat\u201C \u2013 Strich\r\n'
foreach ($prefix in 'save', 'atomic') {
    Put "$prefix-utf16le.txt" ([byte[]]($bomLE + $le.GetBytes($utf16)))
    Put "$prefix-utf16be.txt" ([byte[]]($bomBE + $be.GetBytes($utf16)))
    Put "$prefix-1252.txt" $cp1252.GetBytes($ansi)
}
Put 'expected-utf16le.txt' ([byte[]]($bomLE + $le.GetBytes($utf16 + $appended)))
Put 'expected-utf16be.txt' ([byte[]]($bomBE + $be.GetBytes($utf16 + $appended)))
Put 'expected-1252.txt' $cp1252.GetBytes($ansi + $appended)
