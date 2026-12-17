; Emacs fill-column sets the long-line markers (_SetFileVars in src\uchardet\EncodingDetection.cpp): a
; single value is one edge line; FileVars_ParseStr reads at most 31 characters, an unquoted value up to
; the first blank, a quoted one as a column list. A long list opens without a crash.
; The INI marks long lines at 80 with one edge line (LongLineMode=1).
Case_ModelineFillColumn() {
    EdgeMode() => Sci(2362)                 ; SCI_GETEDGEMODE: 1 EDGE_LINE, 3 EDGE_MULTILINE
    EdgeColumn() => Sci(2360)               ; SCI_GETEDGECOLUMN
    MultiEdgeColumn(i) => Sci(2749, i)      ; SCI_GETMULTIEDGECOLUMN, -1 beyond the last
    WaitTitle(part, timeoutMs := 5000) {
        start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            if InStr(WinGetTitle("ahk_id " . Np3Hwnd), part)
                return true
            Sleep(100)
        }
        return false
    }
    OpenFile(name) {
        Np3OpenFile("files\modeline-fill-column\" . name)
        if !WaitTitle(name)
            Fail(name . ": loaded", "title: " . WinGetTitle("ahk_id " . Np3Hwnd))
    }

    OpenFile("fill72.txt")
    Expect("fill-column 72: edge mode line", EdgeMode(), 1)
    Expect("fill-column 72: edge column", EdgeColumn(), 72)

    ; "7 7 7 ..." (129 characters): the value ends at the first blank
    OpenFile("fill7.txt")
    Sleep(500)
    ExpectTrue("fill-column 7 7 7 ...: Notepad3 keeps running", ProcessExist(Np3Pid), "process exited")
    Expect("fill-column 7 7 7 ...: document loaded", Sci(2154), 3) ; SCI_GETLINECOUNT
    Expect("fill-column 7 7 7 ...: edge mode line", EdgeMode(), 1)
    Expect("fill-column 7 7 7 ...: edge column", EdgeColumn(), 7)

    ; "10 20 ... 350" quoted (130 characters): the first 31 characters "10 20 30 40 50 60 70 80 90 100 " give 10 columns
    OpenFile("fillvector.txt")
    Sleep(500)
    ExpectTrue("quoted fill-column list: Notepad3 keeps running", ProcessExist(Np3Pid), "process exited")
    Expect("quoted fill-column list: edge mode multiline", EdgeMode(), 3)
    columns := ""
    Loop 11
        columns .= (A_Index > 1 ? " " : "") . MultiEdgeColumn(A_Index - 1)
    Expect("quoted fill-column list: edge columns", columns, "10 20 30 40 50 60 70 80 90 100 -1")
}
