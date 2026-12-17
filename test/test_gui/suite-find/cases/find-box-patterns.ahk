; The find box keeps a wildcard pattern and a backslash pattern over closing and reopening the dialog,
; and Find Next Selected (Ctrl+F3) searches the selection literally after a wildcard search
; (FindReplace.cpp).
Case_FindBoxPatterns() {
    OpenFind() {
        Np3Cmd(40375) ; IDM_EDIT_FIND
        dlg := WaitDlg("Find Text")
        if !dlg
            throw Error("Find dialog did not open")
        return dlg
    }
    Uncheck(dlg) {
        for id in [18004, 18005, 18006, 18007, 18009, 18011, 18012, 18013, 18014, 18015]
            if DlgItem(dlg, id)
                DlgSetCheck(dlg, id, false)
    }
    ; A box of the instance other than the find dialog (not found, wrap), closed; its text or "".
    OtherBox(exclude, timeoutMs := 600) {
        start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
                if (hwnd != exclude) {
                    text := StrReplace(WinGetText("ahk_id " . hwnd), "`r`n", " | ")
                    PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . hwnd)
                    WinWaitClose("ahk_id " . hwnd, , 2)
                    return text
                }
            Sleep(50)
        }
        return ""
    }
    ; Searches once with the pattern and the given option checked, then closes and reopens the dialog
    ; three times with an empty selection and reports what the box shows.
    KeepsPattern(check, pattern, optionId, expectedSel) {
        Sci(2160, 0, 0) ; SCI_SETSEL
        dlg := OpenFind()
        Uncheck(dlg)
        DlgSetCheck(dlg, optionId, true)
        DlgSetText(dlg, 18002, pattern) ; IDC_FINDTEXT
        PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
        Sleep(400)
        box := OtherBox(dlg)
        if (expectedSel != "") {
            Expect(check . " - no box on the search", box, "")
            Expect(check . " - found", Sci(2143) . "-" . Sci(2145), expectedSel)
        }
        shown := ""
        Loop 3 {
            if WinExist("ahk_id " . dlg)
                DlgEnd(dlg, IDCANCEL)
            Sleep(200)
            Sci(2160, 0, 0)
            dlg := OpenFind()
            shown .= "[" . DlgGetText(dlg, 18002) . "]"
        }
        Expect(check . " - box after three reopens", shown, "[" . pattern . "][" . pattern . "][" . pattern . "]")
        DlgEnd(dlg, IDCANCEL)
        Sleep(200)
    }

    SetDocText("see a.txt and C:\temp here`r`n")
    KeepsPattern("wildcard *.txt", "*.txt", 18015, "0-9") ; IDC_WILDCARDSEARCH: * is greedy up to .txt
    KeepsPattern("transform backslashes C:\\temp", "C:\\temp", 18007, "") ; IDC_FINDTRANSFORMBS: only the box is checked

    ; Ctrl+F3 after a wildcard search: the selection x? is text, not the pattern "x and one character"
    SetDocText("x? xy x? xy`r`n")
    dlg := OpenFind()
    Uncheck(dlg)
    DlgSetCheck(dlg, 18015, true)
    DlgSetText(dlg, 18002, "x?")
    PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
    Sleep(400)
    OtherBox(dlg)
    DlgEnd(dlg, IDCANCEL)
    Sleep(200)
    Sci(2160, 0, 2)
    Np3Cmd(20027) ; CMD_FINDNEXTSEL
    Sleep(500)
    Expect("Ctrl+F3 after a wildcard search finds the literal selection", Sci(2143) . "-" . Sci(2145), "6-8")
}
