; Word autocomplete: case variants and words with non-letters after the root are listed in ASCII
; upper-case byte order, without duplicates; the list stays open while typing.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

AutocText() {
    r := SciRemote(2610, 0, , 256) ; SCI_AUTOCGETCURRENTTEXT
    return StrGet(r[2], "UTF-8")
}

; Reads the list by moving its selection down until it stops or wraps to the top.
ReadList() {
    items := []
    last := -1
    Loop 30 {
        idx := Sci(2445) ; SCI_AUTOCGETCURRENT
        if (idx <= last)
            break
        items.Push(AutocText())
        last := idx
        Sci(2300) ; SCI_LINEDOWN moves the list selection while it is active (ScintillaBase::KeyCommand)
        Sleep(30)
    }
    return items
}

Join(arr, sep := "|") {
    s := ""
    for v in arr
        s .= (A_Index > 1 ? sep : "") . v
    return s
}

Np3Start('"input.txt"')
base := GetDocText()
SetDocText(base . "al")
len := Sci(2006)
Sci(2160, len, len)
Np3CmdSync(40384) ; IDM_EDIT_COMPLETEWORD
if !ExpectTrue("list shown for root 'al'", Sci(2102)) ; SCI_AUTOCACTIVE
    Np3Finish()

items := ReadList()
Info("list", Join(items))
upper := []
seen := Map()
dups := ""
for w in items {
    upper.Push(StrUpper(w))
    if seen.Has(w)
        dups .= w . " "
    seen[w] := true
}
; Equal upper-case keys (ALPHA, Alpha, alpha) may come in any order; the keys themselves are ordered.
Expect("order by upper-case bytes", Join(upper), "AL9|ALPHA|ALPHA|ALPHA|ALPHABET|ALPINE|AL_X")
ExpectTrue("no word twice", dups = "", "duplicates: " . dups)
for w in ["alpha", "Alpha", "ALPHA", "alphabet", "alpine", "al_x", "al9"]
    ExpectTrue("listed: " . w, seen.Has(w))

; Typing narrows the root; the list stays open on a matching word.
Sci(2101) ; SCI_AUTOCCANCEL
Np3CmdSync(40384)
PostMessage(0x0102, Ord("p"), 0, SciHwnd()) ; WM_CHAR: typed text, independent of focus
Sleep(300)
ExpectTrue("list open after typing 'p'", Sci(2102))
cur := Sci(2102) ? AutocText() : ""
ExpectTrue("selection matches 'alp'", InStr(cur, "alp") = 1, "current item [" . cur . "]")
Manual("selection while typing", "move the list selection to 'alphabet' and keep typing 'h': the selected word stays selected and the list does not flicker to another word")
Sci(2101)
Np3Finish()
