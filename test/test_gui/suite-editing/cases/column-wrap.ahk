; Column Wrap at 20 on text with tabs, punctuation and several line breaks, on the whole document and on a
; selection. expected.txt comes from a port of EditWrapToColumnEx's loop (default word navigation).
Case_ColumnWrap() {
    ColumnWrap(col) {
        Np3Cmd(40322) ; IDM_EDIT_COLUMNWRAP
        dlg := WaitDlg("Column Wrap")
        if !dlg
            throw Error("Column Wrap dialog did not open")
        DlgSetText(dlg, 18082, col) ; IDC_COLUMNWRAP
        if !DlgEnd(dlg)
            throw Error("Column Wrap dialog did not close")
    }

    Np3OpenFile("files\column-wrap\input.txt")
    orig := GetDocText()
    expected := FileRead(FixtureDir . "\files\column-wrap\expected.txt", "UTF-8")

    ColumnWrap(20)
    Expect("whole document", GetDocText(), expected)

    ; Selection of the last text line only: the other lines stay, the selection ends behind the result.
    SetDocText(orig)
    line := 3
    start := Sci(2167, line), stop := Sci(2136, line) ; SCI_POSITIONFROMLINE, SCI_GETLINEENDPOSITION
    Sci(2160, start, stop)
    ColumnWrap(20)
    lines := StrSplit(orig, "`r`n")
    wrapped := "Another: one, two, `r`nthree,  four... `r`nfive (six)!"
    Expect("selection: text", GetDocText(), lines[1] . "`r`n" . lines[2] . "`r`n" . lines[3] . "`r`n" . wrapped . "`r`n")
    Expect("selection: range", Sci(2143) . "-" . Sci(2145), start . "-" . (start + StrLen(wrapped)))
}
