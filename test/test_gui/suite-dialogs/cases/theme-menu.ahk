; Themes from the Themes folder are listed in the theme menu and can be selected; the selection is
; radio-checked and the theme's default background applies (Styles.cpp Style_DynamicThemesMenuCmd).
Case_ThemeMenu() {
    MenuText(id) {
        buf := Buffer(512, 0)
        n := DllCall("GetMenuStringW", "Ptr", DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr"), "UInt", id, "Ptr", buf, "Int", 256, "UInt", 0, "Int") ; MF_BYCOMMAND
        return n ? StrGet(buf, n) : ""
    }

    ; "Default Style" background of a theme file as Scintilla reports it (BGR).
    ThemeBack(path) {
        if !RegExMatch(FileRead(path, "UTF-8"), "m)^Default Style=.*?back:#([0-9A-Fa-f]{6})", &m)
            return ""
        rgb := Integer("0x" . m[1])
        return Format("0x{:06X}", ((rgb & 0xFF) << 16) | (rgb & 0xFF00) | (rgb >> 16))
    }

    Back() => Format("0x{:06X}", Sci(2482, 32)) ; SCI_STYLEGETBACK STYLE_DEFAULT

    themes := Map()
    Loop Files RunDir . "\Themes\*.ini"
        themes[SubStr(A_LoopFileName, 1, -4)] := A_LoopFileFullPath
    if !themes.Count {
        Warn("themes", "no Themes\*.ini in the binary folder")
    }

    Np3OpenFile("files\theme-menu\input.txt")
    RefreshMenus()
    ExpectTrue("Standard config checked at start", MenuChecked(37002)) ; IDM_THEMES_STD_CFG
    stdBack := Back()

    ids := []
    Loop themes.Count {
        id := 37002 + A_Index
        name := MenuText(id)
        ExpectTrue("menu item " . id . " is a theme file", themes.Has(name), "menu text [" . name . "]")
        ids.Push(id)
    }
    Expect("no extra theme item", MenuText(37003 + themes.Count), "")

    for id in ids {
        name := MenuText(id)
        Np3CmdSync(id)
        RefreshMenus()
        others := ""
        for other in [37002, ids*]
            if (other != id) && MenuChecked(other)
                others .= other . " "
        ExpectTrue(name . ": checked alone", MenuChecked(id) && others = "", "also checked: " . others)
        if themes.Has(name) && (want := ThemeBack(themes[name])) != ""
            Expect(name . ": default background", Back(), want)
    }

    Np3CmdSync(37002)
    RefreshMenus()
    ExpectTrue("back to Standard config: checked", MenuChecked(37002))
    Expect("back to Standard config: default background", Back(), stdBack)
    Manual("theme look", "open the menu Settings > Themes: the entries show the theme names and the selected one has the radio mark; the editor colors match the theme")
}
