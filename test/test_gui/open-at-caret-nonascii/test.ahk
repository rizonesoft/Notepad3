; Paths with non-ASCII characters: Open File at Caret and Alt+click on the link open the file in a new
; instance at the given line; Ctrl+click on a link to a script runs it.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; Spawned instances get no /f, so they must find this INI next to the copied Notepad3.exe.
FileCopy(RunDir . "\settings.ini", RunDir . "\Notepad3.ini", true)
uDir := RunDir . "\Dir_" . Chr(0xDC) . "mlaut"
fileName := "Gr" . Chr(0xFC) . Chr(0xDF) . "e" . Chr(0x20AC) . ".txt"
target := uDir . "\" . fileName
script := RunDir . "\Run_" . Chr(0xFC) . Chr(0x20AC) . ".cmd"
flag := RunDir . "\ctrlclick.flag"
DirCreate(uDir)
WriteText(target, "line 1`nline 2`nline 3`n")
FileAppend('@echo off`r`n>"%~dp0ctrlclick.flag" echo ran`r`n', script, "CP0")
WriteText(RunDir . "\input.txt", target . ":2`n" . target . ":3`n" . script . ":1`n")

; A Notepad3 window of another process from the run dir, or 0.
WaitNewInstance(timeoutMs := 10000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        for hwnd in WinGetList("ahk_exe Notepad3.exe") {
            pid := WinGetPID("ahk_id " . hwnd)
            if (pid = Np3Pid || SubStr(WinGetClass("ahk_id " . hwnd), 1, 8) != "Notepad3")
                continue
            if (InStr(ProcessGetPath(pid), RunDir . "\") = 1 && ControlGetHwndOrZero("Scintilla1", hwnd))
                return hwnd
        }
        Sleep(100)
    }
    return 0
}
; Checks the new instance's file and caret line, then closes it.
CheckNewInstance(check, line) {
    global Np3Pids, fileName
    hwnd := WaitNewInstance()
    if !ExpectTrue(check . ": new instance opens", hwnd)
        return
    pid := WinGetPID("ahk_id " . hwnd)
    Np3Pids.Push(pid)
    Sleep(500)
    title := WinGetTitle("ahk_id " . hwnd)
    ExpectTrue(check . ": file in the title", InStr(title, fileName), "title [" . title . "]")
    sci := ControlGetHwnd("Scintilla1", "ahk_id " . hwnd)
    Expect(check . ": caret line", SendMessage(2166, SendMessage(2008, 0, 0, sci), 0, sci) + 1, line)
    WinClose("ahk_id " . hwnd)
    if ProcessWaitClose(pid, 5)
        ProcessClose(pid)
}
; Screen point of a document position in the main window's editor.
ScreenPointOfPos(pos) {
    pt := Buffer(8)
    NumPut("Int", Sci(2164, 0, pos) + 2, pt, 0) ; SCI_POINTXFROMPOSITION
    NumPut("Int", Sci(2165, 0, pos) + 4, pt, 4) ; SCI_POINTYFROMPOSITION
    DllCall("ClientToScreen", "Ptr", SciHwnd(), "Ptr", pt)
    return [NumGet(pt, 0, "Int"), NumGet(pt, 4, "Int")]
}
WaitHyperlink(pos, timeoutMs := 3000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        if Sci(2507, 11, pos) > 0 ; SCI_INDICATORVALUEAT(INDIC_NP3_HYPERLINK)
            return true
        Sleep(100)
    }
    return false
}
LineStart(line) => Sci(2167, line)
LineEnd(line) => Sci(2136, line) ; SCI_GETLINEENDPOSITION
; A click that reached the editor moves the caret to the clicked position; a DPI mismatch puts it elsewhere.
DpiInfo() {
    aw := DllCall("GetAwarenessFromDpiAwarenessContext", "Ptr", DllCall("GetThreadDpiAwarenessContext", "Ptr"), "Int")
    Info("dpi", Format("A_ScreenDPI {}, AHK awareness {}, Notepad3 window DPI {}", A_ScreenDPI, aw, DllCall("GetDpiForWindow", "Ptr", Np3Hwnd, "UInt")))
}
ClickInfo(name, p, pos) => Info(name, Format("clicked {},{} for position {}: caret {}, anchor {}", p[1], p[2], pos, Sci(2008), Sci(2009)))

if InStr(RunDir, " ") {
    Warn("run dir", "contains a space; bare-path links stop at whitespace")
    Np3Finish()
}

Np3Start('"input.txt"')
DpiInfo()

; Open File at Caret with the first line selected.
Sci(2160, LineStart(0), LineEnd(0))
Np3Cmd(40396) ; IDM_EDIT_OPEN_FILE_FROM_SEL
CheckNewInstance("Open File at Caret", 2)
WinActivate("ahk_id " . Np3Hwnd)
Sleep(300)

; Alt+click on the second line's link (no selection).
Sci(2025, LineStart(1)) ; SCI_GOTOPOS
pos := LineStart(1) + 5
if ExpectTrue("link indicator on the non-ASCII path", WaitHyperlink(pos)) {
    p := ScreenPointOfPos(pos)
    SafeSend("{Alt down}")
    SafeClick(p[1], p[2])
    SafeSend("{Alt up}")
    ClickInfo("Alt+click", p, pos)
    CheckNewInstance("Alt+click", 3)
    WinActivate("ahk_id " . Np3Hwnd)
    Sleep(300)
}

; Ctrl+click on the script link runs it.
Sci(2025, LineStart(2))
pos := LineStart(2) + 5
if ExpectTrue("link indicator on the script path", WaitHyperlink(pos)) {
    p := ScreenPointOfPos(pos)
    SafeSend("{Ctrl down}")
    SafeClick(p[1], p[2])
    SafeSend("{Ctrl up}")
    ClickInfo("Ctrl+click", p, pos)
    start := A_TickCount
    while (!FileExist(flag) && A_TickCount - start < 5000)
        Sleep(100)
    Sleep(200)
    ExpectTrue("Ctrl+click runs the script", FileExist(flag))
}

Manual("link look", "hover the non-ASCII links: the whole path including the line suffix is underlined")
Np3Finish()
