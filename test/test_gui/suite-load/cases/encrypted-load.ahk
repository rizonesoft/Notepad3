; Encrypted files, by passphrase and by master key: a wrong one can be retried; giving up offers the raw data, and
; declining that keeps the previous document. A canceled Open dialog does not drop the encryption of the document.
Case_EncryptedLoad() {
    DIR := RunDir . "\files\encrypted-load"
    MARKER := "encrypted load marker"
    DirCreate(DIR)
    WriteText(DIR . "\other.txt", "another document`n")

    ; Saves the marker text encrypted with the passphrase "file-pass" and, when given, a master key.
    CreateEncrypted(name, master) {
        local dlg
        WriteText(DIR . "\" . name, MARKER . "`n")
        Np3OpenFile("files\encrypted-load\" . name)
        Np3Cmd(43702) ; IDM_SETPASS
        dlg := WaitDlg("Encryption", 5)
        if !dlg
            throw Error("Set Encryption Passphrase showed no dialog")
        DlgSetText(dlg, 18074, "file-pass") ; IDC_PWD_EDIT1
        DlgSetCheck(dlg, 18078, true)       ; IDC_PWD_CHECK2, encrypt using passphrase
        if (master != "") {
            DlgSetText(dlg, 18075, master)  ; IDC_PWD_EDIT2
            DlgSetCheck(dlg, 18077, true)   ; IDC_PWD_CHECK1, set new master key
        }
        DlgEnd(dlg)
        Sci(2329) ; SCI_NEWLINE
        Np3Save()
        ExpectTrue(name . ": stored encrypted", IsEncrypted(name))
    }
    IsEncrypted(name) => !InStr(FileRead(DIR . "\" . name, "CP0"), "marker")
    ; Loads the file from another document: the current file would not be loaded again.
    OpenEncrypted(name) {
        Np3OpenFile("files\encrypted-load\other.txt")
        Np3OpenFile("files\encrypted-load\" . name, -1, true)
    }
    ; Answers the passphrase prompt; key "" cancels it.
    AnswerPrompt(check, key, useMaster := false) {
        local dlg := WaitDlg("Decrypt File", 5)
        if !ExpectTrue(check . ": passphrase prompt", dlg)
            return
        if (key != "") {
            DlgSetText(dlg, 18076, key)           ; IDC_PWD_EDIT3
            DlgSetCheck(dlg, 18079, useMaster)    ; IDC_PWD_CHECK3, decrypt using the master key
        }
        DlgEnd(dlg, key != "" ? IDOK : IDCANCEL)
    }
    AnswerBox(check, part, button) {
        local box := WaitDlg("Notepad3", 5), text
        if !ExpectTrue(check . ": box", box)
            return
        text := DlgGetText(box, 18083) ; IDC_INFOBOXTEXT
        ExpectTrue(check . ": box text", InStr(text, part), Esc(text))
        DlgEnd(box, button)
    }
    WaitTitle(name) {
        local start := A_TickCount
        while (A_TickCount - start < 5000) {
            if InStr(WinGetTitle("ahk_id " . Np3Hwnd), name)
                break
            Sleep(100)
        }
        Sleep(300)
        return InStr(WinGetTitle("ahk_id " . Np3Hwnd), name)
    }
    ExpectRaw(check, name) {
        ExpectTrue(check . ": file loaded", WaitTitle(name), WinGetTitle("ahk_id " . Np3Hwnd))
        ExpectTrue(check . ": raw data", Sci(2006) > 0 && !InStr(GetDocText(), "marker"), "length " . Sci(2006)) ; SCI_GETLENGTH
        local dlg := WaitDlg("", 0.5)
        ExpectTrue(check . ": no further dialog", !dlg, dlg ? WinGetTitle("ahk_id " . dlg) . " - " . Esc(WinGetText("ahk_id " . dlg)) : "")
    }

    for variant in [["passphrase", "file.txt", "file-pass", false], ["master key", "master.txt", "master-pass", true]] {
        kind := variant[1], name := variant[2], key := variant[3], useMaster := variant[4]
        CreateEncrypted(name, useMaster ? key : "")
        plain := GetDocText()

        check := kind . ", wrong then right"
        OpenEncrypted(name)
        AnswerPrompt(check, "wrong", useMaster)
        AnswerBox(check, "incorrect", 4) ; IDRETRY
        AnswerPrompt(check . " (retry)", key, useMaster)
        ExpectTrue(check . ": file loaded", WaitTitle(name), WinGetTitle("ahk_id " . Np3Hwnd))
        Expect(check . ": text", GetDocText(), plain)

        check := kind . ", wrong then Cancel"
        OpenEncrypted(name)
        AnswerPrompt(check, "wrong", useMaster)
        AnswerBox(check, "incorrect", IDCANCEL)
        AnswerBox(check . " (raw)", "raw data", IDOK)
        ExpectRaw(check, name)

        check := kind . ", prompt canceled"
        OpenEncrypted(name)
        AnswerPrompt(check, "")
        AnswerBox(check . " (raw)", "raw data", IDOK)
        ExpectRaw(check, name)

        check := kind . ", raw data declined"
        OpenEncrypted(name)
        AnswerPrompt(check, "")
        AnswerBox(check, "raw data", IDCANCEL)
        AnswerBox(check . " (report)", "Error loading", IDOK)
        ExpectTrue(check . ": previous file stays", WaitTitle("other.txt"), WinGetTitle("ahk_id " . Np3Hwnd))
        Expect(check . ": previous text stays", GetDocText(), "another document`n")

        check := kind . ", Open dialog canceled"
        OpenEncrypted(name)
        AnswerPrompt(check, key, useMaster)
        WaitTitle(name)
        Np3Cmd(40001) ; IDM_FILE_OPEN
        dlg := WaitDlg("Open", 5)
        if ExpectTrue(check . ": Open dialog", dlg)
            ExpectTrue(check . ": Open dialog closed", DlgEnd(dlg, IDCANCEL))
        Sci(2329)
        changed := GetDocText()
        Np3Save()
        ExpectTrue(check . ": saved encrypted", !Sci(2159) && IsEncrypted(name)) ; SCI_GETMODIFY
        OpenEncrypted(name)
        AnswerPrompt(check . " (reopened)", key, useMaster)
        WaitTitle(name)
        Expect(check . ": the change is saved", GetDocText(), changed)
    }
}
