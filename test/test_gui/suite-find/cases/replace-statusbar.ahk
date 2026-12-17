; Replace dialog status line: a failed Replace, Replace All and Replace in Selection keep the find state of
; their own search over the "No match found" box.
Case_ReplaceStatusbar() {
    ; Status symbols per FR_STATES (Notepad3.cpp FR_StatusW).
    ST_NOP := "[>--<]", ST_NEXT_NOTFOUND := "[>>--]", ST_NEXT := "[>>-+]", ST_NEXT_WRAP := "[+->]>"
    ST_PREV_NOTFOUND := "[--<<]", ST_PREV := "[+-<<]", ST_PREV_WRAP := "<[<-+]"
    ; ids: IDC_FINDTEXT 18002, IDC_REPLACETEXT 18003, IDC_FINDREGEXP 18009, IDC_NOWRAP 18011, IDC_REPLACE 18017, IDC_REPLACEINSEL 18018, IDC_REPLACEALL 18019, IDS_FR_STATUS_TEXT 18025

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

    Np3OpenFile("files\replace-statusbar\input.txt")
    Np3Cmd(40379) ; IDM_EDIT_REPLACE
    dlg := WaitDlg("Replace Text")
    if !dlg {
        Fail("Replace dialog opens")
        return
    }
    Sleep(300)
    FindDefaults(dlg) ; options as in a fresh instance; earlier cases change them
    DlgSetCheck(dlg, 18009, false)
    DlgSetCheck(dlg, 18011, false)
    DlgSetText(dlg, 18003, "x")
    length := Sci(2006) ; SCI_GETLENGTH

    ; "beta" stands after the selection only: a search from the selection start to the document end would find it.
    DlgSetText(dlg, 18002, "beta")
    WinActivate("ahk_id " . Np3Hwnd)
    Sci(2160, 0, 5) ; SCI_SETSEL
    WinActivate("ahk_id " . dlg) ; the dialog reads the selection when it is activated
    Sleep(200)
    FindStep(dlg, "replace in selection without a match", 18018, ST_NEXT_NOTFOUND, "No match found", "0-5")

    DlgSetText(dlg, 18002, "zzz")
    Sci(2025, 0) ; SCI_GOTOPOS
    FindStep(dlg, "replace without a match (wrap on)", 18017, ST_NOP, "No match found")
    FindStep(dlg, "replace all without a match", 18019, ST_NEXT_NOTFOUND, "No match found")

    Expect("document unchanged", Sci(2006), length)
    DlgEnd(dlg, IDCANCEL)
}
