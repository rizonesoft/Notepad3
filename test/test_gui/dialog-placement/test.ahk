; Dialogs larger than the work area or placed off-screen in the INI open inside the work area of
; the main window's monitor (GetCenterOfDlgInParent, SetDlgPos in Dialogs.cpp).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; [left, top, right, bottom] of the work area of the monitor nearest to a window.
WorkArea(hwnd) {
    mon := DllCall("MonitorFromWindow", "Ptr", hwnd, "UInt", 2, "Ptr")
    mi := Buffer(40, 0)
    NumPut("UInt", 40, mi)
    DllCall("GetMonitorInfoW", "Ptr", mon, "Ptr", mi)
    return [NumGet(mi, 20, "Int"), NumGet(mi, 24, "Int"), NumGet(mi, 28, "Int"), NumGet(mi, 32, "Int")]
}

Np3Start('"input.txt"')
wa := WorkArea(Np3Hwnd)
waText := Format("work area {},{}-{},{}", wa*)

; Encoding: 5000 x 5000 is larger than any work area; the top-left corner stays inside it.
Np3Cmd(40105) ; IDM_ENCODING_SELECT
dlg := WaitDlg("", 5)
if !dlg {
    Fail("Encoding dialog", "did not open")
} else {
    WinGetPos(&x, &y, &w, &h, "ahk_id " . dlg)
    Info("Encoding dialog", Format("{},{} {}x{}, {}", x, y, w, h, waText))
    ExpectTrue("Encoding: top-left inside the work area", x >= wa[1] && y >= wa[2] && x < wa[3] && y < wa[4], Format("{},{}, {}", x, y, waText))
    if (w <= wa[3] - wa[1] && h <= wa[4] - wa[2])
        ExpectTrue("Encoding: fits the work area", x + w <= wa[3] && y + h <= wa[4], Format("{},{} {}x{}", x, y, w, h))
    DlgEnd(dlg, IDCANCEL)
}

; Modeless dialogs: an INI position far off-screen is clamped fully into the work area.
for d in [["Find/Replace", 40375, "FindReplaceDlgPos -30000"], ["Customize Schemes", 41003, "CustomSchemesDlgPos 30000"]] {
    Np3Cmd(d[2]) ; IDM_EDIT_FIND, IDM_VIEW_SCHEMECONFIG
    dlg := WaitDlg("", 5)
    if !dlg {
        Fail(d[1] . " dialog", "did not open")
        continue
    }
    Sleep(300)
    WinGetPos(&x, &y, &w, &h, "ahk_id " . dlg)
    ExpectTrue(d[1] . ": inside the work area (" . d[3] . ")", x >= wa[1] && y >= wa[2] && x + w <= wa[3] && y + h <= wa[4],
        Format("{},{} {}x{}, {}", x, y, w, h, waText))
    DlgEnd(dlg, IDCANCEL)
}

Manual("second monitor", "move the main window to a second monitor (other DPI, negative coordinates) and open Encoding, Find/Replace and Customize Schemes: each opens on that monitor, inside its work area")
Np3Finish()
