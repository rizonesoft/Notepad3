; Sort Lines on a selection, the whole document and a rectangular selection with column sort,
; with remove duplicates, unique-only, unite duplicates and remove blank lines: text and selection.
Case_SortLinesOptions() {
    Np3OpenFile("files\sort-lines-options\input.txt")
    base := GetDocText()
    Expect("fixture loaded", base, "pear`nApple`nbanana`napple`n`n  `nbanana`ncherry`nPear`n")

    ; Sort dialog ids: 100 asc, 101 desc, 102 shuffle, 103 unite dup, 104 remove dup, 105 remove unique,
    ; 106 remove empty, 107 remove blank, 108 case, 109 no case, 110 logical, 111 lexicographic, 112 column.
    SortLines(checked*) {
        Np3Cmd(40337) ; IDM_EDIT_SORTLINES
        dlg := WaitDlg("Sort Lines")
        if !dlg
            throw Error("Sort Lines dialog did not open")
        Loop 13
            DlgSetCheck(dlg, 99 + A_Index, false)
        for id in checked
            DlgSetCheck(dlg, id, true)
        if !DlgEnd(dlg)
            throw Error("Sort Lines dialog did not close")
    }
    Anchor() => Sci(2009)   ; SCI_GETANCHOR
    Caret() => Sci(2008)    ; SCI_GETCURRENTPOS
    LineStart(line) => Sci(2167, line)

    ; Whole document, remove duplicates: every copy of a duplicated line goes; the empty line moves to the end.
    SetDocText(base)
    SortLines(100, 104, 108)
    Expect("whole doc, remove duplicates: caret", Caret() . "," . Anchor(), "0,0")
    Expect("whole doc, remove duplicates: text", GetDocText(), "  `napple`nApple`ncherry`npear`nPear`n`n`n")

    ; Selection of lines 2-8, remove unique lines, case-insensitive.
    SetDocText(base)
    Sci(2160, LineStart(1), LineStart(8)) ; SCI_SETSEL
    SortLines(100, 105, 109)
    Expect("selection, unique only: selection", Anchor() . "," . Caret(), "5,37")
    Expect("selection, unique only: text", GetDocText(), "pear`nApple`napple`nbanana`nbanana`n`nPear`n")

    ; Whole document, descending, unite duplicates, case-insensitive.
    SetDocText(base)
    SortLines(101, 103, 109)
    Expect("whole doc, descending unite: text", GetDocText(), "Pear`ncherry`nbanana`napple`n  `n`n")

    ; Whole document, remove blank lines: white-space-only and empty lines go.
    SetDocText(base)
    SortLines(100, 106, 107, 108)
    Expect("whole doc, remove blank lines: text", GetDocText(), "apple`nApple`nbanana`nbanana`ncherry`npear`nPear`n")

    ; Rectangular selection, column sort from column 2, remove blank lines.
    SetDocText("3 zeta`n1 alpha`n   `n2 beta`n")
    Sci(2590, 2)                 ; SCI_SETRECTANGULARSELECTIONANCHOR: line 0, column 2
    Sci(2588, LineStart(3) + 4)  ; SCI_SETRECTANGULARSELECTIONCARET: line 3, column 4
    ExpectTrue("rectangular selection set", Sci(2372), "SCI_SELECTIONISRECTANGLE is 0")
    SortLines(100, 106, 107, 108, 112)
    rectangular := Sci(2372)
    rectAnchor := Sci(2591) ; SCI_GETRECTANGULARSELECTIONANCHOR
    Expect("rectangular column sort: text", GetDocText(), "1 alpha`n2 beta`n3 zeta`n")
    ExpectTrue("rectangular column sort: selection stays rectangular from column 2", rectangular && rectAnchor = 2, "rectangular " . rectangular . ", anchor " . rectAnchor)

    ; Rectangular selection reaching past short lines: they get no padding, and the rectangle keeps its columns.
    SetDocText("zz long`na`nmm`n")
    Sci(2590, 0)                 ; SCI_SETRECTANGULARSELECTIONANCHOR: line 0, column 0
    Sci(2588, LineStart(2) + 2)  ; SCI_SETRECTANGULARSELECTIONCARET: line 2, at its end
    Sci(2592, 4)                 ; SCI_SETRECTANGULARSELECTIONCARETVIRTUALSPACE: column 6
    SortLines(100, 108, 112)
    Expect("rectangular sort of short lines: text", GetDocText(), "a`nmm`nzz long`n")
    Expect("rectangular sort of short lines: caret line 2, column 6", Sci(2372) . "," . Sci(2591) . "," . Sci(2589) . "," . Sci(2593), "1,0," . (LineStart(2) + 6) . ",0")

    ; Shuffle moves empty lines like the others and ignores the remove options it disables:
    ; the lines stay the same, and the empty ones are not always last.
    shuffle := "a`n`nb`n`nc"
    Loop 20 {
        SetDocText(shuffle)
        SortLines(102, 106, 107)
        text := GetDocText()
        ; Sort() takes a trailing delimiter as the last item's end: the added one keeps a trailing empty line an item
        Expect("shuffle " . A_Index . ": same lines", Sort(text . "`n"), Sort(shuffle . "`n"))
        emptyInline := SubStr(text, -2) != "`n`n"
    } Until emptyInline
    ExpectTrue("shuffle: empty lines not always last", emptyInline, "both empty lines were last in 20 shuffles")
}
