; Find dialog status line: found, not found and wrapped in both directions; not found and invalid regex
; show their message boxes.
Case_FindStatusbar() {
    ; Status symbols per FR_STATES (Notepad3.cpp FR_StatusW).
    ST_NOP := "[>--<]", ST_NEXT_NOTFOUND := "[>>--]", ST_NEXT := "[>>-+]", ST_NEXT_WRAP := "[+->]>"
    ST_PREV_NOTFOUND := "[--<<]", ST_PREV := "[+-<<]", ST_PREV_WRAP := "<[<-+]"
    ; ids: IDC_FINDTEXT 18002, IDC_FINDREGEXP 18009, IDC_NOWRAP 18011, IDC_FINDPREV 18016, IDS_FR_STATUS_TEXT 18025

    ; An InfoBox (IDC_INFOBOXTEXT 18083) of the current instance, or 0.
    WaitInfoBox(timeoutMs := 3000) {
        start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
                if DlgItem(hwnd, 18083)
                    return hwnd
            Sleep(50)
        }
        return 0
    }
    Status(dlg) => DlgGetText(dlg, 18025)
    global SeenSymbols := ""
    ; Polls for the symbol and records the sequence of distinct status symbols seen meanwhile.
    WaitStatus(dlg, symbol, timeoutMs := 2000) {
        global SeenSymbols
        SeenSymbols := "", last := ""
        start := A_TickCount
        loop {
            s := Status(dlg)
            cur := RegExMatch(s, "\(\s*(\S+)\s*\)", &m) ? m[1] : "?"
            if (cur != last)
                SeenSymbols .= (SeenSymbols != "" ? " " : "") . cur, last := cur
            if (InStr(s, symbol) || A_TickCount - start >= timeoutMs)
                return s
            Sleep(20)
        }
    }
    Selection() => Sci(2143) . "-" . Sci(2145) ; SCI_GETSELECTIONSTART, SCI_GETSELECTIONEND
    ; Presses Find Next (IDOK) or Find Previous; answers an expected message box; checks status and selection.
    FindStep(dlg, check, buttonId, symbol, box := "", sel := "") {
        PostMessage(WM_COMMAND, buttonId, 0, , "ahk_id " . dlg)
        if (box != "") {
            ib := WaitInfoBox()
            if ExpectTrue(check . ": message box", ib, "none appeared") {
                text := DlgGetText(ib, 18083)
                ExpectTrue(check . ": message text", InStr(text, box), "text [" . text . "]")
                DlgEnd(ib, IDOK)
            }
        }
        s := WaitStatus(dlg, symbol)
        if !ExpectTrue(check . ": status " . symbol, InStr(s, symbol), "status [" . Trim(s) . "]")
            Info(check . ": symbols seen after the step", SeenSymbols)
        if (sel != "")
            Expect(check . ": selection", Selection(), sel)
    }

    Np3OpenFile("files\find-statusbar\input.txt")
    Np3Cmd(40375) ; IDM_EDIT_FIND
    dlg := WaitDlg("Find Text")
    if !dlg {
        Fail("Find dialog opens")
        return
    }
    Sleep(300)
    FindDefaults(dlg) ; options as in a fresh instance; earlier cases change them
    DlgSetCheck(dlg, 18009, false)
    DlgSetCheck(dlg, 18011, false)
    DlgSetText(dlg, 18002, "beta")
    Sci(2025, 0) ; SCI_GOTOPOS

    FindStep(dlg, "next 1", IDOK, ST_NEXT, , "6-10")
    FindStep(dlg, "next 2", IDOK, ST_NEXT, , "17-21")
    FindStep(dlg, "next wraps to the start", IDOK, ST_NEXT_WRAP, "restarting search at the beginning", "6-10")
    FindStep(dlg, "previous wraps to the end", 18016, ST_PREV_WRAP, "restarting search at the end", "17-21")
    FindStep(dlg, "previous", 18016, ST_PREV, , "6-10")

    ; Not found with wrap-around: the wrapped search leaves the neutral state.
    DlgSetText(dlg, 18002, "zzz")
    FindStep(dlg, "not found (wrap on)", IDOK, ST_NOP, "No match found")
    ; Not found without wrap-around.
    DlgSetCheck(dlg, 18011, true)
    FindStep(dlg, "next not found (no wrap)", IDOK, ST_NEXT_NOTFOUND, "No match found")
    FindStep(dlg, "previous not found (no wrap)", 18016, ST_PREV_NOTFOUND, "No match found")
    DlgSetCheck(dlg, 18011, false)

    ; Invalid regular expression.
    DlgSetCheck(dlg, 18009, true)
    DlgSetText(dlg, 18002, "(")
    PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
    ib := WaitInfoBox()
    if ExpectTrue("invalid regex: message box", ib, "none appeared") {
        text := DlgGetText(ib, 18083)
        ExpectTrue("invalid regex: message text", InStr(text, "Expression is invalid"), "text [" . text . "]")
        DlgEnd(ib, IDOK)
    }
    DlgSetCheck(dlg, 18009, false)

    Manual("find box coloring", "type a text without match, then an invalid regex (with regex on): the find box shows the no-match/error coloring")
    DlgEnd(dlg, IDCANCEL)
}
