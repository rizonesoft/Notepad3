; Select Scheme and Set Encoding lists are ordered by the collation of the UI language, after a
; runtime language switch too.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

CmpLinguistic(locale, a, b) => DllCall("CompareStringEx", "WStr", locale, "UInt", 1, "WStr", a, "Int", -1, "WStr", b, "Int", -1, "Ptr", 0, "Ptr", 0, "Ptr", 0, "Int") - 2 ; NORM_IGNORECASE

; Sort keys of the encodings: the full "Ax;Display;Name" resource strings, by display field.
EncodingKeys(lang) {
    file := A_ScriptDir . "\..\..\..\language\np3_" . lang . "\encode_" . lang . ".rc"
    keys := Map()
    for line in StrSplit(FileRead(file, "UTF-8"), "`n", "`r") {
        if !RegExMatch(line, '^\s*IDS_ENC_\w+\s+"(.*)"\s*$', &m)
            continue
        full := StrReplace(m[1], '""', '"')
        parts := StrSplit(full, ";")
        if parts.Length < 2
            continue
        display := parts[2]
        keys[display] := keys.Has(display) ? "" : full ; an ambiguous display name is not checked
    }
    return keys
}

ReadList(dlg, id) {
    rows := []
    for row in StrSplit(ListViewGetContent("Col1", DlgItem(dlg, id)), "`n")
        rows.Push(row)
    return rows
}

; Checks adjacent keys are non-decreasing; returns the count of pairs whose ordinal order differs.
CheckOrder(check, locale, keys) {
    bad := "", ordinalDiff := 0
    Loop keys.Length - 1 {
        a := keys[A_Index], b := keys[A_Index + 1]
        if (a = "" || b = "")
            continue
        if CmpLinguistic(locale, a, b) > 0
            bad .= "[" . a . "] > [" . b . "]; "
        if (StrCompare(StrLower(a), StrLower(b), true) > 0)
            ordinalDiff++
    }
    ExpectTrue(check, bad = "", bad)
    return ordinalDiff
}

Np3Start('"input.txt"')
langs := [["en-US", "en_us", 34501], ["de-DE", "de_de", 34504]] ; IDS_MUI_LANG_*
for lang in langs {
    locale := lang[1]
    if (locale != "en-US") && !FileExist(RunDir . "\lng\" . locale . "\np3lng.dll.mui") {
        Warn(locale, "no language pack in the binary folder; skipped")
        continue
    }
    Np3CmdSync(lang[3])

    Np3Cmd(41001) ; IDM_VIEW_SCHEME
    dlg := WaitDlg("", 5)
    if !dlg {
        Fail(locale . " Select Scheme", "dialog did not open")
        continue
    }
    Info(locale . " Select Scheme title", WinGetTitle("ahk_id " . dlg))
    rows := ReadList(dlg, 18053) ; IDC_STYLELIST
    DlgEnd(dlg, IDCANCEL)
    sorted := []
    Loop rows.Length - 3
        sorted.Push(rows[A_Index + 3]) ; the first three rows are fixed
    n := CheckOrder(locale . " schemes ordered (" . rows.Length . " rows)", locale, sorted)
    Info(locale . " schemes", n . " adjacent pairs where lower-case ordinal order differs")

    Np3Cmd(40105) ; IDM_ENCODING_SELECT
    dlg := WaitDlg("", 5)
    if !dlg {
        Fail(locale . " Set Encoding", "dialog did not open")
        continue
    }
    Info(locale . " Set Encoding title", WinGetTitle("ahk_id " . dlg))
    rows := ReadList(dlg, 18031) ; IDC_ENCODINGLIST
    DlgEnd(dlg, IDCANCEL)
    keyOf := EncodingKeys(lang[2])
    keys := [], unmapped := 0
    for row in rows {
        display := RegExReplace(row, " \(CP-\d+\)$") ; suffix of the system ANSI/OEM entries
        if keyOf.Has(display) && keyOf[display] != ""
            keys.Push(keyOf[display])
        else
            keys.Push(""), unmapped++
    }
    if unmapped
        Info(locale . " encodings", unmapped . " rows not matched to a unique resource string; not checked")
    ExpectTrue(locale . " encoding rows mapped", rows.Length > 20 && unmapped < rows.Length / 4, rows.Length . " rows, " . unmapped . " unmapped")
    n := CheckOrder(locale . " encodings ordered (" . rows.Length . " rows)", locale, keys)
    Info(locale . " encodings", n . " adjacent pairs where lower-case ordinal order differs")
}
Np3CmdSync(34501)
Manual("other languages", "switch to a language with a non-Latin script (ja-JP, ru-RU): both lists look ordered to a native reader")
Np3Finish()
