; Mark all occurrences and Find Next on a large file (setup.ps1 writes large.txt: 100 whole-word "needle"
; matches on lines 600, 1800, ... 119400; every other line contains "needles").
Case_MarkOccurrencesLarge() {
    Np3OpenFile("files\mark-occurrences-large\large.txt")
    Expect("large file loaded", Sci(2154), 120001) ; SCI_GETLINECOUNT
    LineStart(line) => Sci(2167, line)
    CaretLine() => Sci(2166, Sci(2008)) ; SCI_LINEFROMPOSITION(SCI_GETCURRENTPOS)

    ; Runs of indicator ind with a non-zero value.
    CountIndicator(ind) {
        n := 0, pos := 0, len := Sci(2006)
        while (pos < len) {
            if Sci(2507, ind, pos) ; SCI_INDICATORVALUEAT
                n += 1
            e := Sci(2509, ind, pos) ; SCI_INDICATOREND
            if (e <= pos)
                break
            pos := e
        }
        return n
    }

    ; --- Mark Occurrences (INDIC_NP3_MARK_OCCURANCE = INDICATOR_CONTAINER = 8), whole words ---
    start := LineStart(600) + 13
    Sci(2160, start, start + 6) ; select "needle"
    marks := 0
    Loop 50 {
        Sleep(100)
        marks := CountIndicator(8)
        if (marks >= 100)
            break
    }
    Sleep(300)
    if (marks < 100) {
        SendMessage(0x0116, DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr"), 0, , "ahk_id " . Np3Hwnd) ; WM_INITMENU sets the check marks
        Info("mark occurrences state", Format("selection {}-{} (expected {}-{}), indicator at selection {}, menu on/whole-word checked {}/{}, status: {}",
            Sci(2143), Sci(2145), start, start + 6, Sci(2507, 8, start), MenuChecked(41032), MenuChecked(41036), StatusText(1)))
    }
    Expect("mark occurrences: whole-word matches marked", CountIndicator(8), 100)
    ExpectTrue("mark occurrences: last match marked", Sci(2507, 8, LineStart(119400) + StrLen("line 119400 the ")), "line 119400 not marked")
    ExpectTrue("mark occurrences: 'needles' not marked", !Sci(2507, 8, LineStart(1) + 46), "line 1 marked")

    ; --- Find Next: dialog (IDD_MUI_FIND) finds the first match, F3 the next, wrap-around asks ---
    Sci(2160, 0, 0)
    Np3Cmd(40375) ; IDM_EDIT_FIND
    dlg := WaitDlg("Find Text")
    if !dlg
        throw Error("Find dialog did not open")
    DlgSetText(dlg, 18002, "needle") ; IDC_FINDTEXT
    FindDefaults(dlg) ; options as in a fresh instance; earlier cases change them
    for id in [18004, 18006, 18007, 18009, 18011, 18012, 18015] ; case, word start, backslashes, regex, no-wrap, close, wildcard
        DlgSetCheck(dlg, id, false)
    DlgSetCheck(dlg, 18005, true) ; IDC_FINDWORD
    SendMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg, , , , 10000)
    Expect("find next from the dialog: first match line", CaretLine(), 600)
    Expect("find next from the dialog: selection is the match", Sci(2143) . "," . Sci(2145), (LineStart(600) + 13) . "," . (LineStart(600) + 19)) ; SCI_GETSELECTIONSTART/END
    DlgEnd(dlg, IDCANCEL)

    Np3CmdSync(40377) ; IDM_EDIT_FINDNEXT
    Expect("F3: next match line", CaretLine(), 1800)

    Sci(2025, LineStart(119500)) ; SCI_GOTOPOS after the last match
    Np3Cmd(40377)
    box := WaitDlg("Notepad3", 5)
    if ExpectTrue("F3 past the last match: wrap-around prompt", box) {
        DlgEnd(box, IDOK)
        Sleep(300)
        Expect("F3 wrap-around: first match line", CaretLine(), 600)
    }
}
