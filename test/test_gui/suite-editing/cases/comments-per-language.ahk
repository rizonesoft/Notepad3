; Toggle line comment and stream comment in C++, VB, Python, Batch, HTML with embedded PHP and JavaScript,
; and XML: each language uses its own comment strings (Lexer_GetLineCommentStrg, Lexer_GetStreamCommentStrgs).
Case_CommentsPerLanguage() {
    Pos(line, col) => Sci(2167, line) + col
    Open(file) {
        Np3OpenFile("files\comments-per-language\" . file)
        Sleep(500) ; styling of the embedded languages
        return GetDocText()
    }
    ToggleLine() => Np3CmdSync(40355)   ; IDM_EDIT_LINECOMMENT
    Stream() => Np3CmdSync(40359)       ; IDM_EDIT_STREAMCOMMENT
    SelectAll() => Sci(2160, 0, Sci(2006))

    ; Whole-file line comment toggled on and off, then a stream comment around [line, from, to].
    CheckFile(file, lineCommented, line, from, to, streamed) {
        orig := Open(file)
        SelectAll()
        ToggleLine()
        Expect(file . ": line comment on", GetDocText(), lineCommented)
        SelectAll()
        ToggleLine()
        Expect(file . ": line comment off", GetDocText(), orig)
        Sci(2160, Pos(line, from), Pos(line, to))
        Stream()
        Expect(file . ": stream comment", GetDocText(), streamed)
    }

    CheckFile("sample.cpp", "//int main()`r`n//{`r`n//    return 0;`r`n//}`r`n",
        2, 4, 12, "int main()`r`n{`r`n    /*return 0*/;`r`n}`r`n")
    CheckFile("sample.vb", "'Sub Main()`r`n'    x = 1`r`n'End Sub`r`n",
        1, 4, 9, "Sub Main()`r`n    x = 1`r`nEnd Sub`r`n")             ; VB has no stream comment
    CheckFile("sample.py", "#def f():`r`n#    return 1`r`n",
        1, 4, 12, "def f():`r`n    _=`"`"`"return 1`"`"`"`r`n")
    CheckFile("sample.bat", "rem @echo off`r`nrem   set A=1`r`n",
        1, 2, 9, "@echo off`r`n  set A=1`r`n")                        ; Batch has no stream comment
    CheckFile("sample.xml", "<a>`r`n  <b/>`r`n</a>`r`n",                ; XML has no line comment
        1, 2, 6, "<a>`r`n  <!--<b/>-->`r`n</a>`r`n")

    ; HTML with PHP and JavaScript: the comment strings follow the style at the caret.
    orig := Open("sample.php")
    lines := StrSplit(orig, "`r`n")
    Replaced(n, text) {
        out := ""
        for i, l in lines
            out .= (i = n + 1 ? text : l) . (i < lines.Length ? "`r`n" : "")
        return out
    }
    Sci(2025, Pos(3, 1)) ; caret in "$a = 1;"
    ToggleLine()
    Expect("php: line comment on", GetDocText(), Replaced(3, "//$a = 1;"))
    ToggleLine()
    Expect("php: line comment off", GetDocText(), orig)
    Sci(2025, Pos(6, 4)) ; caret in "var b = 2;"
    ToggleLine()
    Expect("javascript: line comment on", GetDocText(), Replaced(6, "//var b = 2;"))
    ToggleLine()
    Expect("javascript: line comment off", GetDocText(), orig)
    Sci(2025, Pos(1, 4)) ; caret in "<p>text</p>"
    ToggleLine()
    Expect("html: no line comment", GetDocText(), orig)
    Sci(2160, Pos(3, 5), Pos(3, 6)) ; "1"
    Stream()
    Expect("php: stream comment", GetDocText(), Replaced(3, "$a = /*1*/;"))
    Sci(2176) ; SCI_UNDO
    Sci(2160, Pos(1, 3), Pos(1, 7)) ; "text"
    Stream()
    Expect("html: stream comment", GetDocText(), Replaced(1, "<p><!--text--></p>"))
}
