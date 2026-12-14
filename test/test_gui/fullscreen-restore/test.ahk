; Full-screen mode (F11, CMD_FULLSCRWINPOS) on and off restores the window position, size, frame,
; menu bar and z-order; a maximized window comes back maximized.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

Np3Start('/pos 120,90,800,560 "input.txt"')

WinRect() {
    WinGetPos(&x, &y, &w, &h, "ahk_id " . Np3Hwnd)
    return x . "," . y . "," . w . "x" . h
}
HasCaption() => (WinGetStyle("ahk_id " . Np3Hwnd) & 0x00C00000) = 0x00C00000 ; WS_CAPTION
IsTopmost() => (WinGetExStyle("ahk_id " . Np3Hwnd) & 0x8) != 0                ; WS_EX_TOPMOST
HasMenu() => DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr") != 0
; Rectangle of the monitor the window is on.
MonitorRect() {
    hMon := DllCall("MonitorFromWindow", "Ptr", Np3Hwnd, "UInt", 2, "Ptr") ; MONITOR_DEFAULTTONEAREST
    mi := Buffer(40, 0)
    NumPut("UInt", 40, mi, 0)
    DllCall("GetMonitorInfo", "Ptr", hMon, "Ptr", mi)
    l := NumGet(mi, 4, "Int"), t := NumGet(mi, 8, "Int"), r := NumGet(mi, 12, "Int"), b := NumGet(mi, 16, "Int")
    return l . "," . t . "," . (r - l) . "x" . (b - t)
}
WaitRect(expected, timeoutMs := 2000) {
    start := A_TickCount
    while (WinRect() != expected && A_TickCount - start < timeoutMs)
        Sleep(50)
    return WinRect()
}

normal := WinRect()
Info("window before", normal)
ExpectTrue("normal window has caption and menu, not topmost", HasCaption() && HasMenu() && !IsTopmost())

Np3CmdSync(20055) ; CMD_FULLSCRWINPOS
monitor := MonitorRect()
Expect("full screen covers the monitor", WaitRect(monitor), monitor)
ExpectTrue("full screen: no caption, no menu, topmost", !HasCaption() && !HasMenu() && IsTopmost(),
    Format("caption {} menu {} topmost {}", HasCaption(), HasMenu(), IsTopmost()))

WinActivate("ahk_id " . Np3Hwnd)
Info("foreground before F11", WinActive("A") = Np3Hwnd ? "Notepad3" : "other window: " . WinGetClass("A"))
SafeSend("{F11}")
if !Expect("F11 restores the position and size", WaitRect(normal), normal)
    Np3CmdSync(20055) ; leave full screen so the checks below start from the normal window
Expect("restored rectangle", WaitRect(normal), normal)
ExpectTrue("restored: caption and menu back, not topmost", HasCaption() && HasMenu() && !IsTopmost(),
    Format("caption {} menu {} topmost {}", HasCaption(), HasMenu(), IsTopmost()))

WinMaximize("ahk_id " . Np3Hwnd)
Sleep(300)
maximized := WinRect()
Np3CmdSync(20055)
Sleep(300)
Np3CmdSync(20055)
Expect("maximized window: rectangle restored", WaitRect(maximized), maximized)
Expect("maximized window: still maximized", WinGetMinMax("ahk_id " . Np3Hwnd), 1)
WinRestore("ahk_id " . Np3Hwnd)
Sleep(300)
Expect("restore from maximized returns to the normal rectangle", WaitRect(normal), normal)

Manual("animation and redraw", "toggle F11 by hand and check there is no flicker or leftover frame, also on a second monitor")
Np3Finish()
