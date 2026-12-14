; /h selects Web Source Code and /x XML Document for the file on the command line (Notepad3.cpp
; ParseCommandLine); without a flag the extension decides.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

LexerName() {
    r := SciRemote(4012, 0, , 64) ; SCI_GETLEXERLANGUAGE
    return StrGet(r[2], "UTF-8")
}

WriteText(RunDir . "\plain.txt", "<a>text</a>`r`n")

Np3Start('"plain.txt"')
plain := LexerName()
Info("lexer without a flag", plain)
ExpectTrue("no flag - not a markup lexer", plain != "hypertext" && plain != "xml", plain)
Np3Close()

Np3Start('/h "plain.txt"')
Expect("/h - lexer", LexerName(), "hypertext")
Np3Close()

Np3Start('/x "plain.txt"')
Expect("/x - lexer", LexerName(), "xml")

Np3Finish()
