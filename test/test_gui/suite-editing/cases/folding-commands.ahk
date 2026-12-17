; Folding: Toggle All Folds (twice = expand all), fold/expand at the caret, Toggle Current Fold,
; and the fold navigation keys (Alt+Plus/Alt+Minus next/previous fold point, Alt+Left/Right fold/expand).
Case_FoldingCommands() {
    FoldLevel(line) => Sci(2223, line)        ; SCI_GETFOLDLEVEL
    IsHeader(line) => (FoldLevel(line) & 0x2000) != 0
    Expanded(line) => Sci(2230, line)          ; SCI_GETFOLDEXPANDED
    Visible(line) => Sci(2228, line)           ; SCI_GETLINEVISIBLE
    FoldParent(line) => Sci(2225, line)        ; SCI_GETFOLDPARENT
    CaretLine() => Sci(2166, Sci(2008))        ; SCI_LINEFROMPOSITION(SCI_GETCURRENTPOS)
    GotoLine(line) => Sci(2024, line)          ; SCI_GOTOLINE

    ; Expanded state of every header as "1,0,1".
    HeaderStates(headers) {
        s := ""
        for h in headers
            s .= (A_Index > 1 ? "," : "") . (Expanded(h) ? 1 : 0)
        return s
    }
    ; Toggle All Folds contracts base-level headers only; nested headers keep their state (Editor::FoldAll).
    TopLevelContracted(headers) {
        s := ""
        for h in headers
            s .= (A_Index > 1 ? "," : "") . (((FoldLevel(h) & 0xFFF) = 0x400) ? 0 : 1)
        return s
    }
    ExpandAll() => Sci(2662, 1) ; SCI_FOLDALL(SC_FOLDACTION_EXPAND)
    Repeat(v, n) {
        s := ""
        Loop n
            s .= (A_Index > 1 ? "," : "") . v
        return s
    }

    Np3OpenFile("files\folding-commands\input.cpp")
    Sci(4003, 0, -1) ; SCI_COLOURISE: fold levels for the whole document
    headers := []
    Loop Sci(2154) ; SCI_GETLINECOUNT
        if IsHeader(A_Index - 1)
            headers.Push(A_Index - 1)
    Info("fold headers", "lines " . (headers.Length ? StrJoin(headers) : "none"))
    if !ExpectTrue("three fold points (a, if, b)", headers.Length = 3, "found " . headers.Length)
        return
    n := headers.Length
    Expect("all expanded at start", HeaderStates(headers), Repeat(1, n))

    ; Toggle All Folds with an empty selection contracts every fold, the second toggle expands all.
    Np3CmdSync(41030) ; IDM_VIEW_TOGGLEFOLDS
    Expect("Toggle All Folds: top-level folds contracted", HeaderStates(headers), TopLevelContracted(headers))
    ExpectTrue("Toggle All Folds: body lines hidden", !Visible(3) && !Visible(10), "line 3 visible " . Visible(3) . ", line 10 visible " . Visible(10))
    WinActivate("ahk_id " . Np3Hwnd)
    SafeSend("^!f") ; Ctrl+Alt+F accelerator of Toggle Folds
    Sleep(300)
    Expect("Toggle All Folds again (Ctrl+Alt+F): all expanded", HeaderStates(headers), Repeat(1, n))
    ExpectTrue("all lines visible again", Visible(3) && Visible(10))

    ; Fold and expand the fold around the caret (Alt+Left, Alt+Right).
    ExpandAll()
    inner := FoldParent(3)
    Expect("fold parent of line 4 is the if block", inner, headers[2])
    GotoLine(3)
    SafeSend("!{Left}")
    Sleep(300)
    ExpectTrue("Alt+Left folds the block around the caret", !Expanded(inner) && Expanded(headers[1]) && Expanded(headers[3]), "states " . HeaderStates(headers))
    SafeSend("!{Right}")
    Sleep(300)
    Expect("Alt+Right expands it again", HeaderStates(headers), Repeat(1, n))

    ; Toggle Current Fold on a line inside a block.
    ExpandAll()
    GotoLine(3)
    Np3CmdSync(41031) ; IDM_VIEW_TOGGLE_CURRENT_FOLD
    ExpectTrue("Toggle Current Fold contracts the caret's block", !Expanded(inner), "states " . HeaderStates(headers))
    GotoLine(inner)
    Np3CmdSync(41031)
    Expect("Toggle Current Fold on the header expands it", HeaderStates(headers), Repeat(1, n))

    ; Next/previous fold point (Alt+Plus, Alt+Minus) from line 0.
    ExpandAll()
    GotoLine(0)
    expectNext := headers[1] > 0 ? headers[1] : headers[2]
    SafeSend("!{vkBB}")
    Sleep(300)
    Expect("Alt+Plus jumps to the next fold point", CaretLine(), expectNext)
    SafeSend("!{vkBB}")
    Sleep(300)
    afterSecond := CaretLine()
    ExpectTrue("Alt+Plus again moves further down to a fold point", afterSecond > expectNext && IsHeader(afterSecond), "line " . afterSecond)
    SafeSend("!{vkBD}")
    Sleep(300)
    Expect("Alt+Minus jumps back to the previous fold point", CaretLine(), expectNext)

    Manual("fold margin", "click the fold margin markers and check the +/- symbols and the folded-line rendering")

    StrJoin(arr) {
        s := ""
        for v in arr
            s .= (A_Index > 1 ? "," : "") . v
        return s
    }
}
