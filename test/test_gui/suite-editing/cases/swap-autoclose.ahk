; Edit > Swap exchanges selection and clipboard (Edit.cpp EditSwapClipboard); with auto-close quotes and
; brackets on, a typed quote or bracket encloses a short and a long selection (Notepad3.cpp _HandleInsertCheck).
Case_SwapAutoclose() {
    Np3OpenFile("files\swap-autoclose\input.txt")
    Caret() => Sci(2008)  ; SCI_GETCURRENTPOS
    Anchor() => Sci(2009) ; SCI_GETANCHOR

    ; --- Swap (IDM_EDIT_SWAP 40307); Notepad3 writes the clipboard as CF_UNICODETEXT ---
    line := "one two three`n"
    SetDocText(line)
    A_Clipboard := "XY"
    Sci(2160, 4, 7) ; SCI_SETSEL "two", caret at the end
    Np3CmdSync(40307)
    Expect("swap forward selection: text", GetDocText(), "one XY three`n")
    Expect("swap forward selection: selection covers the pasted text", Anchor() . "," . Caret(), "4,6")
    Expect("swap forward selection: clipboard holds the selection", A_Clipboard, "two")
    Sci(2176) ; SCI_UNDO
    Expect("swap: undo", GetDocText(), line)

    SetDocText(line)
    A_Clipboard := "LONGER"
    Sci(2160, 7, 4) ; caret at the start
    Np3CmdSync(40307)
    Expect("swap backward selection: text", GetDocText(), "one LONGER three`n")
    Expect("swap backward selection: caret stays at the start", Anchor() . "," . Caret(), "10,4")
    Expect("swap backward selection: clipboard", A_Clipboard, "two")

    ; The command acts only on a selection (Notepad3.cpp IDM_EDIT_SWAP).
    SetDocText(line)
    A_Clipboard := "XY"
    Sci(2025, 4) ; SCI_GOTOPOS
    Np3CmdSync(40307)
    Expect("swap without selection: text unchanged", GetDocText(), line)
    Expect("swap without selection: clipboard unchanged", A_Clipboard, "XY")

    ; --- Auto-close (settings.ini AutoCloseQuotes=1, AutoCloseBrackets=1) ---
    ; WM_CHAR types into Scintilla independent of the focus; the caret ends behind the closing character.
    TypeOver(check, text, selStart, selEnd, ch, expected, caret) {
        SetDocText(text)
        Sci(2160, selStart, selEnd)
        Sci(0x0102, Ord(ch)) ; WM_CHAR
        Sleep(100)
        Expect(check . ": text", GetDocText(), expected)
        Expect(check . ": caret", Anchor() . "," . Caret(), caret . "," . caret)
    }
    short := "say word here`n"
    TypeOver("quote on a word", short, 4, 8, '"', 'say "word" here`n', 10)
    TypeOver("parenthesis on a word", short, 4, 8, "(", "say (word) here`n", 10)
    TypeOver("bracket on a word", short, 4, 8, "[", "say [word] here`n", 10)
    TypeOver("brace on a word", short, 4, 8, "{", "say {word} here`n", 10)

    ; Longer than the 128-byte selection buffer Notepad3 starts with.
    long := StrReplace(Format("{:250}", ""), " ", "w")
    text := "pre " . long . " post`n"
    TypeOver("quote on 250 characters", text, 4, 254, '"', 'pre "' . long . '" post`n', 256)
    TypeOver("brace on 250 characters", text, 4, 254, "{", "pre {" . long . "} post`n", 256)
}
