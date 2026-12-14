; Color definitions with each ColorDefHotspot mode (1 ARGB, 2 RGBA, 3 BGRA): Ctrl+click opens the color
; dialog with the right color; OK without a change keeps the text.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

Np3Start('"colors.txt"')
LineStart(line) => Sci(2167, line)
global SIX := LineStart(0) + 5    ; "#112233"
global EIGHT := LineStart(1) + 5  ; "#80112233"

; Scintilla takes the Ctrl state of a click from wParam (MK_CONTROL), so posted messages need no real mouse or focus.
CtrlClickPos(pos) {
    x := Sci(2164, 0, pos + 2)                     ; SCI_POINTXFROMPOSITION
    y := Sci(2165, 0, pos + 2) + Sci(2279, 0) // 2 ; SCI_POINTYFROMPOSITION + SCI_TEXTHEIGHT / 2
    lp := (y << 16) | (x & 0xFFFF)
    PostMessage(0x0201, 0x0009, lp, SciHwnd()) ; WM_LBUTTONDOWN, MK_LBUTTON|MK_CONTROL
    PostMessage(0x0202, 0x0008, lp, SciHwnd()) ; WM_LBUTTONUP, MK_CONTROL
}
; Red, green and blue of the Choose Color dialog (COLOR_RED 706, COLOR_GREEN 707, COLOR_BLUE 708), then OK.
DialogRGB(check) {
    dlg := WaitDlg("Choose Color", 3)
    if !dlg {
        Fail(check, "Choose Color dialog did not open")
        return ""
    }
    rgb := DlgGetText(dlg, 706) . "," . DlgGetText(dlg, 707) . "," . DlgGetText(dlg, 708)
    DlgEnd(dlg, IDOK)
    return rgb
}
CheckMode(mode, expected8) {
    Np3CmdSync(41040 + mode) ; IDM_VIEW_COLOR_ARGB / _RGBA / _BGRA
    Sleep(600)
    ExpectTrue("mode " . mode . ": #80112233 carries the hotspot indicator", Sci(2507, 13, EIGHT), "INDIC_NP3_COLOR_DEF (13) missing")
    if (mode = 3) {
        ; BGRA has no 6-digit form: only #([0-9a-fA-F]){8} is marked (src\Edit.cpp:81)
        ExpectTrue("mode 3: #112233 carries no hotspot indicator", !Sci(2507, 13, SIX), "INDIC_NP3_COLOR_DEF (13) set")
        CtrlClickPos(SIX)
        ExpectTrue("mode 3: Ctrl+click on #112233 opens no dialog", !WaitDlg("Choose Color", 1))
    } else {
        ExpectTrue("mode " . mode . ": #112233 carries the hotspot indicator", Sci(2507, 13, SIX), "INDIC_NP3_COLOR_DEF (13) missing")
        CtrlClickPos(SIX)
        rgb := DialogRGB("mode " . mode . " #112233")
        if (rgb != "")
            Expect("mode " . mode . ": #112233 opens the dialog with R,G,B", rgb, "17,34,51")
    }
    CtrlClickPos(EIGHT)
    rgb := DialogRGB("mode " . mode . " #80112233")
    if (rgb != "")
        Expect("mode " . mode . ": #80112233 opens the dialog with R,G,B", rgb, expected8)
    Sleep(200)
    Expect("mode " . mode . ": OK without a change keeps the text", GetDocText(), "rgb  #112233 end`nargb #80112233 end`n")
    SetDocText("rgb  #112233 end`nargb #80112233 end`n")
}
CheckMode(1, "17,34,51")   ; #AARRGGBB
CheckMode(2, "128,17,34")  ; #RRGGBBAA
CheckMode(3, "34,17,128")  ; #BBGGRRAA
Manual("color definition hover tip", "hover over #112233 and #80112233 in each mode: the box behind the text shows the color (with alpha), the text contrasts")
Np3Finish()
