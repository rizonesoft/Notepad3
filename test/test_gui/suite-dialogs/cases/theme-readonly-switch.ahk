; Leaving a theme whose file is read-only: without a style change nothing is exported and no box
; appears; with a change the export error is shown and the switch goes on (Styles.cpp
; Style_DynamicThemesMenuCmd). The case turns Save Settings on: the export runs only then.
Case_ThemeReadonlySwitch() {
    MenuText(id) {
        buf := Buffer(512, 0)
        n := DllCall("GetMenuStringW", "Ptr", DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr"), "UInt", id, "Ptr", buf, "Int", 256, "UInt", 0, "Int") ; MF_BYCOMMAND
        return n ? StrGet(buf, n) : ""
    }
    ; Texts of the boxes that appear within the time, each closed with its default button.
    CloseBoxes(timeoutMs := 2000) {
        texts := "", start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            dlg := WinExist("ahk_class #32770 ahk_pid " . Np3Pid)
            if dlg {
                texts .= "[" . StrReplace(WinGetText("ahk_id " . dlg), "`r`n", " | ") . "]"
                PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
                WinWaitClose("ahk_id " . dlg, , 2)
                start := A_TickCount
            }
            Sleep(100)
        }
        return texts
    }
    Checked(id) {
        RefreshMenus()
        return MenuChecked(id)
    }

    themes := Map()
    Loop Files RunDir . "\Themes\*.ini"
        themes[SubStr(A_LoopFileName, 1, -4)] := A_LoopFileFullPath
    if (themes.Count < 2) {
        Warn("themes", "needs two Themes\*.ini in the binary folder")
        return
    }

    Np3CmdSync(42034) ; IDM_SET_SAVESETTINGS on
    style2nd := false, path := ""
    try
        Checks()
    finally {
        try Np3Reset() ; closes a box a failed check left open
        try Np3CmdSync(42034) ; off first: the switch back exports nothing
        if style2nd
            try Np3CmdSync(41002)
        try Np3CmdSync(37002) ; IDM_THEMES_STD_CFG
        if path
            try FileSetAttrib("-R", path)
    }

    Checks() {
        first := 37003, second := 37004 ; IDM_THEMES_STD_CFG + 1, + 2
        Np3Cmd(first)
        Info("boxes on the first switch", CloseBoxes(1000))
        ExpectTrue("first theme selected", Checked(first))
        name := MenuText(first)
        if !themes.Has(name)
            throw Error("menu item is no theme file: " . name)
        path := themes[name]
        FileSetAttrib("+R", path)

        ; unchanged styles: no export, no box
        Np3Cmd(second)
        Expect("unchanged read-only theme - no box", CloseBoxes(), "")
        ExpectTrue("unchanged read-only theme - switched", Checked(second))

        ; changed styles: the export fails, is reported, and the switch goes on
        Np3Cmd(first)
        Info("boxes on the switch back", CloseBoxes(1000))
        ExpectTrue("back on the read-only theme", Checked(first))
        Np3CmdSync(41002) ; IDM_VIEW_USE2NDDEFAULT: a style change stored in the theme
        style2nd := true
        Np3Cmd(second)
        boxes := CloseBoxes()
        ExpectTrue("changed read-only theme - export error names the file", InStr(boxes, "Error exporting style settings") && InStr(boxes, name . ".ini"), boxes)
        ExpectTrue("changed read-only theme - switched", Checked(second))
    }
}
