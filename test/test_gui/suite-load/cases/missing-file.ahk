; Opening a missing file asks to create it: No keeps the document and creates nothing, Yes creates it empty and writable.
Case_MissingFile() {
    MISSING := RunDir . "\files\missing-file\new.txt"
    DirCreate(RunDir . "\files\missing-file")
    OpenAnswer(check, button) {
        local box, text
        Np3OpenFile("files\missing-file\new.txt", -1, true)
        box := WaitDlg("Notepad3", 5)
        if !ExpectTrue(check . ": question", box)
            return
        text := DlgGetText(box, 18083) ; IDC_INFOBOXTEXT
        ExpectTrue(check . ": text", InStr(text, "create this file"), Esc(text))
        DlgEnd(box, button)
        Sleep(500)
    }

    OpenAnswer("No", IDNO)
    ExpectTrue("No: not created", !FileExist(MISSING))
    ExpectTrue("No: the document stays", !InStr(WinGetTitle("ahk_id " . Np3Hwnd), "new.txt"), WinGetTitle("ahk_id " . Np3Hwnd))

    OpenAnswer("Yes", IDYES)
    ExpectTrue("Yes: created empty", FileExist(MISSING) && FileGetSize(MISSING) = 0)
    ExpectTrue("Yes: opened", InStr(WinGetTitle("ahk_id " . Np3Hwnd), "new.txt"), WinGetTitle("ahk_id " . Np3Hwnd))
    ExpectTrue("Yes: writable", !Sci(2140)) ; SCI_GETREADONLY
    Sci(2329) ; SCI_NEWLINE
    Np3Save()
    Expect("Yes: saved", FileRead(MISSING, "UTF-8"), GetDocText())
}
