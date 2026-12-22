; A file above FileLoadWarningMB (default 4) asks once before it opens, and again before an automatic reload.
Case_FileSizeQuestion() {
    LARGE := RunDir . "\files\file-size-question\large.txt"
    DirCreate(RunDir . "\files\file-size-question")
    text := "sixteen letters`n"
    while (StrLen(text) < 5 << 20)
        text .= text
    WriteText(LARGE, text)
    size := StrLen(text)
    AnswerQuestion(check) {
        local box := WaitDlg("Notepad3", 10)
        if !ExpectTrue(check . ": question", box)
            return
        ExpectTrue(check . ": text", InStr(DlgGetText(box, 18083), "large file"), Esc(DlgGetText(box, 18083))) ; IDC_INFOBOXTEXT
        Info(check . ": length while it asks", ControlGetHwndOrZero("Scintilla1", Np3Hwnd) ? Sci(2006) : "") ; SCI_GETLENGTH
        DlgEnd(box, IDYES)
    }
    WaitLength(length) {
        local start := A_TickCount
        while (Sci(2006) != length && A_TickCount - start < 10000)
            Sleep(100)
        return Sci(2006)
    }

    Np3OpenFile("files\file-size-question\large.txt", -1, true)
    AnswerQuestion("open")
    Expect("open: loaded", WaitLength(size), size)
    ExpectTrue("open: asked once", !WaitDlg("", 2))

    SetWatchMode(3)
    f := FileOpen(LARGE, "a")
    f.Write("appended`n")
    f.Close()
    AnswerQuestion("automatic reload")
    Expect("automatic reload: loaded", WaitLength(size + 9), size + 9)
    ExpectTrue("automatic reload: asked once", !WaitDlg("", 2))
}
