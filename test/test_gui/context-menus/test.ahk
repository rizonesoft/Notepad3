; Context menus in the text, the bookmark margin, the menu bar and the status bar, and from the keyboard
; (no mouse position): each menu opens at the reported point, or the caret, offset by one pixel.
; The messages are posted as Windows sends them for a right-click (MsgContextMenu, src\Notepad3.cpp),
; so the test needs no real mouse input or focus.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; Physical pixels, as Notepad3 (per-monitor DPI aware) passes them to TrackPopupMenuEx.
DllCall("SetThreadDpiAwarenessContext", "Ptr", -4, "Ptr")

Rect(hwnd) {
    r := Buffer(16)
    DllCall("GetWindowRect", "Ptr", hwnd, "Ptr", r)
    return { l: NumGet(r, 0, "Int"), t: NumGet(r, 4, "Int"), r: NumGet(r, 8, "Int"), b: NumGet(r, 12, "Int") }
}
CursorPos() {
    p := Buffer(8)
    DllCall("GetCursorPos", "Ptr", p)
    return { x: NumGet(p, 0, "Int"), y: NumGet(p, 4, "Int") }
}
ClientToScreen(hwnd, x, y) {
    p := Buffer(8)
    NumPut("Int", x, p, 0), NumPut("Int", y, p, 4)
    DllCall("ClientToScreen", "Ptr", hwnd, "Ptr", p)
    return { x: NumGet(p, 0, "Int"), y: NumGet(p, 4, "Int") }
}
MakeLParam(x, y) => ((y & 0xFFFF) << 16) | (x & 0xFFFF)

; Checks that a popup menu opened with a corner at (x+1, y+1); a menu flipped at a screen edge
; has its right or bottom edge there. Cursor-based menus pass x = "" to use the cursor at open time.
ExpectMenuAt(check, x, y) {
    menu := WinWait("ahk_class #32768", , 2)
    if !menu {
        Fail(check, "no popup menu opened")
        return
    }
    if (x = "") {
        c := CursorPos()
        x := c.x, y := c.y
    }
    m := Rect(menu)
    tol := 4
    ; a menu that does not fit before the monitor's right edge is moved left to end there
    mon := DllCall("MonitorFromPoint", "Int64", (y << 32) | (x & 0xFFFFFFFF), "UInt", 2, "Ptr")
    mi := Buffer(40, 0), NumPut("UInt", 40, mi, 0)
    DllCall("GetMonitorInfo", "Ptr", mon, "Ptr", mi)
    monR := NumGet(mi, 12, "Int")
    okX := Abs(m.l - (x + 1)) <= tol || Abs(m.r - (x + 1)) <= tol || (m.r = monR && m.l <= x + 1)
    okY := Abs(m.t - (y + 1)) <= tol || Abs(m.b - (y + 1)) <= tol
    ExpectTrue(check, okX && okY, Format("menu at ({},{})-({},{}), expected a corner at ({},{})", m.l, m.t, m.r, m.b, x + 1, y + 1))
    PostMessage(0x0100, 0x1B, 0, menu) ; WM_KEYDOWN VK_ESCAPE to the menu window
    if !WinWaitClose("ahk_id " . menu, , 1) {
        PostMessage(0x001F, 0, 0, , "ahk_id " . Np3Hwnd) ; WM_CANCELMODE to the owner
        if !WinWaitClose("ahk_id " . menu, , 2)
            Fail(check . ": menu closes", "the popup menu stayed open")
    }
    Sleep(200)
}

Np3Start('"input.txt"')
sciWnd := SciHwnd()
s := Rect(sciWnd)
margins := 0
Loop 5
    margins += Sci(2243, A_Index - 1) ; SCI_GETMARGINWIDTHN
lineHeight := Sci(2279, 0)            ; SCI_TEXTHEIGHT

; text area: WM_CONTEXTMENU from the editor with the screen point
x := s.l + margins + 40, y := s.t + lineHeight + lineHeight // 2
PostMessage(0x007B, sciWnd, MakeLParam(x, y), , "ahk_id " . Np3Hwnd)
ExpectMenuAt("text area", x, y)

; bookmark margin: a right-click there sends SCN_MARGINRIGHTCLICK; the menu opens at the cursor
w0 := Sci(2243, 0), w1 := Sci(2243, 1)
if (w1 > 0) {
    cx := w0 + w1 // 2, cy := lineHeight // 2
    sp := ClientToScreen(sciWnd, cx, cy)
    DllCall("SetCursorPos", "Int", sp.x, "Int", sp.y) ; the menu opens at the real cursor
    PostMessage(0x0204, 0x0002, MakeLParam(cx, cy), sciWnd) ; WM_RBUTTONDOWN
    PostMessage(0x0205, 0, MakeLParam(cx, cy), sciWnd)      ; WM_RBUTTONUP
    ExpectMenuAt("bookmark margin", "", "")
} else
    Warn("bookmark margin", "the bookmark margin has no width; ShowBookmarkMargin did not apply")

; menu bar (non-client area): WM_NCRBUTTONDOWN on an empty spot right of the menu items
mbi := Buffer(48, 0)
NumPut("UInt", 48, mbi, 0)
if DllCall("GetMenuBarInfo", "Ptr", Np3Hwnd, "Int", -3, "Int", 0, "Ptr", mbi) { ; OBJID_MENU
    barR := NumGet(mbi, 12, "Int"), barT := NumGet(mbi, 8, "Int"), barB := NumGet(mbi, 16, "Int")
    x := barR - 20, y := (barT + barB) // 2
    PostMessage(0x00A4, 5, MakeLParam(x, y), , "ahk_id " . Np3Hwnd) ; WM_NCRBUTTONDOWN, HTMENU
    ExpectMenuAt("menu bar", x, y)
} else
    Fail("menu bar", "GetMenuBarInfo failed: no menu bar")

; status bar: WM_CONTEXTMENU from the status bar with the screen point
try {
    sb := ControlGetHwnd("msctls_statusbar321", "ahk_id " . Np3Hwnd)
    r := Rect(sb)
    x := (r.l + r.r) // 2, y := (r.t + r.b) // 2
    PostMessage(0x007B, sb, MakeLParam(x, y), , "ahk_id " . Np3Hwnd)
    ExpectMenuAt("status bar", x, y)
} catch
    Warn("status bar", "no status bar control found")

; keyboard (Shift+F10, menu key): WM_CONTEXTMENU with (-1,-1), the menu opens at the caret
pos := Sci(2167, 1) + 6 ; SCI_POSITIONFROMLINE: line 2, column 6
Sci(2025, pos)          ; SCI_GOTOPOS
caret := ClientToScreen(sciWnd, Sci(2164, 0, pos), Sci(2165, 0, pos)) ; SCI_POINTXFROMPOSITION, SCI_POINTYFROMPOSITION
PostMessage(0x007B, sciWnd, 0xFFFFFFFF, , "ahk_id " . Np3Hwnd)
ExpectMenuAt("keyboard context menu at the caret", caret.x, caret.y)

Manual("right-click route", "right-click the text, margin, menu bar and status bar and press Shift+F10: the menus appear as in the automated checks")
Manual("tray icon", "with Minimize to Tray on, minimize and right-click the tray icon: the menu opens at the cursor")
Manual("monitors", "repeat a right-click on a second monitor with a different scaling")
Np3Finish()
