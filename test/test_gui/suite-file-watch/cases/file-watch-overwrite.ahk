; A save over an external change asks first, also with file watching off: No keeps the file, Yes overwrites it.
Case_FileWatchOverwrite() {
    CHANGED := RunDir . "\files\file-watch-overwrite\changed.txt"
    ; Saves and answers the overwrite question.
    SaveAnswer(check, answer) {
        local box
        Np3Cmd(40006) ; IDM_FILE_SAVE
        box := WaitDlg("Notepad3", 5)
        if !ExpectTrue(check . ": question", box)
            return
        ExpectTrue(check . ": text", InStr(DlgGetText(box, 18083), "changed by another program"), Esc(DlgGetText(box, 18083)))
        DlgEnd(box, answer)
        Sleep(500)
    }

    Np3OpenFile("files\file-watch-overwrite\changed.txt")
    SetWatchMode(0)
    f := FileOpen(CHANGED, "a")
    f.Write("from elsewhere`n")
    f.Close()
    external := FileRead(CHANGED, "UTF-8")
    Sci(2329) ; SCI_NEWLINE
    SaveAnswer("No", IDNO)
    Expect("No: the file keeps the change", FileRead(CHANGED, "UTF-8"), external)
    ExpectTrue("No: the document stays modified", Sci(2159)) ; SCI_GETMODIFY
    SaveAnswer("Yes", IDYES)
    Expect("Yes: the file has the document", FileRead(CHANGED, "UTF-8"), GetDocText())
    ExpectTrue("Yes: the document is saved", !Sci(2159))
}
