; Edit commands: Go To Line beyond the end, Align, Pad with Spaces, Split Lines, toggle line comments.
Case_EditCommands() {
    Np3OpenFile("files\edit-commands\input.txt")
    Caret() => Sci(2008)   ; SCI_GETCURRENTPOS
    Anchor() => Sci(2009)  ; SCI_GETANCHOR
    LineStart(line) => Sci(2167, line)

    ; --- Go To Line (IDC_LINENUM 18045, IDC_COLNUM 18046) ---
    SetDocText("abc`ndefgh`nxy`n")
    GotoDlg(line, col) {
        Np3Cmd(40381) ; IDM_EDIT_GOTOLINE
        dlg := WaitDlg("Goto")
        if !dlg
            throw Error("Goto dialog did not open")
        DlgSetText(dlg, 18045, line)
        DlgSetText(dlg, 18046, col)
        PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
        return dlg
    }
    dlg := GotoDlg("999", "1")
    stays := !WinWaitClose("ahk_id " . dlg, , 1)
    ExpectTrue("goto line beyond the end keeps the dialog open", stays)
    Expect("goto line beyond the end: caret unchanged", Caret(), 0)
    if stays
        DlgEnd(dlg, IDCANCEL)
    dlg := GotoDlg("2", "999")
    ExpectTrue("goto line 2, column beyond the line end: dialog closes", WinWaitClose("ahk_id " . dlg, , 2))
    Expect("goto column beyond the line end: caret clamped to the line end", Caret(), 9)

    ; --- Align right (dialog ids 100 left .. 104 justify-ex) ---
    SetDocText("ab  cd`nx`nlast`n")
    Sci(2160, 0, LineStart(2))
    Np3Cmd(40338) ; IDM_EDIT_ALIGN
    dlg := WaitDlg("Align Lines")
    Loop 5
        DlgSetCheck(dlg, 99 + A_Index, A_Index = 2)
    ExpectTrue("align dialog closed", DlgEnd(dlg))
    Expect("align right: text", GetDocText(), " ab cd`n     x`nlast`n")

    ; --- Pad with Spaces on a stream selection ---
    SetDocText("abc`nde`nf`nlast`n")
    Sci(2160, 0, 8) ; to the end of "f"
    Np3CmdSync(40329) ; IDM_EDIT_PADWITHSPACES
    Expect("pad with spaces: text", GetDocText(), "abc`nde `nf  `nlast`n")
    Expect("pad with spaces: selection", Anchor() . "," . Caret(), "0,11")

    ; --- Split Lines at the long-line limit (LongLinesLimit=10, pixel width of 11 spaces) ---
    words := "aaaa bbbb cccc dddd eeee"
    SetDocText(words . "`n")
    Np3CmdSync(40323) ; IDM_EDIT_SPLITLINES
    split := GetDocText()
    lines := StrSplit(RTrim(split, "`n"), "`n")
    tooLong := ""
    joined := ""
    for row in lines {
        if (StrLen(RTrim(row)) > 10)
            tooLong .= "[" . row . "]"
        joined .= (joined = "" ? "" : " ") . Trim(row)
    }
    ExpectTrue("split lines: more than one line", lines.Length > 1, "got " . Esc(split))
    ExpectTrue("split lines: no line longer than the limit", tooLong = "", tooLong)
    Expect("split lines: words kept in order", joined, words)
    Info("sort lines", "covered by sort-lines-options")

    ; --- Toggle line comments in C++ ("//" at the smallest indentation) ---
    Np3OpenFile("files\edit-commands\code.cpp")
    Sci(2013) ; SCI_SELECTALL
    Np3CmdSync(40355) ; IDM_EDIT_LINECOMMENT
    Expect("toggle line comment: added", GetDocText(), "  //int a;`n  //  int b;`n")
    Sci(2013)
    Np3CmdSync(40355)
    Expect("toggle line comment: removed", GetDocText(), "  int a;`n    int b;`n")

    Manual("brace highlighting", "put the caret next to ( ) [ ] { } in a C++ file: the matching brace highlights; an unmatched one shows the bad-brace style")
}
