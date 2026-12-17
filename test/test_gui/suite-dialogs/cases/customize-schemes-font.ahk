; Customize Schemes: Select Font for the current lexer's default, a normal style and the global default
; (each gets its own font dialog title), foreground and background colors; after OK the editor uses them.
; Dark mode is on: the style keeps the picked foreground, the editor shows it contrasted once.
Case_CustomizeSchemesFont() {
    ; Dark mode on while the case runs (WinThemeDarkMode=2, light, in the suite's INI)
    ToggleDark() {
        Np3Cmd(41057) ; IDM_VIEW_WIN_DARK_MODE, confirmed in a style-reset warning
        box := WaitDlg("", 5)
        if !box || !DlgEnd(box, IDOK)
            throw Error("dark mode: the style-reset warning did not appear or close")
        Sleep(500)
    }
    ToggleDark()
    try
        Checks()
    finally
        try Np3Reset(), ToggleDark() ; back to light, which resets the styles the case changed

    Checks() {
        ; ids: IDC_STYLELIST 18053, IDC_STYLELABEL 18058, IDC_STYLEFORE 18059, IDC_STYLEBACK 18060,
        ; IDC_STYLEFONT 18061, IDC_STYLEEDIT 18069; font dialog cmb1 1136 (face), cmb3 1138 (size);
        ; color dialog COLOR_RED/GREEN/BLUE 706/707/708.
        TVM_GETNEXTITEM := 0x110A, TVM_SELECTITEM := 0x110B

        WaitOtherDlg(known, timeoutMs := 3000) {
            start := A_TickCount
            while (A_TickCount - start < timeoutMs) {
                for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
                    if (hwnd != known)
                        return hwnd
                Sleep(50)
            }
            return 0
        }
        TreeNext(tv, flag, item := 0) => SendMessage(TVM_GETNEXTITEM, flag, item, tv)
        TreeSelect(dlg, tv, item) {
            SendMessage(TVM_SELECTITEM, 9, item, tv) ; TVGN_CARET, sends TVN_SELCHANGED
            Sleep(150)
            return DlgGetText(dlg, 18058)
        }
        ; Opens Select Font, checks the dialog title, picks face and size (empty = keep) and ends with OK or Cancel.
        SelectFont(dlg, check, titleTest, face := "", size := "", ok := true) {
            DlgClick(dlg, 18061)
            fd := WaitOtherDlg(dlg)
            if !fd {
                Fail(check . ": font dialog opens")
                return
            }
            Sleep(300) ; the hook sets the title in WM_INITDIALOG
            title := WinGetTitle("ahk_id " . fd)
            ExpectTrue(check . ": font dialog title", titleTest(title), "title [" . title . "]")
            if (face != "")
                ControlChooseString(face, DlgItem(fd, 1136))
            if (size != "")
                ControlChooseString(size, DlgItem(fd, 1138))
            if !DlgEnd(fd, ok ? IDOK : IDCANCEL)
                Fail(check . ": font dialog closes")
            Sleep(200)
        }
        SelectColor(dlg, check, buttonId, r, g, b) {
            DlgClick(dlg, buttonId)
            cd := WaitOtherDlg(dlg)
            if !cd {
                Fail(check . ": color dialog opens")
                return
            }
            Sleep(300) ; fields set before the dialog finished initialising are overwritten with the initial color
            DlgSetText(cd, 706, r)
            DlgSetText(cd, 707, g)
            DlgSetText(cd, 708, b)
            Sleep(150)
            shown := DlgGetText(cd, 706) . "," . DlgGetText(cd, 707) . "," . DlgGetText(cd, 708)
            Expect(check . ": color dialog holds R,G,B", shown, r . "," . g . "," . b)
            if !DlgEnd(cd, IDOK)
                Fail(check . ": color dialog closes")
            Sleep(200)
        }
        StyleText(dlg) => DlgGetText(dlg, 18069)

        Np3OpenFile("files\customize-schemes-font\input.cpp")
        Np3Cmd(41003) ; IDM_VIEW_SCHEMECONFIG
        dlg := WaitDlg("Scheme")
        if !dlg {
            Fail("Customize Schemes opens")
            return
        }
        tv := DlgItem(dlg, 18053)

        ; The current lexer's node is selected: its default style.
        lexerNode := TreeNext(tv, 9) ; TVGN_CARET
        label := DlgGetText(dlg, 18058)
        ExpectTrue("current lexer's default style is selected", InStr(label, "- Default Style:"), "label [" . label . "]")
        SelectFont(dlg, "lexer default", (t) => RegExMatch(t, "^(\+\+\+ )?.+: .+ Style( \+\+\+)?$"), "Courier New", "12")
        style := StyleText(dlg)
        ExpectTrue("lexer default: font and size in the style", InStr(style, "font:Courier New") && InStr(style, "size:12"), "style [" . style . "]")
        SelectColor(dlg, "lexer default foreground", 18059, 16, 32, 48)
        SelectColor(dlg, "lexer default background", 18060, 240, 224, 208)
        style := StyleText(dlg)
        ExpectTrue("lexer default: colors in the style", InStr(style, "fore:#102030") && InStr(style, "back:#F0E0D0"), "style [" . style . "]")
        ExpectTrue("lexer default: font kept after the color changes", InStr(style, "font:Courier New"), "style [" . style . "]")

        ; A normal style: the first child of the lexer node.
        child := TreeNext(tv, 4, lexerNode) ; TVGN_CHILD
        label := TreeSelect(dlg, tv, child)
        ExpectTrue("normal style selected", InStr(label, "'s  Style:"), "label [" . label . "]")
        SelectFont(dlg, "normal style", (t) => RegExMatch(t, "^(\+\+\+ )?Style '"), "Courier New")
        style := StyleText(dlg)
        ExpectTrue("normal style: font in the style", InStr(style, "font:Courier New"), "style [" . style . "]")

        ; The global default: the root node whose label is the base style.
        node := TreeNext(tv, 0) ; TVGN_ROOT
        found := false
        Loop 200 {
            if !node
                break
            label := TreeSelect(dlg, tv, node)
            if (label = "BASE (Default Style):") {
                found := true
                break
            }
            node := TreeNext(tv, 1, node) ; TVGN_NEXT
        }
        if ExpectTrue("global default style found", found) {
            before := StyleText(dlg)
            SelectFont(dlg, "global default", (t) => RegExMatch(t, "^(\+\+\+ )?BASE \("), , , false)
            Expect("global default: Cancel leaves the style", StyleText(dlg), before)
        }

        ; Back on the lexer node, then OK applies the styles to the editor.
        TreeSelect(dlg, tv, lexerNode)
        Info("lexer default style at OK", StyleText(dlg))
        ExpectTrue("Customize Schemes closes with OK", DlgEnd(dlg, IDOK))
        Sleep(300)
        ; SCI_STYLEGETFORE(STYLE_DEFAULT), BGR: #102030 at DarkModeHiglightContrast 75 is #2C3844 (0.75 * (c - 128) + 128)
        Expect("editor default foreground", Format("0x{:06X}", Sci(2481, 32)), "0x44382C")
        Expect("editor default background", Format("0x{:06X}", Sci(2482, 32)), "0xD0E0F0") ; SCI_STYLEGETBACK
        r := SciRemote(2486, 32, , 128) ; SCI_STYLEGETFONT
        Expect("editor default font", StrGet(r[2], "UTF-8"), "Courier New")

        Manual("rendering", "check the preview and the editor show the font and colors, also with dark mode off")
    }
}
