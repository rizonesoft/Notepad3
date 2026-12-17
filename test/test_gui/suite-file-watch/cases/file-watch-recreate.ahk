; Delete and re-create the open file (atomic save: write a temp file, delete, rename): the document reloads.
Case_FileWatchRecreate() {
    WATCHED := RunDir . "\files\file-watch-recreate\watched.txt"
    AtomicSave(text) {
        tmp := WATCHED . ".tmp"
        WriteText(tmp, text)
        FileDelete(WATCHED)
        FileMove(tmp, WATCHED)
    }
    WaitDocText(text, timeoutMs) {
        start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            if (GetDocText() == text)
                return true
            Sleep(100)
        }
        return false
    }

    ; auto-reload (mode 3)
    Np3OpenFile("files\file-watch-recreate\watched.txt")
    SetWatchMode(3)
    AtomicSave("rewritten by another editor`n")
    ExpectTrue("auto-reload: document reloads after delete and re-create", WaitDocText("rewritten by another editor`n", 5000), Esc(GetDocText()))
    ExpectTrue("auto-reload: no dialog", !WinExist("ahk_class #32770 ahk_pid " . Np3Pid))
    ExpectTrue("auto-reload: title has no deleted indicator", !InStr(WinGetTitle("ahk_id " . Np3Hwnd), "[X]"), WinGetTitle("ahk_id " . Np3Hwnd))

    ; message box (mode 2): one file-changed prompt (not the deleted one), Reload loads the file
    Np3Reset()
    Np3OpenFile("files\file-watch-recreate\watched.txt")
    SetWatchMode(2)
    AtomicSave("second rewrite`n")
    box := WaitDlg("Notepad3", 5)
    if ExpectTrue("message box: prompt after delete and re-create", box) {
        ExpectTrue("message box: it is the file-changed prompt (Reload/Ignore/Monitor)", DlgItem(box, 11), "text: " . DlgGetText(box, 18083))
        DlgEnd(box, 4) ; IDRETRY = Reload
        ExpectTrue("message box: document reloads", WaitDocText("second rewrite`n", 3000), Esc(GetDocText()))
    }
    ExpectTrue("message box: no second prompt", !WaitDlg("Notepad3", 2))
}
