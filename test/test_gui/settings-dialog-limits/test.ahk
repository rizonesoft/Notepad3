; Long Lines Settings accepts a column list longer than 127 characters and shows it whole again;
; Tab Settings clamps the tab width and the indentation size (Dialogs.cpp).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

OpenDlg(cmd, title) {
    Np3Cmd(cmd)
    dlg := WaitDlg(title)
    if !dlg
        throw Error(title . " dialog did not open")
    return dlg
}
; The numbers of a column list, joined by blanks, whatever separator the dialog shows.
Numbers(text) {
    out := "", pos := 1
    while pos := RegExMatch(text, "\d+", &m, pos) {
        out .= (out = "" ? "" : " ") . m[0]
        pos += m.Len
    }
    return out
}

Np3Start()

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

Np3Finish()
