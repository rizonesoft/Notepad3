; Sort Lines with umlauts, ß, mixed case and numbers in the standard, case-insensitive and logical
; modes, with the UI language switched at runtime (the comparison uses its locale).
; Expected orders: CompareStringEx with the same flags and a stable sort, per locale.
Case_SortLinesCollation() {
    SortLines(checked*) {
        Np3Cmd(40337) ; IDM_EDIT_SORTLINES
        dlg := WaitDlg("", 5) ; the title follows the UI language
        if !dlg
            throw Error("Sort Lines dialog did not open")
        Loop 13
            DlgSetCheck(dlg, 99 + A_Index, false)
        for id in checked
            DlgSetCheck(dlg, id, true)
        if !DlgEnd(dlg)
            throw Error("Sort Lines dialog did not close")
    }

    Lines(s) => StrReplace(s, "|", "`n") . "`n"

    Np3OpenFile("files\sort-lines-collation\input.txt")
    base := GetDocText()
    Expect("fixture loaded", base, Lines("Zebra|äpfel|Apfel|apfel|Straße|Strasse|strasse|item10|item9|Item2|Öl|Ol|oz"))

    expected := Map(
        "en-US", ["apfel|Apfel|äpfel|item10|Item2|item9|Ol|Öl|oz|strasse|Straße|Strasse|Zebra",
                  "Apfel|apfel|äpfel|item10|Item2|item9|Ol|Öl|oz|Straße|Strasse|strasse|Zebra",
                  "apfel|Apfel|äpfel|Item2|item9|item10|Ol|Öl|oz|strasse|Straße|Strasse|Zebra"],
        "de-DE", ["apfel|Apfel|äpfel|item10|Item2|item9|Ol|Öl|oz|strasse|Straße|Strasse|Zebra",
                  "Apfel|apfel|äpfel|item10|Item2|item9|Ol|Öl|oz|Straße|Strasse|strasse|Zebra",
                  "apfel|Apfel|äpfel|Item2|item9|item10|Ol|Öl|oz|strasse|Straße|Strasse|Zebra"],
        "sv-SE", ["apfel|Apfel|item10|Item2|item9|Ol|oz|strasse|Straße|Strasse|Zebra|äpfel|Öl",
                  "Apfel|apfel|item10|Item2|item9|Ol|oz|Straße|Strasse|strasse|Zebra|äpfel|Öl",
                  "apfel|Apfel|Item2|item9|item10|Ol|oz|strasse|Straße|Strasse|Zebra|äpfel|Öl"])
    commands := Map("en-US", 34501, "de-DE", 34504, "sv-SE", 34522) ; IDS_MUI_LANG_*

    ; the UI language is global: English again for the next cases, also after an error
    try {
        for locale in ["de-DE", "sv-SE", "en-US"] {
            if !FileExist(RunDir . "\lng\" . locale . "\np3lng.dll.mui") && locale != "en-US" {
                Warn(locale, "no language pack in the binary folder; skipped")
                continue
            }
            Np3CmdSync(commands[locale])
            want := expected[locale]
            SetDocText(base)
            SortLines(100, 108)
            Expect(locale . " standard", GetDocText(), Lines(want[1]))
            SetDocText(base)
            SortLines(100, 109)
            Expect(locale . " case-insensitive", GetDocText(), Lines(want[2]))
            SetDocText(base)
            SortLines(100, 110)
            Expect(locale . " logical", GetDocText(), Lines(want[3]))
        }
    } finally {
        try {
            Np3Reset() ; closes a Sort Lines dialog an error left open
            Np3CmdSync(commands["en-US"])
        }
    }
}
