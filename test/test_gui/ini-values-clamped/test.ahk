; A non-default INI (zoom, long-line limit, opacity, FileCheckInterval, IMEInteraction) loads, and
; out-of-range entries are clamped (Config.cpp LoadSettings).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

ini := RunDir . "\settings.ini"
; [Window] key names carry the virtual-screen size as Notepad3 (PerMonitorV2) sees it; AutoHotkey's own
; SysGet is system-DPI-scaled and differs on a scaled display.
old := DllCall("SetThreadDpiAwarenessContext", "Ptr", -4, "Ptr") ; DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
res := DllCall("GetSystemMetrics", "Int", 78) . "x" . DllCall("GetSystemMetrics", "Int", 79)
DllCall("SetThreadDpiAwarenessContext", "Ptr", old, "Ptr")
Info("window key prefix", res . " (system-DPI SysGet: " . SysGet(78) . "x" . SysGet(79) . ")")
; The zoom key applies only together with a complete window placement.
IniWrite(100, ini, "Window", res . " PosX")
IniWrite(100, ini, "Window", res . " PosY")
IniWrite(800, ini, "Window", res . " SizeX")
IniWrite(600, ini, "Window", res . " SizeY")
IniWrite(1, ini, "Settings", "MarkLongLines")
IniWrite(1, ini, "Settings", "TransparentMode")

Alpha(hwnd) {
    alpha := 0, flags := 0
    if !DllCall("GetLayeredWindowAttributes", "Ptr", hwnd, "Ptr", 0, "UChar*", &alpha, "UInt*", &flags)
        return "not layered"
    return (flags & 2) ? alpha : "no LWA_ALPHA"
}

FileCheckIntervalShown() {
    Np3Cmd(42022) ; IDM_SET_CHANGENOTIFY
    dlg := WaitDlg("", 5)
    if !dlg
        return "(dialog did not open)"
    v := DlgGetText(dlg, 18135) ; IDC_FILE_CHECK_INTERVAL
    DlgEnd(dlg, IDCANCEL)
    return v
}

; Each case: INI value, then the expected effect; zoom levels are round(1100 * (percent - 100) / 10000).
cases := [
    ["in range", 150, 120, 60, 5000, 0, 6, 120, 153, 5000, 0],
    ["out of range", 5000, 99999, 5, 50, 7, 99, 8192, 26, 200, 1],
    ["below range", 1, 120, 100, 999999999999, -1, -10, 120, 255, 172800000, 0]]
for c in cases {
    IniWrite(c[2], ini, "Window", res . " Zoom")
    IniWrite(c[3], ini, "Settings", "LongLinesLimit")
    IniWrite(c[4], ini, "Settings2", "OpacityLevel")
    IniWrite(c[5], ini, "Settings2", "FileCheckInterval")
    IniWrite(c[6], ini, "Settings2", "IMEInteraction")
    Np3Start('"input.txt"')
    name := c[1]
    Expect(name . ": zoom " . c[2] . "%", Sci(2374), c[7]) ; SCI_GETZOOM
    Expect(name . ": LongLinesLimit " . c[3], Sci(2360), c[8]) ; SCI_GETEDGECOLUMN
    ExpectTrue(name . ": long-line marker on", Sci(2362) != 0, "edge mode " . Sci(2362)) ; SCI_GETEDGEMODE
    Expect(name . ": OpacityLevel " . c[4], Alpha(Np3Hwnd), c[9])
    Expect(name . ": FileCheckInterval " . c[5], FileCheckIntervalShown(), c[10])
    ; -1 is the automatic choice: inline only for the Korean ANSI code pages.
    expIme := (c[6] = -1 && (DllCall("GetACP") = 949 || DllCall("GetACP") = 1361)) ? 1 : c[11]
    Expect(name . ": IMEInteraction " . c[6], Sci(2678), expIme) ; SCI_GETIMEINTERACTION
    Np3Close()
}
Np3Finish()
