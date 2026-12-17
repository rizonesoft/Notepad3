; Long Lines Settings accepts a column list longer than 127 characters and shows it whole again;
; Tab Settings clamps the tab width and the indentation size (Dialogs.cpp).
Case_SettingsDialogLimits() {
    ; Long Lines and Tab Settings values restored after the case: their OK stores global settings
    OpenDlg(cmd, title) {
        Np3Cmd(cmd)
        dlg := WaitDlg(title)
        if !dlg
            throw Error(title . " dialog did not open")
        return dlg
    }
    Originals() {
        dlg := OpenDlg(42013, "Long Lines Settings")
        long := [DlgGetText(dlg, 18121), DlgIsChecked(dlg, 18122), DlgIsChecked(dlg, 18123)]
        DlgEnd(dlg, IDCANCEL)
        dlg := OpenDlg(42011, "Tab Settings")
        tabs := [DlgGetText(dlg, 18098), DlgGetText(dlg, 18099)]
        DlgEnd(dlg, IDCANCEL)
        return [long, tabs]
    }
    Restore(orig) {
        dlg := OpenDlg(42013, "Long Lines Settings")
        DlgSetText(dlg, 18121, orig[1][1]), DlgSetCheck(dlg, 18122, orig[1][2]), DlgSetCheck(dlg, 18123, orig[1][3])
        if !DlgEnd(dlg)
            throw Error("Long Lines Settings did not close")
        dlg := OpenDlg(42011, "Tab Settings")
        DlgSetText(dlg, 18098, orig[2][1]), DlgSetText(dlg, 18099, orig[2][2])
        if !DlgEnd(dlg)
            throw Error("Tab Settings did not close")
    }
    orig := Originals()
    try
        Checks()
    finally
        try Np3Reset(), Restore(orig) ; on an empty document: Tab Settings' OK stores the tab values it shows

    Checks() {
        ; The numbers of a column list, joined by blanks, whatever separator the dialog shows.
        Numbers(text) {
            out := "", pos := 1
            while pos := RegExMatch(text, "\d+", &m, pos) {
                out .= (out = "" ? "" : " ") . m[0]
                pos += m.Len
            }
            return out
        }


        columns := ""
        Loop 40
            columns .= (A_Index = 1 ? "" : " ") . (A_Index * 4)
        Info("column list", StrLen(columns) . " characters")

        dlg := OpenDlg(42013, "Long Lines Settings") ; IDM_SET_LONGLINESETTINGS
        DlgSetText(dlg, 18121, columns) ; IDC_MULTIEDGELINE
        DlgSetCheck(dlg, 18122, true) ; IDC_SHOWEDGELINE
        DlgSetCheck(dlg, 18123, false) ; IDC_BACKGRDCOLOR
        ExpectTrue("long lines: dialog closes with OK", DlgEnd(dlg))
        Sleep(300)
        dlg := OpenDlg(42013, "Long Lines Settings")
        Expect("long lines: 40 columns shown again", Numbers(DlgGetText(dlg, 18121)), columns)
        DlgEnd(dlg, IDCANCEL)

        dlg := OpenDlg(42011, "Tab Settings") ; IDM_SET_TABSETTINGS
        DlgSetText(dlg, 18098, "0") ; IDC_TAB_WIDTH
        DlgSetText(dlg, 18099, "5000") ; IDC_INDENT_DEPTH
        ExpectTrue("tab settings: dialog closes with OK", DlgEnd(dlg))
        Sleep(300)
        dlg := OpenDlg(42011, "Tab Settings")
        Expect("tab settings: width 0 becomes 1", DlgGetText(dlg, 18098), "1")
        Expect("tab settings: indent 5000 becomes 1024", DlgGetText(dlg, 18099), "1024")
        DlgEnd(dlg, IDCANCEL)
        Expect("tab settings: editor tab width", Sci(2121), 1) ; SCI_GETTABWIDTH
        Expect("tab settings: editor indent", Sci(2123), 1024) ; SCI_GETINDENT
    }
}
