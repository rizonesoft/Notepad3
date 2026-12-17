; Bookmarks: toggle, Next and Previous with wrap-around, clear all; change-history markers: Next and Previous.
Case_BookmarksChangeHistory() {
    Np3OpenFile("files\bookmarks-changehistory\lines.txt")
    CaretLine() => Sci(2166, Sci(2008))
    GotoLine(line) => Sci(2024, line) ; SCI_GOTOLINE
    IsBookmark(line) => (Sci(2046, line) & 0x200) != 0 ; SCI_MARKERGET, MARKER_NP3_BOOKMARK = 9
    HistoryMask(line) => Sci(2046, line) & 0x1E00000   ; SC_MARKNUM_HISTORY_* 21..24
    ; BME_EDIT_BOOKMARKTOGGLE 40254, NEXT 40255, CLEAR 40256, PREV 40257
    Toggle() => Np3CmdSync(40254)
    Next() => Np3CmdSync(40255)
    Prev() => Np3CmdSync(40257)
    InsertAt(pos, text) {
        buf := Buffer(StrPut(text, "UTF-8"))
        StrPut(text, buf, "UTF-8")
        SciRemote(2003, pos, buf) ; SCI_INSERTTEXT
    }

    for line in [2, 5, 8] {
        GotoLine(line)
        Toggle()
    }
    Expect("toggle sets bookmarks on lines 2, 5, 8", IsBookmark(2) . IsBookmark(5) . IsBookmark(8) . IsBookmark(3), "1110")
    GotoLine(0)
    seq := ""
    Loop 4 {
        Next()
        seq .= CaretLine() . " "
    }
    Expect("Next from line 0, four times (wraps)", Trim(seq), "2 5 8 2")
    seq := ""
    Loop 3 {
        Prev()
        seq .= CaretLine() . " "
    }
    Expect("Previous from line 2, three times (wraps)", Trim(seq), "8 5 2")
    GotoLine(5)
    Toggle()
    ExpectTrue("toggle again removes the bookmark", !IsBookmark(5), "line 5 still bookmarked")
    Np3CmdSync(40256)
    ExpectTrue("clear all removes every bookmark", !IsBookmark(2) && !IsBookmark(8), "bookmarks left")

    ; change history: modify lines 3 and 7, navigate with F2 / Shift+F2 (no bookmarks left)
    InsertAt(Sci(2167, 3), "X")
    InsertAt(Sci(2167, 7), "Y")
    ExpectTrue("change history marks the modified lines", HistoryMask(3) && HistoryMask(7) && !HistoryMask(5), "masks 3:" . HistoryMask(3) . " 5:" . HistoryMask(5) . " 7:" . HistoryMask(7))
    GotoLine(0)
    seq := ""
    Loop 3 {
        Next()
        seq .= CaretLine() . " "
    }
    Expect("Next over change-history markers (wraps)", Trim(seq), "3 7 3")
    seq := ""
    Loop 2 {
        Prev()
        seq .= CaretLine() . " "
    }
    Expect("Previous over change-history markers (wraps)", Trim(seq), "7 3")
}
