; Regex search and replacement through the Replace dialog (PCRE2RegExEngine.cxx): Replace in Selection leaves
; a match crossing the selection end alone, \xHH, \uHHHH and \b in a replacement with a group reference,
; ${name} with an underscore, and whole word with an escaped and an unescaped dot.
Case_RegexReplace() {
    ; Mark Occurrences off while the case runs (a global setting, on in the suite)
    Np3CmdSync(41032) ; IDM_VIEW_MARKOCCUR_ONOFF: off
    try
        Checks()
    finally
        try Np3CmdSync(41032) ; on again

    Checks() {
        ; ids: IDM_EDIT_REPLACE 40379; IDC_FINDTEXT 18002, IDC_REPLACETEXT 18003, IDC_FINDCASE 18004, IDC_FINDWORD 18005,
        ; IDC_FINDSTART 18006, IDC_FINDTRANSFORMBS 18007, IDC_FINDREGEXP 18009, IDC_DOT_MATCH_ALL 18010, IDC_NOWRAP 18011,
        ; IDC_FINDCLOSE 18012, IDC_ALL_OCCURRENCES 18013, IDC_INST_INCR_SEARCH 18014, IDC_WILDCARDSEARCH 18015,
        ; IDC_REPLACEINSEL 18018, IDC_REPLACEALL 18019; InfoBox text IDC_INFOBOXTEXT 18083.

        WaitInfoBox(timeoutMs := 3000) {
            start := A_TickCount
            while (A_TickCount - start < timeoutMs) {
                for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
                    if DlgItem(hwnd, 18083)
                        return hwnd
                Sleep(50)
            }
            return 0
        }

        ; Replace dialog with only regular expression and don't-wrap checked.
        OpenReplace() {
            Np3Cmd(40379)
            dlg := WaitDlg("Replace Text")
            if !dlg {
                Fail("Replace dialog opens")
                throw Error("Replace dialog did not open")
            }
            Sleep(300)
            for id in [18004, 18005, 18006, 18007, 18010, 18012, 18013, 18014, 18015]
                DlgSetCheck(dlg, id, false)
            DlgSetCheck(dlg, 18009, true)
            DlgSetCheck(dlg, 18011, true)
            return dlg
        }

        Selection() => Sci(2143) . "-" . Sci(2145) ; SCI_GETSELECTIONSTART, SCI_GETSELECTIONEND

        ; Posts a replace button and answers its message box, which must contain boxText.
        PressWithBox(dlg, check, id, boxText) {
            PostMessage(WM_COMMAND, id, 0, , "ahk_id " . dlg)
            ib := WaitInfoBox()
            if !ExpectTrue(check . ": message box", ib, "none appeared")
                return
            text := DlgGetText(ib, 18083)
            ExpectTrue(check . ": message text", InStr(text, boxText), "text [" . text . "]")
            DlgEnd(ib, IDOK)
            Sleep(200)
        }

        ; Replace All over the whole document.
        ReplaceAll(dlg, check, text, pattern, replacement, expected) {
            SetDocText(text)
            DlgSetText(dlg, 18002, pattern)
            DlgSetText(dlg, 18003, replacement)
            PressWithBox(dlg, check, 18019, "1 occurrence(s)")
            Expect(check . ": text", GetDocText(), expected)
        }

        ; Find Next from caretPos; a message box fails the check and is closed.
        FindNext(dlg, check, text, pattern, caretPos, expected) {
            SetDocText(text)
            DlgSetText(dlg, 18002, pattern)
            Sci(2025, caretPos) ; SCI_GOTOPOS
            try {
                SendMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg, , , , 3000)
            } catch TimeoutError {
                ib := WaitInfoBox(500)
                Fail(check . ": no message box", ib ? "box [" . DlgGetText(ib, 18083) . "]" : "no answer within 3000 ms")
                if ib
                    DlgEnd(ib, IDOK)
                return
            }
            Expect(check . ": selection", Selection(), expected)
        }

        Np3OpenFile("files\regex-replace\input.txt")
        dlg := OpenReplace()

        ; Replace in Selection over 0-6 of "aaa bbbb": "bbbb" crosses the selection end and stays.
        SetDocText("aaa bbbb")
        DlgSetText(dlg, 18002, "\w+")
        DlgSetText(dlg, 18003, "X")
        WinActivate("ahk_id " . Np3Hwnd)
        Sci(2160, 0, 6) ; SCI_SETSEL
        WinActivate("ahk_id " . dlg) ; the dialog reads the selection when it is activated
        Sleep(200)
        PressWithBox(dlg, "replace in selection, match crossing the end", 18018, "1 occurrence(s)")
        Expect("replace in selection, match crossing the end: text", GetDocText(), "X bbbb")

        ; A group reference sends the replacement through the regex engine's escape handling, not UnSlash.
        ReplaceAll(dlg, "\xHH keeps the next character", "x", "(x)", "$1\x41B", "xAB")
        ReplaceAll(dlg, "\uHHHH keeps the next character", "x", "(x)", "$1\u0041C", "xAC")
        ReplaceAll(dlg, "\b is a backspace", "x", "(x)", "$1\b", "x" . Chr(8))
        ReplaceAll(dlg, "named group with an underscore", "x12y", "(?<a_b>\d+)", "[${a_b}]", "x[12]y")

        ; Whole word: an unescaped dot matches a word character only, an escaped dot stays a literal dot.
        DlgSetCheck(dlg, 18005, true)
        FindNext(dlg, "whole word, escaped dot", "a.b axb", "a\.b", 0, "0-3")
        FindNext(dlg, "whole word, unescaped dot", "a-b axb", "a.b", 0, "4-7")
        DlgSetCheck(dlg, 18005, false)

        DlgEnd(dlg, IDCANCEL)
    }
}
