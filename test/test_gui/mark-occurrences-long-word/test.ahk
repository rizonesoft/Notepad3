; Mark Occurrences of the current word: a word of 5000 letters marks nothing and Notepad3 keeps running;
; a short word is still marked (Edit.cpp EditMarkAll, the current-word pattern buffer).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; Runs of indicator ind with a non-zero value.
CountIndicator(ind) {
    n := 0, pos := 0, len := Sci(2006) ; SCI_GETLENGTH
    while (pos < len) {
        if Sci(2507, ind, pos) ; SCI_INDICATORVALUEAT
            n += 1
        e := Sci(2509, ind, pos) ; SCI_INDICATOREND
        if (e <= pos)
            break
        pos := e
    }
    return n
}
WaitMarks(atLeast, timeoutMs := 3000) {
    start := A_TickCount, n := 0
    while (A_TickCount - start < timeoutMs) {
        n := CountIndicator(8) ; INDIC_NP3_MARK_OCCURANCE
        if (atLeast && n >= atLeast)
            break
        Sleep(100)
    }
    return n
}

long := ""
VarSetStrCapacity(&long, 5000)
Loop 500
    long .= "abcdefghij"

Np3Start()
SetDocText(long . "`r`nshort other short other short`r`n")

Sci(2160, 100, 100) ; caret inside the long word
marks := WaitMarks(0, 2000)
ExpectTrue("long word - Notepad3 keeps running", ProcessExist(Np3Pid) && WinExist("ahk_id " . Np3Hwnd))
Expect("long word - nothing marked", marks, 0)
Expect("long word - document unchanged", Sci(2006), 5000 + 2 + 29 + 2)

pos := Sci(2167, 1) + 2 ; SCI_POSITIONFROMLINE: inside the first "short"
Sci(2160, pos, pos)
marks := WaitMarks(3)
ExpectTrue("short word - marked", marks >= 2, marks . " marked runs")
ExpectTrue("short word - 'other' not marked", !Sci(2507, 8, Sci(2167, 1) + 7))

Np3Finish()
