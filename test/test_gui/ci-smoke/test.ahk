; CI smoke test (test\TestAhkNotepad3.cmd runs it in the Win32 and x64 jobs): Notepad3 starts without
; /f, follows the Notepad3.ini next to it to a copy of test\config\Notepad3_distrib.ini (setup.ps1),
; shows Notepad3.ini in the title, opens and closes the About box, and fills the language menu once on
; its first open.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

distrib := RunDir . "\config\Notepad3_distrib.ini"

Np3Start('"Notepad3.ini"', "")
Pass("main window")

title := WinGetTitle("ahk_id " . Np3Hwnd)
Info("title", title)
ExpectTrue("title names Notepad3", InStr(title, "Notepad3"), title)
ExpectTrue("title names Notepad3.ini", InStr(title, "Notepad3.ini"), title)
ExpectTrue("title names the run folder", InStr(title, RunDir), title)

; The distrib INI's toolbar layout differs from the built-in one: its button count proves the redirect.
toolbarIds := IniRead(distrib, "Settings", "ToolbarButtons")
toolbar := ControlGetHwnd("ToolbarWindow321", "ahk_id " . Np3Hwnd)
Expect("redirect - toolbar buttons from Notepad3_distrib.ini", SendMessage(0x0418, 0, 0, toolbar), StrSplit(toolbarIds, " ").Length) ; TB_BUTTONCOUNT

Np3Cmd(43000) ; IDM_HELP_ABOUT
about := WaitDlg("About Notepad3", 3)
if !about {
    Fail("about box", "not displayed")
} else {
    Pass("about box")
    ExpectTrue("about box closes", DlgEnd(about, IDOK, 2), "still open after IDOK")
}

; The Settings popup (first item IDM_SET_TABSASSPACES) gains the language submenu's three entries on
; its first WM_INITMENUPOPUP, and not again on the next.
if !FileExist(RunDir . "\lng\de-DE\np3lng.dll.mui") {
    Warn("language menu", "no German language pack next to the binary")
} else {
    hMenu := DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr")
    found := false
    Loop DllCall("GetMenuItemCount", "Ptr", hMenu, "Int") {
        pos := A_Index - 1
        popup := DllCall("GetSubMenu", "Ptr", hMenu, "Int", pos, "Ptr")
        if (DllCall("GetMenuItemID", "Ptr", popup, "Int", 0, "UInt") != 42010)
            continue
        found := true
        before := DllCall("GetMenuItemCount", "Ptr", popup, "Int")
        SendMessage(0x0117, popup, pos, , "ahk_id " . Np3Hwnd) ; WM_INITMENUPOPUP
        languages := DllCall("GetSubMenu", "Ptr", popup, "Int", 0, "Ptr")
        english := DllCall("GetMenuState", "Ptr", languages, "UInt", 34501, "UInt", 0, "Int") ; IDS_MUI_LANG_EN_US
        german := DllCall("GetMenuState", "Ptr", languages, "UInt", 34504, "UInt", 0, "Int")  ; IDS_MUI_LANG_DE_DE
        after := DllCall("GetMenuItemCount", "Ptr", popup, "Int")
        SendMessage(0x0117, popup, pos, , "ahk_id " . Np3Hwnd)
        again := DllCall("GetMenuItemCount", "Ptr", popup, "Int")
        ExpectTrue("language menu - English checked", english != -1 && (english & 8), "state " . english)
        ExpectTrue("language menu - German listed", german != -1, "missing")
        Expect("language menu - entries added on first and second open", (after - before) . "," . (again - after), "3,0")
        break
    }
    if !found
        Fail("language menu", "no Settings popup starting with IDM_SET_TABSASSPACES")
}

Np3Close()
; SaveSettings=0 in the distrib INI: exiting leaves the INI as shipped.
ExpectFile("exit with SaveSettings=0 leaves Notepad3_distrib.ini unchanged", distrib, A_ScriptDir . "\..\..\config\Notepad3_distrib.ini")
Np3Finish()
