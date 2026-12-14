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
