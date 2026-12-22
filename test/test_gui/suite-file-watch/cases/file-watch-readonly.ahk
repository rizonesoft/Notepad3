; The read-only attribute, set and cleared by another program: a watched file shows it at the next edit (title
; "(RO)", menu), without a prompt; an unwatched one at the next save.
Case_FileWatchReadOnly() {
    WATCHED := RunDir . "\files\file-watch-readonly\watched.txt"
    ShowsReadOnly() {
        RefreshMenus()
        return InStr(WinGetTitle("ahk_id " . Np3Hwnd), "(RO)") && MenuChecked(40009) ; IDM_FILE_READONLY
    }
    ShowsWritable() {
        RefreshMenus()
        return !InStr(WinGetTitle("ahk_id " . Np3Hwnd), "(RO)") && !MenuChecked(40009)
    }
    WaitFor(shows) {
        local start := A_TickCount
        while (A_TickCount - start < 3000) {
            if shows()
                return true
            Sleep(100)
        }
        return false
    }
    ChangeAttribute(change) {
        FileSetAttrib(change, WATCHED)
        Sleep(1500) ; three FileCheckIntervals
        Sci(2329) ; SCI_NEWLINE
    }

    try {
        Np3OpenFile("files\file-watch-readonly\watched.txt")
        ChangeAttribute("+R")
        ExpectTrue("watched: read-only shown", WaitFor(ShowsReadOnly), WinGetTitle("ahk_id " . Np3Hwnd))
        ChangeAttribute("-R")
        ExpectTrue("watched: writable shown", WaitFor(ShowsWritable), WinGetTitle("ahk_id " . Np3Hwnd))
        ExpectTrue("watched: no dialog", !WinExist("ahk_class #32770 ahk_pid " . Np3Pid))

        SetWatchMode(0)
        ChangeAttribute("+R")
        Sleep(500)
        ExpectTrue("unwatched: not shown at the edit", ShowsWritable(), WinGetTitle("ahk_id " . Np3Hwnd))
        Np3Cmd(40006) ; IDM_FILE_SAVE
        box := WaitDlg("Notepad3", 5)
        if ExpectTrue("unwatched: the save asks", box) {
            text := DlgGetText(box, 18083) ; IDC_INFOBOXTEXT
            ExpectTrue("unwatched: question", InStr(text, "is read only"), Esc(text))
            DlgEnd(box, IDNO)
        }
        ExpectTrue("unwatched: shown after the save", WaitFor(ShowsReadOnly), WinGetTitle("ahk_id " . Np3Hwnd))
    } finally
        FileSetAttrib("-R", WATCHED)
}
