; Customize Schemes: alpha and stroke-width values beyond their range are clamped (Styles.cpp
; Sci_ClampAlpha, Style_StrGetStrokeWidth, caret alpha 20..255); the margin style can be edited.
Case_CustomizeSchemesClamp() {
    global TV_GETNEXTITEM := 0x110A, TV_SELECTITEM := 0x110B, TV_GETITEMW := 0x113E

    ; Text of a tree-view item, through memory in Notepad3's process (TVITEMW: 56 bytes on x64, 40 on x86).
    TreeItemText(tv, hItem) {
        x86 := Np3Is32(), size := x86 ? 40 : 56, ptr := x86 ? "UInt" : "Ptr"
        hProc := DllCall("OpenProcess", "UInt", 0x0438, "Int", 0, "UInt", Np3Pid, "Ptr")
        remote := DllCall("VirtualAllocEx", "Ptr", hProc, "Ptr", 0, "UPtr", size + 1024, "UInt", 0x3000, "UInt", 0x04, "Ptr")
        try {
            item := Buffer(size, 0)
            NumPut("UInt", 0x1, item, 0)                          ; TVIF_TEXT
            NumPut(ptr, hItem, item, x86 ? 4 : 8)                 ; hItem
            NumPut(ptr, remote + size, item, x86 ? 16 : 24)       ; pszText
            NumPut("Int", 512, item, x86 ? 20 : 32)               ; cchTextMax
            DllCall("WriteProcessMemory", "Ptr", hProc, "Ptr", remote, "Ptr", item, "UPtr", size, "Ptr", 0)
            SendMessage(TV_GETITEMW, 0, remote, tv)
            text := Buffer(1024, 0)
            DllCall("ReadProcessMemory", "Ptr", hProc, "Ptr", remote + size, "Ptr", text, "UPtr", 1024, "Ptr", 0)
        } finally {
            DllCall("VirtualFreeEx", "Ptr", hProc, "Ptr", remote, "UPtr", 0, "UInt", 0x8000)
            DllCall("CloseHandle", "Ptr", hProc)
        }
        return StrGet(text, "UTF-16")
    }

    ; First item (roots and their children) with exactly this text, or 0; rootName limits the search to one scheme.
    FindTreeItem(tv, wanted, rootName := "") {
        root := SendMessage(TV_GETNEXTITEM, 0, 0, tv) ; TVGN_ROOT
        while root {
            rootText := TreeItemText(tv, root)
            if (rootName = "" || rootText == rootName) {
                if (rootName = "" && rootText == wanted)
                    return root
                child := SendMessage(TV_GETNEXTITEM, 4, root, tv) ; TVGN_CHILD
                while child {
                    if (TreeItemText(tv, child) == wanted)
                        return child
                    child := SendMessage(TV_GETNEXTITEM, 1, child, tv) ; TVGN_NEXT
                }
            }
            root := SendMessage(TV_GETNEXTITEM, 1, root, tv)
        }
        return 0
    }

    ; Selects a style, replaces its value and applies it with Preview; returns false when not found.
    ApplyStyle(dlg, tv, name, value, rootName := "") {
        item := FindTreeItem(tv, name, rootName)
        if !ExpectTrue("style found: " . name, item)
            return false
        SendMessage(TV_SELECTITEM, 9, item, tv) ; TVGN_CARET
        Sleep(100)
        DlgSetText(dlg, 18069, value) ; IDC_STYLEEDIT
        SendMessage(WM_COMMAND, 18062, 0, , "ahk_id " . dlg) ; IDC_PREVIEW
        Sleep(300)
        return true
    }

    ; Value shown for a style after selecting another one and coming back.
    ShownValue(dlg, tv, name) {
        SendMessage(TV_SELECTITEM, 9, SendMessage(TV_GETNEXTITEM, 0, 0, tv), tv)
        Sleep(100)
        SendMessage(TV_SELECTITEM, 9, FindTreeItem(tv, name), tv)
        Sleep(100)
        return DlgGetText(dlg, 18069)
    }

    Np3OpenFile("files\customize-schemes-clamp\input.txt")
    Np3Cmd(41003) ; IDM_VIEW_SCHEMECONFIG
    dlg := WaitDlg("Scheme", 5)
    if !dlg {
        Fail("Customize Schemes", "did not open")
        return
    }
    tv := DlgItem(dlg, 18053) ; IDC_STYLELIST
    indic := 8 ; INDIC_NP3_MARK_OCCURANCE (INDICATOR_CONTAINER)

    if ApplyStyle(dlg, tv, "Mark Occurrences (Indicator)", "fore:#00FF00; alpha:300; alpha2:-7; indic_plain; size:999") {
        Expect("mark occurrences: indicator style plain", Sci(2081, indic), 0) ; SCI_INDICGETSTYLE
        Expect("mark occurrences: alpha 300 -> 255", Sci(2524, indic), 255) ; SCI_INDICGETALPHA
        Expect("mark occurrences: alpha2 -7 -> 0", Sci(2559, indic), 0) ; SCI_INDICGETOUTLINEALPHA
        ; Scintilla rejects stroke widths above strokeWidthMax (1000, scintilla\src\Indicator.h), so that is the clamped value
        Expect("mark occurrences: size 999 -> stroke 1000", Sci(2752, indic), 1000) ; SCI_INDICGETSTROKEWIDTH
    }
    if ApplyStyle(dlg, tv, "Mark Occurrences (Indicator)", "fore:#00FF00; alpha:100; alpha2:100; indic_plain; size:0")
        Expect("mark occurrences: size 0 -> stroke 100", Sci(2752, indic), 100)

    if ApplyStyle(dlg, tv, "Caret (Color, Size 1-20)", "fore:#FF0000; alpha:5") {
        Expect("caret: alpha 5 -> 20", Format("0x{:08X}", Sci(2754, 40) & 0xFFFFFFFF), "0x140000FF") ; SCI_GETELEMENTCOLOUR SC_ELEMENT_CARET
        shown := ShownValue(dlg, tv, "Caret (Color, Size 1-20)")
        ExpectTrue("caret: stored value clamped", InStr(shown, "alpha:20"), "value [" . shown . "]")
    }

    ; The base margin style fills only keys the current scheme (Text Files: fore:#008080) leaves undefined.
    if ApplyStyle(dlg, tv, "Margins and Line Numbers", "fore:#112233; back:#445566") {
        Expect("base margin: line-number back applies", Format("0x{:06X}", Sci(2482, 33)), "0x665544") ; SCI_STYLEGETBACK STYLE_LINENUMBER
        Expect("base margin: Text Files keeps its own fore", Format("0x{:06X}", Sci(2481, 33)), "0x808000") ; SCI_STYLEGETFORE
        shown := ShownValue(dlg, tv, "Margins and Line Numbers")
        ExpectTrue("base margin: edited value kept", InStr(shown, "#112233") && InStr(shown, "#445566"), "value [" . shown . "]")
    }
    if ApplyStyle(dlg, tv, "Margins and Line Numbers", "font:Consolas; size:-2; fore:#123456", "Text Files")
        Expect("Text Files margin: line-number fore applies", Format("0x{:06X}", Sci(2481, 33)), "0x563412")

    DlgEnd(dlg, IDCANCEL) ; restores the styles from before the dialog
    Manual("clamped values on screen", "mark occurrences with alpha:300 render opaque, the caret with alpha:5 stays faintly visible")
}
