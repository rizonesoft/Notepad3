; View > Dark Mode toggles and survives a restart (WinThemeDarkMode: 1 dark, 2 light); with no PrintColorMode
; in the INI the print color mode default follows it: 1 (invert light) when dark, 3 (colour on white) when light.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

InitMenu() => SendMessage(0x0116, DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr"), 0, , "ahk_id " . Np3Hwnd)
DarkChecked() {
    InitMenu()
    return MenuChecked(41057) ; IDM_VIEW_WIN_DARK_MODE
}
; Combo 34 of the Page Setup dialog holds Settings.PrintColorMode as its selection; "" without a printer.
PrintColorMode() {
    Np3Cmd(40017) ; IDM_FILE_PAGESETUP
    dlg := WaitDlg("Page Setup", 5)
    if !dlg {
        other := WaitDlg("", 1)
        if other
            DlgEnd(other, IDOK)
        return ""
    }
    mode := SendMessage(0x0147, 0, 0, DlgItem(dlg, 34)) ; CB_GETCURSEL
    DlgEnd(dlg, IDCANCEL)
    return mode
}
ExpectPrintMode(check, want) {
    mode := PrintColorMode()
    if (mode = "")
        Warn(check, "Page Setup did not open (no printer?)")
    else
        Expect(check, mode, want)
}
ToggleDark() {
    Np3Cmd(41057)
    warnBox := WaitDlg("", 3) ; style-reset warning, OK/Cancel
    if !warnBox
        throw Error("no style-reset warning on Dark Mode toggle")
    DlgEnd(warnBox, IDOK)
    Sleep(500)
}

Np3Start('"input.txt"')
InitMenu()
s := MenuState(41057)
if (s = -1 || (s & 3)) {
    Warn("dark mode", "View > Dark Mode is unavailable on this system (menu state " . s . ")")
    Np3Finish()
}
ExpectTrue("light: menu unchecked", !DarkChecked())
ExpectPrintMode("light: print color mode default", 3)
ToggleDark()
ExpectTrue("toggled: menu checked", DarkChecked())
Np3Close()
Expect("toggled: INI WinThemeDarkMode", IniRead("settings.ini", "Settings", "WinThemeDarkMode", ""), 1)
Expect("toggled: INI has no PrintColorMode", IniRead("settings.ini", "Settings", "PrintColorMode", "none"), "none")

Np3Start('"input.txt"')
ExpectTrue("restart dark: menu checked", DarkChecked())
ExpectPrintMode("restart dark: print color mode default", 1)
ToggleDark()
ExpectTrue("toggled back: menu unchecked", !DarkChecked())
Np3Close()
Expect("toggled back: INI WinThemeDarkMode", IniRead("settings.ini", "Settings", "WinThemeDarkMode", ""), 2)

Manual("dark mode look", "window, menus and dialogs switch between dark and light colours")
Np3Finish()
