; A text file with an extension from the binary list (Styles.cpp Style_MaybeBinaryFile) gets no line-ending
; and no indentation warning, and its indentation is still detected; the same text as .txt is warned about.
Case_BinaryExtensionWarnings() {
    ; Inconsistent-indentation warning and indentation detection on while the case runs (global settings)
    ; Tab Settings dialog (IDD_MUI_TABSETTINGS): its OK also stores the tab values it shows, which follow
    ; the current document, so it runs on an empty one.
    IndentChecks(on) {
        Np3Cmd(42011) ; IDM_SET_TABSETTINGS
        dlg := WaitDlg("Tab Settings")
        if !dlg
            throw Error("Tab Settings dialog did not open")
        DlgSetCheck(dlg, 18103, on) ; IDC_WARN_INCONSISTENT_INDENTS
        DlgSetCheck(dlg, 18104, on) ; IDC_AUTO_DETECT_INDENTS
        if !DlgEnd(dlg)
            throw Error("Tab Settings dialog did not close")
    }
    IndentChecks(true)
    try
        Checks()
    finally
        try Np3Reset(), IndentChecks(false) ; on an empty document

    Checks() {
        ; Loads a file into the running instance without waiting for the load: a warning box may hold it.
        StartOn(file) => Np3OpenFile(file, -1, true)
        ; Titles of the warning dialogs that appear within the time, each closed with Cancel. The question
        ; whether to load a file with an unknown extension is answered with Yes and not listed: only a
        ; loaded file reaches the checks.
        CloseDialogs(timeoutMs := 2500) {
            titles := "", start := A_TickCount
            while (A_TickCount - start < timeoutMs) {
                dlg := WinExist("ahk_class #32770 ahk_pid " . Np3Pid)
                if dlg {
                    unknown := InStr(WinGetText("ahk_id " . dlg), "unknown")
                    if !unknown
                        titles .= "[" . WinGetTitle("ahk_id " . dlg) . "]"
                    PostMessage(WM_COMMAND, unknown ? IDYES : IDCANCEL, 0, , "ahk_id " . dlg)
                    WinWaitClose("ahk_id " . dlg, , 2)
                    start := A_TickCount
                }
                Sleep(100)
            }
            return titles
        }

        mixed := "one`r`ntwo`nthree`r`n`tfour`r`n    five`r`n`tsix`r`n    seven`r`n"
        for ext in ["iso", "pdb", "txt"]
            WriteText(RunDir . "\mixed." . ext, mixed)
        WriteText(RunDir . "\model.obj", "v 1 2 3`r`n    a`r`n    b`r`n    c`r`n    d`r`n")
        WriteText(RunDir . "\model.txt", "v 1 2 3`r`n    a`r`n    b`r`n    c`r`n    d`r`n")

        for ext in ["iso", "pdb"] {
            StartOn("mixed." . ext)
            Expect("mixed." . ext . " - no warning", CloseDialogs(), "")
            Expect("mixed." . ext . " - loaded", Sci(2154), 8) ; SCI_GETLINECOUNT
        }

        StartOn("mixed.txt")
        titles := CloseDialogs()
        ExpectTrue("mixed.txt - line ending warning", InStr(titles, "Inconsistent Line Endings"), titles)
        ExpectTrue("mixed.txt - indentation warning", InStr(titles, "Inconsistent Indentation"), titles)

        StartOn("model.obj")
        Expect("model.obj - no warning", CloseDialogs(), "")
        Expect("model.obj - spaces detected (Use Tabs off)", Sci(2084), 0) ; SCI_GETUSETABS

        StartOn("model.txt")
        Expect("model.txt - no warning", CloseDialogs(), "")
        Expect("model.txt - spaces detected (Use Tabs off)", Sci(2084), 0)
    }
}
