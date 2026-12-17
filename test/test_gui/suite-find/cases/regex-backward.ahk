; Regex Find Previous (PCRE2RegExEngine.cxx FindText, backward branch) through the Replace dialog: reverse
; order, adjacent matches (also plain), zero-length ^ and $, \K, Replace with $1 after a backward find, a 22 MB file.
Case_RegexBackward() {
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
        ; IDC_FINDPREV 18016, IDC_REPLACE 18017; InfoBox text IDC_INFOBOXTEXT 18083.

        WaitInfoBox(timeoutMs := 3000) {
            local start := A_TickCount ; Checks times the large-file search in its own start
            while (A_TickCount - start < timeoutMs) {
                for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
                    if DlgItem(hwnd, 18083)
                        return hwnd
                Sleep(50)
            }
            return 0
        }

        ; Replace dialog with only regular expression and don't-wrap checked: a search that finds nothing shows
        ; its message box instead of wrapping silently.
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

        ; Presses a button and returns after the command ran; a message box fails the check and is closed.
        Press(dlg, check, id, timeoutMs := 3000) {
            try {
                SendMessage(WM_COMMAND, id, 0, , "ahk_id " . dlg, , , , timeoutMs)
                return true
            } catch TimeoutError {
                ib := WaitInfoBox(500)
                Fail(check . ": no message box", ib ? "box [" . DlgGetText(ib, 18083) . "]" : "no answer within " . timeoutMs . " ms")
                if ib
                    DlgEnd(ib, IDOK)
                return false
            }
        }
        Selection() => Sci(2143) . "-" . Sci(2145) ; SCI_GETSELECTIONSTART, SCI_GETSELECTIONEND
        FindPrev(dlg, check, expected) {
            if Press(dlg, check, 18016)
                Expect(check . ": selection", Selection(), expected)
        }
        ; Document, pattern and an empty selection at caretPos.
        Prepare(dlg, text, pattern, caretPos) {
            SetDocText(text)
            DlgSetText(dlg, 18002, pattern)
            Sci(2025, caretPos) ; SCI_GOTOPOS
        }

        Np3OpenFile("files\regex-backward\input.txt")
        dlg := OpenReplace()

        ; A plain pattern from the document end; a found selection makes the next search start one position before it.
        Prepare(dlg, "one cat two cat three cat", "cat", 25)
        FindPrev(dlg, "plain 1", "22-25")
        FindPrev(dlg, "plain 2", "12-15")
        FindPrev(dlg, "plain 3", "4-7")

        ; Adjacent matches: a match lies inside the range, which ends at the selection start (FindReplace.cpp
        ; EditFindPrev), so the match ending there is found and an overlapping one is not, as with Find Next.
        Prepare(dlg, "aaaa", "aa", 4)
        FindPrev(dlg, "adjacent columns 3-4", "2-4")
        FindPrev(dlg, "adjacent columns 1-2", "0-2")
        DlgSetCheck(dlg, 18009, false) ; plain text: Scintilla's search has the same range rule
        Prepare(dlg, "aaaa", "a", 4)
        FindPrev(dlg, "plain adjacent column 4", "3-4")
        FindPrev(dlg, "plain adjacent column 3", "2-3")
        FindPrev(dlg, "plain adjacent column 2", "1-2")
        DlgSetCheck(dlg, 18009, true)

        ; Zero-length matches: the match at the caret is skipped (FindReplace.cpp _FindInTarget, bForceNext).
        Prepare(dlg, "ab`ncd", "$", 5)
        FindPrev(dlg, "dollar from the document end", "2-2")
        Prepare(dlg, "ab`ncd", "^", 3)
        FindPrev(dlg, "caret anchor reaches the document start", "0-0")
        ; At position 0 Find Previous starts at the document end (FindReplace.cpp EditFindPrev).
        Prepare(dlg, "ab`ncd", "^", 0)
        FindPrev(dlg, "caret anchor from position 0", "3-3")

        ; \K: the match starts at the \K position; an attempt whose reported start lies after the search start is skipped.
        Prepare(dlg, "abc abc", "ab\Kc", 7)
        FindPrev(dlg, "\K 1", "6-7")
        FindPrev(dlg, "\K 2", "2-3")

        ; Replace with $1 after Find Previous selected "b2"; Replace then finds the next match forward.
        Prepare(dlg, "a1 b2 c3", "([a-z])\d", 8)
        DlgSetText(dlg, 18003, "$1")
        FindPrev(dlg, "replace: find previous 1", "6-8")
        FindPrev(dlg, "replace: find previous 2", "3-5")
        if Press(dlg, "replace $1", 18017) {
            Expect("replace $1: text", GetDocText(), "a1 b c3")
            Expect("replace $1: next match selected", Selection(), "5-7")
        }
        DlgEnd(dlg, IDCANCEL)

        ; --- Large file: the cost is the distance from the caret to the match, not to the document start ---
        Np3OpenFile("files\regex-backward\large.txt")
        Expect("large file loaded", Sci(2154), 350001) ; SCI_GETLINECOUNT
        dlg := OpenReplace()
        DlgSetText(dlg, 18002, "needle \d+")
        Sci(2025, Sci(2006)) ; caret at the document end
        Sleep(500)
        Sci(2006) ; returns once Notepad3 is idle
        start := A_TickCount
        found := Press(dlg, "large file find previous", 18016, 30000)
        elapsed := A_TickCount - start
        Info("large file find previous", elapsed . " ms")
        if found {
            needle := Sci(2167, 349900) + StrLen("line 349900 the ")
            Expect("large file find previous: selection", Selection(), needle . "-" . (needle + 9))
            ExpectTrue("large file find previous: under 5 s", elapsed < 5000, elapsed . " ms")
        }
        DlgEnd(dlg, IDCANCEL)
    }
}
