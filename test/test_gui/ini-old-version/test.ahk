; An INI with SettingsVersion 0 loads zoom (relative points, Zoom=2 is 120%), the long-line marker (on by
; default before version 2) and FileWatchingMode (old numbering: 2 is auto-reload, now 3) as before;
; the same keys with SettingsVersion 5 keep their values.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; [Window] keys carry the virtual-screen size as Notepad3 (PerMonitorV2) sees it; AutoHotkey's own SysGet
; is system-DPI-scaled and differs on a scaled display.
VirtualScreenKey() {
    old := DllCall("SetThreadDpiAwarenessContext", "Ptr", -4, "Ptr") ; DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
    res := DllCall("GetSystemMetrics", "Int", 78) . "x" . DllCall("GetSystemMetrics", "Int", 79)
    DllCall("SetThreadDpiAwarenessContext", "Ptr", old, "Ptr")
    return res
}
Info("window key prefix", VirtualScreenKey() . " (system-DPI SysGet: " . SysGet(78) . "x" . SysGet(79) . ")")
WriteIni(version, zoom) {
    res := VirtualScreenKey()
    IniWrite(version, "settings.ini", "Settings", "SettingsVersion")
    IniWrite(2, "settings.ini", "Settings", "FileWatchingMode")
    try IniDelete("settings.ini", "Settings", "MarkLongLines")
    for key, value in Map("PosX", 100, "PosY", 100, "SizeX", 800, "SizeY", 600, "Zoom", zoom)
        IniWrite(value, "settings.ini", "Window", res . " " . key)
}
; Preselected radio of the File Change Notification dialog (IDC_RADIO_BTN_A 18200 + mode).
DialogMode() {
    Np3Cmd(42022) ; IDM_SET_CHANGENOTIFY
    dlg := WaitDlg("File Change Notification")
    if !dlg
        return "no dialog"
    mode := "none"
    Loop 5
        if DlgIsChecked(dlg, 18199 + A_Index)
            mode := A_Index - 1
    DlgEnd(dlg, IDCANCEL)
    return mode
}

; --- SettingsVersion 0 ---
WriteIni(0, 2)
Np3Start('"watched.txt"')
Expect("version 0: Zoom=2 is 120% (Scintilla zoom level 2)", Sci(2374), 2) ; SCI_GETZOOM
Expect("version 0: long-line marker on by default, column 60", Sci(2362) . "," . Sci(2360), "1,60") ; SCI_GETEDGEMODE, SCI_GETEDGECOLUMN
Sleep(800)
FileAppend("line 2`n", "watched.txt")
reloaded := false
start := A_TickCount
while (A_TickCount - start < 5000 && !reloaded) {
    Sleep(100)
    reloaded := (GetDocText() == "line 1`nline 2`n")
}
ExpectTrue("version 0: FileWatchingMode=2 reloads automatically", reloaded && !WinExist("ahk_class #32770 ahk_pid " . Np3Pid))
Expect("version 0: File Change Notification dialog shows auto-reload", DialogMode(), 3)
Np3Close()

; --- SettingsVersion 5: values as written ---
WriteIni(5, 120)
Np3Start('"watched.txt"')
Expect("version 5: Zoom=120 is level 2", Sci(2374), 2)
Expect("version 5: long-line marker off by default", Sci(2362), 0)
Expect("version 5: FileWatchingMode=2 is the message box", DialogMode(), 2)
Np3Finish()
