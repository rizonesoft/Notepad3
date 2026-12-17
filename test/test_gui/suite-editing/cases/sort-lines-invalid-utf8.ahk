; Sort Lines on a UTF-8 document with invalid bytes: no line is cut or replaced; the invalid bytes stay as they are.
; The loader reads a file with invalid UTF-8 as ANSI, so the bytes go into the document directly.
Case_SortLinesInvalidUtf8() {
    Np3OpenFile("files\sort-lines-invalid-utf8\input.txt", 6) ; CPI_UTF8, as /utf8
    SciSetBytes(HexBytes("62 FF 78 0A 64 E2 82 0A 61 C3 78 0A 63 0A"))  ; b?x, d + cut sequence, a?x, c
    Expect("lines before", Sci(2154), 5) ; SCI_GETLINECOUNT

    Np3Cmd(40337) ; IDM_EDIT_SORTLINES
    dlg := WaitDlg("Sort Lines")
    Loop 13
        DlgSetCheck(dlg, 99 + A_Index, false)
    DlgSetCheck(dlg, 100, true) ; ascending
    DlgSetCheck(dlg, 108, true) ; case-sensitive
    ExpectTrue("dialog closed", DlgEnd(dlg))

    Expect("lines after", Sci(2154), 5)
    Np3Save()
    ExpectFile("saved bytes", "files\sort-lines-invalid-utf8\input.txt",FixtureDir . "\files\sort-lines-invalid-utf8\expected.txt")
}
