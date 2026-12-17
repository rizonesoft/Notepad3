; Find Next and Find Previous (dialog button, F3, Shift+F3, Ctrl+F3), then close the dialog: the selection and
; the scroll position stay where the search left them. Replace with wrap-around asks once and continues.
Case_FindNextPrevClose() {
    SelText() => Sci(2143) . "-" . Sci(2145) ; SCI_GETSELECTIONSTART, SCI_GETSELECTIONEND
    TargetSel(line) {
        start := Sci(2167, line) + 4 ; "    target here"
        return start . "-" . (start + 6)
    }
    FirstVisible() => Sci(2152) ; SCI_GETFIRSTVISIBLELINE
    ; A dialog of the instance other than the given one (the InfoBox), or 0.
    OtherDlg(exclude, timeoutMs := 1500) {
        start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
                if (hwnd != exclude)
                    return hwnd
            Sleep(50)
        }
        return 0
    }
    OpenFindDlg(cmd, title, find, replace := "") {
        Np3Cmd(cmd)
        dlg := WaitDlg(title, 3)
        if !dlg
            throw Error(title . " dialog did not open")
        for id in [18004, 18005, 18006, 18007, 18009, 18011, 18012, 18013, 18014, 18015]
            if DlgItem(dlg, id)
                DlgSetCheck(dlg, id, false)
        DlgSetText(dlg, 18002, find) ; IDC_FINDTEXT
        if (replace != "")
            DlgSetText(dlg, 18003, replace) ; IDC_REPLACETEXT
        return dlg
    }
    Key(keys) {
        SafeSend(keys)
        Sleep(400)
    }

    Np3OpenFile("files\find-next-prev-close\input.txt")
    dlg := OpenFindDlg(40375, "Find Text", "target") ; IDM_EDIT_FIND
    PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg) ; Find Next button
    Sleep(400)
    Expect("find next (button)", SelText(), TargetSel(10))
    WinActivate("ahk_id " . dlg)
    Key("{F3}")
    Expect("F3", SelText(), TargetSel(120))
    Key("+{F3}")
    Expect("Shift+F3", SelText(), TargetSel(10))
    Key("{F3}")
    Key("{F3}")
    Expect("F3 twice", SelText(), TargetSel(190))
    ExpectTrue("no wrap or not-found box", !OtherDlg(dlg, 300))

    sel := SelText(), top := FirstVisible()
    Info("before close", "selection " . sel . ", first visible line " . top)
    if WinExist("ahk_id " . dlg)
        DlgEnd(dlg, IDCANCEL)
    Sleep(500)
    Expect("close: selection stays", SelText(), sel)
    Expect("close: first visible line stays", FirstVisible(), top)

    WinActivate("ahk_id " . Np3Hwnd)
    ControlFocus(SciHwnd())
    Key("+{F3}")
    Expect("editor Shift+F3", SelText(), TargetSel(120))
    Key("^{F3}") ; CMD_FINDNEXTSEL: the selection becomes the pattern
    Expect("editor Ctrl+F3", SelText(), TargetSel(190))

    ; Replace: caret at line 1; Replace selects, replaces line 1 and 2, wraps to line 0 with one prompt, replaces it.
    Np3OpenFile("files\find-next-prev-close\replace.txt")
    Sci(2025, Sci(2167, 1)) ; SCI_GOTOPOS line 1
    dlg := OpenFindDlg(40379, "Replace Text", "foo", "bar") ; IDM_EDIT_REPLACE
    prompts := 0, notFound := 0
    Loop 4 {
        PostMessage(WM_COMMAND, 18017, 0, , "ahk_id " . dlg) ; IDC_REPLACE
        Sleep(400)
        while (box := OtherDlg(dlg, 600)) {
            text := DlgItem(box, 18083) ? DlgGetText(box, 18083) : WinGetText("ahk_id " . box) ; IDC_INFOBOXTEXT
            if InStr(text, "restarting search")
                prompts += 1
            else if InStr(text, "No match")
                notFound += 1
            else
                Info("other box", text)
            DlgEnd(box, IDOK)
            Sleep(300)
        }
    }
    Expect("replace: wrap prompts", prompts, 1)
    Expect("replace: text", GetDocText(), FileRead(FixtureDir . "\files\find-next-prev-close\expected-replace.txt", "UTF-8"))
    Info("replace: not-found boxes after the last match", notFound)
    DlgEnd(dlg, IDCANCEL)

    Manual("scroll view", "with the dialog open, F3 through matches far apart: the view scrolls each match into sight and does not jump back on close")
}
