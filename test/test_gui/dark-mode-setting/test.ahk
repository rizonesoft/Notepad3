; Dark mode setting: auto follows Windows, View > Dark Mode switches to dark or light, the choice saves and
; survives a restart (WinThemeDarkMode: 0 auto, 1 dark, 2 light; the default 0 is saved by removing the key).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

SystemDark() {
    try return RegRead("HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", "AppsUseLightTheme") = 0
    return false
}
; Check marks are set in MsgInitMenu, which runs on WM_INITMENU (not WM_INITMENUPOPUP).
DarkChecked() {
    SendMessage(0x0116, DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr"), 0, , "ahk_id " . Np3Hwnd) ; WM_INITMENU
    return MenuChecked(41057) ? 1 : 0 ; IDM_VIEW_WIN_DARK_MODE
}
; Toggles through the menu command; the scheme-reset warning (OK/Cancel) is confirmed.
ToggleDark() {
    Np3Cmd(41057)
    box := WaitDlg("Notepad3", 3)
    if box
        DlgEnd(box, IDOK)
    Sleep(500)
}
StoredMode() => IniRead("settings.ini", "Settings", "WinThemeDarkMode", 0)

sysDark := SystemDark() ? 1 : 0
Np3Start('"input.txt"')
DarkChecked()
if (MenuState(41057) = -1) {
    Warn("dark mode", "View > Dark Mode is not in the menu (no dark-mode support on this system)")
    Np3Finish()
}
Expect("auto (0): Dark Mode check follows Windows (apps dark = " . sysDark . ")", DarkChecked(), sysDark)
ToggleDark()
first := sysDark ? 2 : 1
Expect("toggle from auto: Dark Mode check flips", DarkChecked(), 1 - sysDark)
Np3Close()
Expect("toggle from auto: saved as WinThemeDarkMode=" . first, StoredMode(), first)

Np3Start('"input.txt"')
Expect("restart: Dark Mode check kept", DarkChecked(), first = 1 ? 1 : 0)
ToggleDark()
second := first = 1 ? 2 : 1
Expect("toggle again: Dark Mode check flips", DarkChecked(), second = 1 ? 1 : 0)
Np3Close()
Expect("toggle again: saved as WinThemeDarkMode=" . second, StoredMode(), second)

Np3Start('"input.txt"')
Expect("second restart: Dark Mode check kept", DarkChecked(), second = 1 ? 1 : 0)
Manual("dark mode look", "in dark and light mode: title bar, menu, toolbar, status bar, editor colors and dialogs use the matching theme")
Np3Finish()
