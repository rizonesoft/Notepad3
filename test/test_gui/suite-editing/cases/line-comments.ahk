; Line comments on a selection: add, remove and toggle (C++ "//", inserted at the smallest indentation,
; blank lines untouched, toggle decides per line).
Case_LineComments() {
    LineStart(line) => Sci(2167, line)  ; SCI_POSITIONFROMLINE
    SelectLines(first, beyond) => Sci(2160, LineStart(first), LineStart(beyond)) ; SCI_SETSEL
    Selection() => Sci(2009) . "," . Sci(2008) ; anchor,caret

    Np3OpenFile("files\line-comments\input.cpp")
    original := GetDocText()
    Expect("fixture loaded", original, "int f()`n{`n    a = 1;`n  b = 2;`n`n    // c = 3;`n}`n")
    added := "int f()`n{`n  //  a = 1;`n  //b = 2;`n`n  //  // c = 3;`n}`n"

    SelectLines(2, 6)
    Np3CmdSync(40356) ; IDM_EDIT_LINECOMMENT_ADD
    Expect("add: text", GetDocText(), added)
    Expect("add: selection still covers the lines", Selection(), LineStart(2) . "," . LineStart(6))

    Np3CmdSync(40357) ; IDM_EDIT_LINECOMMENT_REMOVE, same selection
    Expect("remove: text", GetDocText(), original)
    Expect("remove: selection still covers the lines", Selection(), LineStart(2) . "," . LineStart(6))

    SelectLines(2, 6)
    Np3CmdSync(40355) ; IDM_EDIT_LINECOMMENT (toggle)
    ; removing takes only the "//" at the indentation; the space after it stays
    Expect("toggle: comments plain lines, uncomments the commented one", GetDocText(), "int f()`n{`n  //  a = 1;`n  //b = 2;`n`n     c = 3;`n}`n")

    ; Toggle through its accelerator on a single line with the caret inside.
    SetDocText(original)
    Sci(2025, LineStart(3) + 3) ; SCI_GOTOPOS
    WinActivate("ahk_id " . Np3Hwnd)
    Info("foreground before Ctrl+Q", WinActive("A") = Np3Hwnd ? "Notepad3" : "other window: " . WinGetClass("A"))
    SafeSend("^q")
    Sleep(300)
    Expect("toggle (Ctrl+Q) on the caret line", GetDocText(), "int f()`n{`n    a = 1;`n  //b = 2;`n`n    // c = 3;`n}`n")
}
