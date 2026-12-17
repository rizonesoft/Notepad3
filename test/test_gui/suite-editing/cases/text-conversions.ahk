; Tabs to Spaces and Spaces to Tabs (all whitespace and indentation only), Column Wrap without a selection
; and Align left, right, center and justify: text, selection and Undo (Edit.cpp EditTabsToSpaces,
; EditSpacesToTabs, EditWrapToColumnEx, EditAlignText).
Case_TextConversions() {
    Np3OpenFile("files\text-conversions\input.txt")
    Expect("LF line endings", Sci(2030), 2) ; SCI_GETEOLMODE, SC_EOL_LF
    Expect("tab width 4", Sci(2121), 4)     ; SCI_GETTABWIDTH
    Caret() => Sci(2008)  ; SCI_GETCURRENTPOS
    Anchor() => Sci(2009) ; SCI_GETANCHOR
    LineStart(line) => Sci(2167, line)
    Undo() => Sci(2176)   ; SCI_UNDO

    ; --- Tabs to Spaces: forward selection of lines 1-2, the selection covers the result ---
    tabbed := "x`n`ta`tb`n  `tc`nend`n"
    SetDocText(tabbed)
    Sci(2160, LineStart(1), LineStart(3))
    Np3CmdSync(40344) ; IDM_EDIT_CONVERTTABS
    Expect("tabs to spaces: text", GetDocText(), "x`n    a   b`n    c`nend`n")
    Expect("tabs to spaces: selection", Anchor() . "," . Caret(), "2,18")
    Undo()
    Expect("tabs to spaces: undo", GetDocText(), tabbed)

    ; Indentation only: the tab after "a" stays.
    SetDocText(tabbed)
    Sci(2160, LineStart(1), LineStart(3))
    Np3CmdSync(40346) ; IDM_EDIT_CONVERTTABS2
    Expect("tabs to spaces, indentation only: text", GetDocText(), "x`n    a`tb`n    c`nend`n")
    Expect("tabs to spaces, indentation only: selection", Anchor() . "," . Caret(), "2,16")

    ; --- Spaces to Tabs: backward selection of lines 1-2, the caret stays at the start ---
    spaced := "x`n        a   b`n  c  d`nend`n"
    SetDocText(spaced)
    Sci(2160, LineStart(3), LineStart(1))
    Np3CmdSync(40345) ; IDM_EDIT_CONVERTSPACES
    Expect("spaces to tabs: text", GetDocText(), "x`n`t`ta`tb`n  c`t d`nend`n")
    Expect("spaces to tabs: selection", Anchor() . "," . Caret(), "15,2")
    Undo()
    Expect("spaces to tabs: undo", GetDocText(), spaced)

    SetDocText(spaced)
    Sci(2160, LineStart(3), LineStart(1))
    Np3CmdSync(40347) ; IDM_EDIT_CONVERTSPACES2
    Expect("spaces to tabs, indentation only: text", GetDocText(), "x`n`t`ta   b`n  c  d`nend`n")
    Expect("spaces to tabs, indentation only: selection", Anchor() . "," . Caret(), "17,2")

    ; --- Column Wrap at 10 without a selection (IDC_COLUMNWRAP 18082): the caret moves with its text ---
    words := "aaa bbb ccc ddd`n"
    SetDocText(words)
    Sci(2025, 12) ; SCI_GOTOPOS: before "ddd"
    Np3Cmd(40322) ; IDM_EDIT_COLUMNWRAP
    dlg := WaitDlg("Column Wrap")
    if !dlg
        throw Error("Column Wrap dialog did not open")
    DlgSetText(dlg, 18082, 10)
    ExpectTrue("column wrap dialog closed", DlgEnd(dlg))
    Expect("column wrap without selection: text", GetDocText(), "aaa bbb `nccc ddd`n")
    Expect("column wrap without selection: caret", Anchor() . "," . Caret(), "13,13")
    Undo()
    Expect("column wrap: undo", GetDocText(), words)

    ; --- Align lines 0-2 (dialog ids 100 left, 101 right, 102 center, 103 justify, 104 justify-ex) ---
    ; Smallest indentation 0, longest line 18 columns.
    para := "  one two`nthree   four fives`n  abc de`nend`n"
    Align(check, button, expected) {
        SetDocText(para)
        Sci(2160, 0, LineStart(3))
        Np3Cmd(40338) ; IDM_EDIT_ALIGN
        dlg := WaitDlg("Align Lines")
        if !dlg
            throw Error("Align dialog did not open")
        Loop 5
            DlgSetCheck(dlg, 99 + A_Index, 99 + A_Index = button)
        ExpectTrue(check . ": dialog closed", DlgEnd(dlg))
        Expect(check . ": text", GetDocText(), expected)
        Expect(check . ": selection", Anchor() . "," . Caret(), "0," . LineStart(3))
    }
    Align("align left", 100, "one two`nthree four fives`nabc de`nend`n")
    Undo()
    Expect("align left: undo", GetDocText(), para)
    Align("align right", 101, "           one two`n  three four fives`n            abc de`nend`n")
    ; Odd extra space count: the spare space goes after the first word.
    Align("align center", 102, "     one  two`n three four fives`n      abc de`nend`n")
    Align("align justify", 103, "one            two`nthree  four  fives`nabc             de`nend`n")
}
