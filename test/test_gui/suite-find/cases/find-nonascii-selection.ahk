; A non-ASCII selection becomes the find text unchanged, in a UTF-8 and in an ANSI (cp1252) document;
; Replace All with non-ASCII text writes the expected bytes in the file's own encoding.
Case_FindNonasciiSelection() {
    ; ids: IDC_FINDTEXT 18002, IDC_REPLACETEXT 18003, IDC_FINDREGEXP 18009, IDC_REPLACEALL 18019
    selected := "Gr" . Chr(0xFC) . Chr(0xDF) . "e " . Chr(0x20AC)
    search := "Stra" . Chr(0xDF) . "e"
    replacement := "G" . Chr(0xE4) . Chr(0xDF) . "chen"

    ; Selects the first selLen bytes, opens Find and checks the find text, then runs Replace All and saves.
    CheckFile(check, file, selLen, expectedFile, encoding := -1) {
        Np3OpenFile("files\find-nonascii-selection\" . file, encoding)
        Sci(2160, 0, selLen) ; SCI_SETSEL
        Np3Cmd(40375) ; IDM_EDIT_FIND
        dlg := WaitDlg("Find Text")
        if !dlg {
            Fail(check . ": Find dialog opens")
            return
        }
        Sleep(300)
        Expect(check . ": selection becomes the find text", DlgGetText(dlg, 18002), selected)
        DlgEnd(dlg, IDCANCEL)

        Sci(2160, 0, 0)
        Np3Cmd(40379) ; IDM_EDIT_REPLACE
        dlg := WaitDlg("Replace Text")
        if !dlg {
            Fail(check . ": Replace dialog opens")
            return
        }
        Sleep(300)
        FindDefaults(dlg) ; options as in a fresh instance; earlier cases change them
        DlgSetCheck(dlg, 18009, false)
        DlgSetText(dlg, 18002, search)
        DlgSetText(dlg, 18003, replacement)
        PostMessage(WM_COMMAND, 18019, 0, , "ahk_id " . dlg) ; Replace All may end in a modal box
        Sleep(800)
        for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid) {
            if (hwnd = dlg)
                continue
            Info(check . ": box after Replace All", StrReplace(WinGetText("ahk_id " . hwnd), "`r`n", " | "))
            DlgEnd(hwnd, IDOK)
        }
        DlgEnd(dlg, IDCANCEL)
        Np3Save()
        ExpectFile(check . ": Replace All result on disk", RunDir . "\files\find-nonascii-selection\" . file, FixtureDir . "\files\find-nonascii-selection\" . expectedFile)
    }

    CheckFile("UTF-8", "input_utf8.txt", 11, "expected_utf8.txt")
    if (DllCall("GetACP", "UInt") = 1252)
        CheckFile("ANSI", "input_ansi.txt", 11, "expected_ansi.txt", 0) ; CPI_ANSI_DEFAULT, as /ansi
    else
        Warn("ANSI", "system code page is " . DllCall("GetACP", "UInt") . ", the ANSI case needs 1252")
}
