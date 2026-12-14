; Zoom in and out to the limits (10 %, 1000 %): the zoom calltip is shown and positioned for each
; ZoomTooltipPosition (0 upper left, 1 upper right, 2 caret, 3 mouse; _PositionZoomCallTip).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

WorkArea(hwnd) {
    mon := DllCall("MonitorFromWindow", "Ptr", hwnd, "UInt", 2, "Ptr")
    mi := Buffer(40, 0)
    NumPut("UInt", 40, mi)
    DllCall("GetMonitorInfoW", "Ptr", mon, "Ptr", mi)
    return [NumGet(mi, 20, "Int"), NumGet(mi, 24, "Int"), NumGet(mi, 28, "Int"), NumGet(mi, 32, "Int")]
}

; The visible Scintilla calltip window of the instance, or 0.
CallTipHwnd() {
    for hwnd in WinGetList("ahk_class CallTip ahk_pid " . Np3Pid)
        return hwnd
    return 0
}

Rect(hwnd) {
    WinGetPos(&x, &y, &w, &h, "ahk_id " . hwnd)
    return {l: x, t: y, r: x + w, b: y + h, w: w, h: h}
}
; Client area in screen coordinates: the viewport the tip is placed in excludes the scroll bars.
ClientRect(hwnd) {
    rc := Buffer(16, 0)
    DllCall("GetClientRect", "Ptr", hwnd, "Ptr", rc)
    DllCall("ClientToScreen", "Ptr", hwnd, "Ptr", rc)
    l := NumGet(rc, 0, "Int"), t := NumGet(rc, 4, "Int")
    return {l: l, t: t, r: l + NumGet(rc, 8, "Int"), b: t + NumGet(rc, 12, "Int")}
}
RectText(r) => Format("{},{}-{},{}", r.l, r.t, r.r, r.b)
Intersects(a, b) => a.l < b.r && b.l < a.r && a.t < b.b && b.t < a.b

CheckTip(name, mode, mouseX, mouseY) {
    Sleep(300)
    tip := CallTipHwnd()
    if !ExpectTrue(name . ": calltip shown", Sci(2202) && tip, "SCI_CALLTIPACTIVE " . Sci(2202)) ; SCI_CALLTIPACTIVE
        return
    MarginInfo(name)
    t := Rect(tip), e := Rect(SciHwnd()), c := ClientRect(SciHwnd()), wa := WorkArea(Np3Hwnd)
    detail := "tip " . RectText(t) . ", editor client " . RectText(c) . Format(", work area {},{}-{},{}", wa*)
    ExpectTrue(name . ": calltip over the editor", Intersects(t, e), detail)
    if (mode = 1 || mode = 3)
        ExpectTrue(name . ": calltip inside the work area", t.l >= wa[1] && t.t >= wa[2] && t.r <= wa[3] && t.b <= wa[4], detail)
    fits := t.w * 2 < c.r - c.l && t.h * 2 < c.b - c.t
    slack := 16 * A_ScreenDPI // 96 ; the 4 px gap scaled to the DPI, plus the right margin
    if (mode = 1 && fits)
        ExpectTrue(name . ": calltip at the upper right", t.r <= c.r && t.r >= c.r - slack && t.t >= c.t && t.t <= c.t + slack, detail)
    if (mode = 3 && fits) {
        near := 32 * A_ScreenDPI // 96
        ExpectTrue(name . ": calltip next to the mouse", mouseX >= t.l - near && mouseX <= t.r + near && mouseY >= t.t - near && mouseY <= t.b + near,
            detail . ", mouse " . mouseX . "," . mouseY)
    }
}

; Decides whether a misplaced tip is a coordinate mismatch between this script and Notepad3:
; Notepad3's window DPI differs from A_ScreenDPI, or the cursor and physical cursor positions differ.
DpiInfo() {
    aw := DllCall("GetAwarenessFromDpiAwarenessContext", "Ptr", DllCall("GetThreadDpiAwarenessContext", "Ptr"), "Int")
    pt := Buffer(8), ph := Buffer(8)
    DllCall("GetCursorPos", "Ptr", pt)
    DllCall("GetPhysicalCursorPos", "Ptr", ph)
    Info("dpi", Format("A_ScreenDPI {}, AHK awareness {}, Notepad3 window DPI {}, cursor {},{} physical {},{}", A_ScreenDPI, aw,
        DllCall("GetDpiForWindow", "Ptr", Np3Hwnd, "UInt"), NumGet(pt, 0, "Int"), NumGet(pt, 4, "Int"), NumGet(ph, 0, "Int"), NumGet(ph, 4, "Int")))
}
; Margins wider than the client leave no viewport: the upper-right and mouse modes then fall back to Scintilla's anchor.
MarginInfo(name) {
    total := Sci(2156) ; SCI_GETMARGINLEFT
    Loop Sci(2253)     ; SCI_GETMARGINS
        total += Sci(2243, A_Index - 1) ; SCI_GETMARGINWIDTHN
    c := ClientRect(SciHwnd())
    Info(name . ": margins", Format("left margins {} px of a {} px wide client", total, c.r - c.l))
}
Loop MonitorGetCount() {
    MonitorGetWorkArea(A_Index, &l, &t, &r, &b)
    Info("monitor " . A_Index, Format("work area {},{}-{},{}", l, t, r, b))
}

ini := RunDir . "\settings.ini"
for mode in [0, 1, 2, 3] {
    IniWrite(mode, ini, "Settings2", "ZoomTooltipPosition")
    Np3Start('"input.txt"')
    if (mode = 0)
        DpiInfo()
    Sci(2025, Sci(2167, 5)) ; SCI_GOTOPOS start of line 6: the caret is visible
    mouseX := 0, mouseY := 0
    if (mode = 3) {
        e := Rect(SciHwnd())
        mouseX := e.l + e.w // 2, mouseY := e.t + e.h // 2
        SafeMouseMove(mouseX, mouseY, 0)
        MouseGetPos(&mx, &my)
        Info("mode 3: mouse", mx . "," . my . " (moved to " . mouseX . "," . mouseY . ")")
    }
    ; NP3_ZoomIn: +10 % below 200, +25 % below 500, +50 % up to 1000: 10 + 12 + 10 steps
    Loop 32
        Np3CmdSync(41018) ; IDM_VIEW_ZOOMIN
    Expect("mode " . mode . ": zoom level at 1000 %", Sci(2374), 99) ; ZoomPercentToSciLevel(1000)
    CheckTip("mode " . mode . " at 1000 %", mode, mouseX, mouseY)
    Np3CmdSync(41018)
    Expect("mode " . mode . ": zoom level stays at the 1000 % limit", Sci(2374), 99)
    ; -10 % per step from 1000 to 10 %, from a fresh 1000 %
    Np3CmdSync(41020) ; IDM_VIEW_RESETZOOM
    Loop 32
        Np3CmdSync(41018)
    Loop 99
        Np3CmdSync(41019) ; IDM_VIEW_ZOOMOUT
    Expect("mode " . mode . ": zoom level at 10 %", Sci(2374), -10) ; ZoomPercentToSciLevel(10)
    CheckTip("mode " . mode . " at 10 %", mode, mouseX, mouseY)
    Np3CmdSync(41019)
    Expect("mode " . mode . ": zoom level stays at the 10 % limit", Sci(2374), -10)
    Np3CmdSync(41020) ; IDM_VIEW_RESETZOOM
    Expect("mode " . mode . ": reset zoom", Sci(2374), 0)
    Np3Close()
}
Manual("zoom calltip look", "at both limits the calltip text reads 'Zoom: 1000%' / 'Zoom: 10%' and is readable; repeat with the window on a second monitor")
Np3Finish()
