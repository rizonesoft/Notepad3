; An INI with WebTemplate1, FileDlgFilters and a toolbar bitmap: the values load.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; 24-bit BMP strip of square images, gray.
WriteBmp(path, imageSize, count) {
    w := imageSize * count, h := imageSize, row := (w * 3 + 3) & ~3
    size := 54 + row * h
    buf := Buffer(size, 0x80)
    NumPut("UShort", 0x4D42, "UInt", size, "UInt", 0, "UInt", 54, buf, 0)
    NumPut("UInt", 40, "Int", w, "Int", h, "UShort", 1, "UShort", 24, "UInt", 0, "UInt", row * h, "Int", 2835, "Int", 2835, "UInt", 0, "UInt", 0, buf, 14)
    f := FileOpen(path, "w")
    f.RawWrite(buf)
    f.Close()
}

WriteBmp(RunDir . "\toolbar48.bmp", 48, 31) ; Notepad3 requires width >= 31 x height
; [Window] key names carry the virtual-screen size as Notepad3 (PerMonitorV2) sees it; AutoHotkey's own
; SysGet is system-DPI-scaled and differs on a scaled display.
old := DllCall("SetThreadDpiAwarenessContext", "Ptr", -4, "Ptr") ; DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
res := DllCall("GetSystemMetrics", "Int", 78) . "x" . DllCall("GetSystemMetrics", "Int", 79)
DllCall("SetThreadDpiAwarenessContext", "Ptr", old, "Ptr")
Info("window key prefix", res . " (system-DPI SysGet: " . SysGet(78) . "x" . SysGet(79) . ")")
IniWrite(2, RunDir . "\settings.ini", "Window", res . " HighDpiToolBar")
IniWrite("toolbar48.bmp", RunDir . "\settings.ini", "Toolbar Images", "BitmapDefault")
IniWrite(RunDir . "\mark_%s.cmd", RunDir . "\settings.ini", "Settings2", "WebTemplate1")
WriteText(RunDir . "\mark_abc.cmd", '@echo %~n0> "%~dp0marker.txt"`r`n')

Np3Start('"input.txt"')

; Toolbar bitmap: the button height follows the 48 px images of the configured bitmap.
tb := ControlGetHwnd("ToolbarWindow321", "ahk_id " . Np3Hwnd)
btnSize := SendMessage(0x043A, 0, 0, tb) ; TB_GETBUTTONSIZE
ExpectTrue("toolbar bitmap loaded (button height >= 48)", (btnSize >> 16) >= 48, "button size " . (btnSize & 0xFFFF) . "x" . (btnSize >> 16))
Manual("toolbar bitmap look", "with a real BitmapDefault/BitmapHot/BitmapDisabled set, the toolbar shows those images in normal, hot and disabled state")

; WebTemplate1: the selection replaces %s; the resulting path runs the marker script.
SetDocText("abc")
Sci(2160, 0, 3) ; SCI_SETSEL
Np3Cmd(20025) ; CMD_WEBACTION1
start := A_TickCount
while !FileExist(RunDir . "\marker.txt") && (A_TickCount - start < 8000)
    Sleep(100)
Sleep(200)
Expect("WebTemplate1 launched with the selection", FileExist(RunDir . "\marker.txt") ? Trim(FileRead(RunDir . "\marker.txt"), " `r`n") : "(no marker)", "mark_abc")

; FileDlgFilters: the Open dialog lists the configured filter.
Np3Cmd(40001) ; IDM_FILE_OPEN
dlg := WaitDlg("", 5)
if !dlg {
    Fail("Open dialog", "did not open")
} else {
    found := false, items := ""
    for ctrl in WinGetControls("ahk_id " . dlg) {
        if !InStr(ctrl, "ComboBox")
            continue
        try {
            for item in ControlGetItems(ctrl, "ahk_id " . dlg) {
                items .= item . " | "
                if InStr(item, "GuiTest Filter")
                    found := true
            }
        }
    }
    ExpectTrue("FileDlgFilters listed in the Open dialog", found, "combo items: " . items)
    DlgEnd(dlg, IDCANCEL)
}
Np3Finish()
