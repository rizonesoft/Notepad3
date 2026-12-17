; Vim and Emacs modelines apply their settings; encoding detection on large files (setup.ps1 writes them).
; The suite's INI and the case set tab width 4, indent 4, tabs as spaces, no word wrap, long-line marker at 80.
Case_ModelinesEncoding() {
    ; Word Wrap off and Tabs as Spaces on while the case runs (global settings)
    Np3CmdSync(41005), Np3CmdSync(42010) ; IDM_VIEW_WORDWRAP off, IDM_SET_TABSASSPACES on
    try
        Checks()
    finally
        try Np3CmdSync(41005), Np3CmdSync(42010) ; back to the suite's defaults

    Checks() {
        TabState() => "ts=" . Sci(2121) . " indent=" . Sci(2123) . " usetabs=" . Sci(2125) . " wrap=" . (Sci(2269) != 0) ; GETTABWIDTH, GETINDENT, GETUSETABS, GETWRAPMODE

        ; Tab width, indent and use-tabs belong to the Scintilla document, which loading replaces after
        ; FileVars_Apply (_PrepareDocBuffer, then CreateNewDocument): this line shows whether INI values survive too.
        Np3OpenFile("files\modelines-encoding\plain.txt")
        Info("plain file: tab width, indent, tabs, wrap (INI: ts=4 indent=4 usetabs=0 wrap=0)", TabState())

        Np3OpenFile("files\modelines-encoding\vim.txt")
        Expect("vim modeline: tab width, indent, tabs, wrap", TabState(), "ts=3 indent=6 usetabs=1 wrap=1")
        Expect("vim modeline: tw sets the long-line marker", Sci(2360), 50) ; SCI_GETEDGECOLUMN

        Np3OpenFile("files\modelines-encoding\emacs.txt")
        ; tab-width without c-basic-indent sets the indent to 0 (indent follows the tab width)
        Expect("emacs file variables: tab width, indent, tabs, wrap", TabState(), "ts=5 indent=0 usetabs=1 wrap=1")

        EncodingMenu() {
            SendMessage(0x0116, DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr"), 0, , "ahk_id " . Np3Hwnd) ; WM_INITMENU runs MsgInitMenu
            for id, name in Map(40100, "ANSI", 40101, "UTF-16 LE", 40102, "UTF-16 BE", 40103, "UTF-8", 40104, "UTF-8 signature")
                if MenuChecked(id)
                    return name
            return "other"
        }

        Np3OpenFile("files\modelines-encoding\large-utf8.txt")
        Expect("large UTF-8 file: line count", Sci(2154), 80001)
        Expect("large UTF-8 file without signature: detected encoding", EncodingMenu(), "UTF-8")

        Np3OpenFile("files\modelines-encoding\large-ansi.txt")
        if (DllCall("GetACP", "UInt") = 1252)
            Expect("large Windows-1252 file: detected encoding", EncodingMenu(), "ANSI")
        else
            Warn("large Windows-1252 file", "system ANSI code page is " . DllCall("GetACP", "UInt") . ", not 1252; detected: " . EncodingMenu())
        ; text survives the conversion: "Gr" + U+00F6 + U+00DF + "ere"
        Expect("large Windows-1252 file: text decoded", SubStr(GetFirstLine(), 1, 7), "Gr" . Chr(0xF6) . Chr(0xDF) . "ere")

        GetFirstLine() {
            endPos := Sci(2136, 0) ; SCI_GETLINEENDPOSITION
            return StrGet(SciRemote(2182, endPos + 1, , endPos + 1)[2], endPos, "UTF-8") ; SCI_GETTEXT of the first line
        }
    }
}
