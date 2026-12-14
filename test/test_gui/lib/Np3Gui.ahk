; Shared helpers for the GUI tests: #Include'd by every <item>\test.ahk.
; A test runs as: AutoHotkey64.exe /ErrorStdOut <item>\test.ahk "<run dir>"
; The run dir holds Notepad3.exe, lng\, Themes\ and copies of the fixture files (see RunGuiTests.ps1).
; Output: one line per check, "PASS|FAIL|WARN|MANUAL|INFO <check>: <detail>".
#Requires AutoHotkey v2.0
#SingleInstance Off
#Warn All, StdOut ; a warning message box would block the test until the runner's timeout
#Warn VarUnset, Off
#Warn LocalSameAsGlobal, Off
#UseHook
SendMode("Input")
SetTitleMatchMode(2)
CoordMode("Mouse", "Screen")

global RunDir := A_Args.Length ? A_Args[1] : A_ScriptDir
global FixtureDir := A_ScriptDir
global Np3Exe := RunDir . "\Notepad3.exe"
global Np3Pid := 0
global Np3Hwnd := 0
global Np3Pids := []
global Np3Failures := 0
SetWorkingDir(RunDir)
; Notepad3 is per-monitor-v2 aware; the same awareness keeps window and mouse coordinates unscaled.
DllCall("SetThreadDpiAwarenessContext", "Ptr", -4, "Ptr")
OnError(Np3OnError)
OnExit(Np3OnExit)
Np3BlockKeyboard()

; Physical key presses would land in the focused test window; the script's own Send input is not
; matched by its hotkeys and passes. Pause aborts the test.
Np3BlockKeyboard() {
    Loop 254 {
        if (A_Index <= 6 && A_Index != 3) || A_Index = 0x13 ; mouse buttons, Pause
            continue
        try Hotkey("*vk" . Format("{:02X}", A_Index), (*) => 0)
    }
    Hotkey("*Pause", Np3Abort)
}
Np3Abort(*) {
    Fail("aborted", "Pause pressed")
    ExitApp(3)
}

; --- command and message ids (language\common_res.h, Scintilla.h) ---------------------------------
global WM_COMMAND := 0x0111, BM_SETCHECK := 0x00F1, BM_GETCHECK := 0x00F0, BM_CLICK := 0x00F5
global IDOK := 1, IDCANCEL := 2, IDYES := 6, IDNO := 7

; --- output ---------------------------------------------------------------------------------------
; The first ": " ends the check name (RunGuiTests.ps1 and _baseline_exe\baseline.md match by name).
Out(kind, check, detail := "") {
    check := StrReplace(check, ": ", " - ")
    FileAppend(kind . " " . check . (detail != "" ? ": " . detail : "") . "`n", "*", "UTF-8-RAW")
}
Pass(check, detail := "") => Out("PASS", check, detail)
Warn(check, detail := "") => Out("WARN", check, detail)
Manual(check, detail := "") => Out("MANUAL", check, detail)
Info(check, detail := "") => Out("INFO", check, detail)
Fail(check, detail := "") {
    global Np3Failures
    Np3Failures += 1
    Out("FAIL", check, detail)
}

Esc(v) {
    v := String(v)
    v := StrReplace(v, "\", "\\")
    v := StrReplace(v, "`r", "\r")
    v := StrReplace(v, "`n", "\n")
    return StrReplace(v, "`t", "\t")
}

; Case-sensitive comparison of strings or numbers.
Expect(check, actual, expected) {
    if (String(actual) == String(expected)) {
        Pass(check)
        return true
    }
    Fail(check, "expected [" . Esc(expected) . "] got [" . Esc(actual) . "]")
    return false
}

ExpectTrue(check, cond, detail := "") {
    if cond
        Pass(check)
    else
        Fail(check, detail)
    return cond
}

; Byte comparison of two files; reports the first differing offset.
ExpectFile(check, actualPath, expectedPath) {
    a := FileRead(actualPath, "RAW")
    e := FileRead(expectedPath, "RAW")
    n := Min(a.Size, e.Size)
    Loop n {
        i := A_Index - 1
        if (NumGet(a, i, "UChar") != NumGet(e, i, "UChar")) {
            Fail(check, Format("first difference at byte {} (got 0x{:02X}, expected 0x{:02X})", i, NumGet(a, i, "UChar"), NumGet(e, i, "UChar")))
            return false
        }
    }
    if (a.Size != e.Size) {
        Fail(check, Format("size {} instead of {}", a.Size, e.Size))
        return false
    }
    Pass(check)
    return true
}

; --- process control ------------------------------------------------------------------------------

; Starts Notepad3 from the run dir with the fixture INI; returns the main window.
Np3Start(args := "", ini := "settings.ini", exe := "") {
    global Np3Pid, Np3Hwnd, Np3Pids, Np3Exe
    exe := exe != "" ? exe : Np3Exe
    cmd := '"' . exe . '" /n' . (ini != "" ? ' /f "' . ini . '"' : "") . (args != "" ? " " . args : "")
    Run(cmd, RunDir, , &pid)
    Np3Pids.Push(pid)
    Np3Pid := pid
    Np3Hwnd := Np3WaitMain(pid)
    if !Np3Hwnd {
        blocking := ""
        for hwnd in WinGetList("ahk_class #32770 ahk_pid " . pid)
            blocking .= " [" . WinGetTitle("ahk_id " . hwnd) . ": " . StrReplace(WinGetText("ahk_id " . hwnd), "`r`n", " | ") . "]"
        throw Error("Notepad3 main window did not appear: " . cmd . (blocking != "" ? "; dialog at startup:" . blocking : ""))
    }
    WinActivate("ahk_id " . Np3Hwnd)
    if !WinWaitActive("ahk_id " . Np3Hwnd, , 3)
        throw Error("Notepad3 did not get the foreground (locked desktop?); key and mouse input would go nowhere")
    Sleep(300)
    return Np3Hwnd
}

; Main window of a Notepad3 process (class Notepad3, Notepad3U, ...), or 0.
Np3WaitMain(pid, timeoutMs := 10000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        for hwnd in WinGetList("ahk_pid " . pid) {
            if (SubStr(WinGetClass("ahk_id " . hwnd), 1, 8) = "Notepad3" && ControlGetHwndOrZero("Scintilla1", hwnd))
                return hwnd
        }
        Sleep(100)
    }
    return 0
}

ControlGetHwndOrZero(ctrl, hwnd) {
    try return ControlGetHwnd(ctrl, "ahk_id " . hwnd)
    return 0
}

; Closes the current instance without a save prompt; fails when it does not exit.
Np3Close(discard := true) {
    global Np3Pid, Np3Hwnd
    if !Np3Pid || !ProcessExist(Np3Pid)
        return
    if discard
        Sci(2014) ; SCI_SETSAVEPOINT
    PostMessage(0x0010, 0, 0, , "ahk_id " . Np3Hwnd) ; WM_CLOSE
    if ProcessWaitClose(Np3Pid, 5) { ; returns the PID while it still runs
        blocking := ""
        for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
            blocking .= " [" . WinGetTitle("ahk_id " . hwnd) . ": " . StrReplace(WinGetText("ahk_id " . hwnd), "`r`n", " | ") . "]"
        Fail("close", "Notepad3 did not exit; killed" . blocking)
        ProcessClose(Np3Pid)
    }
    Np3Pid := 0, Np3Hwnd := 0
}

Np3Finish() {
    global Np3Failures
    Np3Close()
    ExitApp(Np3Failures ? 1 : 0)
}

; An error inside the exit and error handlers would show a message box: they must not throw.
Np3OnExit(*) {
    global Np3Pids
    for pid in Np3Pids
        try ProcessClose(pid)
}

Np3OnError(err, mode) {
    try Fail("exception", err.Message . (err.Extra != "" ? " (" . err.Extra . ")" : "") . " at line " . err.Line . " of " . err.File)
    ExitApp(2)
    return 1
}

; --- real input ------------------------------------------------------------------------------------
; Keys and clicks go to whatever window is active: they are sent only while a window of a Notepad3
; started from the run dir is in the foreground, otherwise the test aborts.
EnsureForeground() {
    if Np3IsForeground()
        return
    if Np3Hwnd {
        target := DllCall("GetLastActivePopup", "Ptr", Np3Hwnd, "Ptr") ; an open dialog, else the main window
        WinActivate("ahk_id " . target)
        Sleep(300)
    }
    if !Np3IsForeground()
        throw Error("no test window in the foreground (the desktop is in use or locked); input not sent")
}
Np3IsForeground() {
    try return InStr(WinGetProcessPath("A"), RunDir . "\") = 1
    return false
}
SafeSend(keys) {
    EnsureForeground()
    Send(keys)
}
SafeClick(args*) {
    EnsureForeground()
    Click(args*)
}
SafeMouseMove(x, y, speed := 0) {
    EnsureForeground()
    MouseMove(x, y, speed)
}

; --- commands and Scintilla ------------------------------------------------------------------------

; Posts a menu command (use for commands that open a modal dialog).
Np3Cmd(id) => PostMessage(WM_COMMAND, id, 0, , "ahk_id " . Np3Hwnd)
; Sends a menu command and returns after it ran.
Np3CmdSync(id) => SendMessage(WM_COMMAND, id, 0, , "ahk_id " . Np3Hwnd, , , , 10000)

SciHwnd() => ControlGetHwnd("Scintilla1", "ahk_id " . Np3Hwnd)
; Integer-only Scintilla messages work across processes.
Sci(msg, w := 0, l := 0) => SendMessage(msg, w, l, SciHwnd(), , , , , 10000)

GetDocText() => SciGetText()

; Replaces the document text (UTF-8, EOLs as given), empties the undo buffer, caret at 0.
SetDocText(text) {
    SciSetBytes(text)
    Sci(2175) ; SCI_EMPTYUNDOBUFFER
    Sci(2160, 0, 0) ; SCI_SETSEL
}

; Calls a Scintilla message whose lParam points to a buffer, through memory allocated in Notepad3's
; process (pointer messages do not marshal across processes). inBuf: Buffer copied before the call;
; outSize: bytes copied back after it. Returns [result, Buffer].
SciRemote(msg, w, inBuf := "", outSize := 0) {
    size := Max(outSize, inBuf != "" ? inBuf.Size : 0, 1)
    hProc := DllCall("OpenProcess", "UInt", 0x0438, "Int", 0, "UInt", Np3Pid, "Ptr") ; VM_OPERATION|VM_READ|VM_WRITE|QUERY_INFORMATION
    if !hProc
        throw Error("OpenProcess failed")
    remote := DllCall("VirtualAllocEx", "Ptr", hProc, "Ptr", 0, "UPtr", size, "UInt", 0x3000, "UInt", 0x04, "Ptr")
    try {
        if (inBuf != "")
            DllCall("WriteProcessMemory", "Ptr", hProc, "Ptr", remote, "Ptr", inBuf, "UPtr", inBuf.Size, "Ptr", 0)
        result := Sci(msg, w, remote)
        outBuf := Buffer(Max(outSize, 1), 0)
        if outSize
            DllCall("ReadProcessMemory", "Ptr", hProc, "Ptr", remote, "Ptr", outBuf, "UPtr", outSize, "Ptr", 0)
    } finally {
        DllCall("VirtualFreeEx", "Ptr", hProc, "Ptr", remote, "UPtr", 0, "UInt", 0x8000)
        DllCall("CloseHandle", "Ptr", hProc)
    }
    return [result, outBuf]
}

; Document bytes as stored by Scintilla (no clipboard, selection kept).
SciGetBytes() {
    len := Sci(2006) ; SCI_GETLENGTH
    r := SciRemote(2182, len + 1, , len + 1) ; SCI_GETTEXT
    buf := r[2]
    buf.Size := len
    return buf
}
; Document text decoded as UTF-8.
SciGetText() {
    buf := SciGetBytes()
    return buf.Size ? StrGet(buf, buf.Size, "UTF-8") : ""
}
; Replaces the document with raw bytes (Buffer) or UTF-8 text (String).
SciSetBytes(data) {
    if (Type(data) = "String") {
        buf := Buffer(StrPut(data, "UTF-8"))
        StrPut(data, buf, "UTF-8")
    } else {
        buf := Buffer(data.Size + 1, 0)
        DllCall("RtlMoveMemory", "Ptr", buf, "Ptr", data, "UPtr", data.Size)
    }
    SciRemote(2181, 0, buf) ; SCI_SETTEXT
}
; Buffer from hex bytes: "62 FF 0A".
HexBytes(hex) {
    parts := StrSplit(Trim(hex), " ")
    buf := Buffer(parts.Length)
    for p in parts
        NumPut("UChar", Integer("0x" . p), buf, A_Index - 1)
    return buf
}

; Saves the document and waits until Scintilla reports no modification.
Np3Save() {
    Np3Cmd(40006) ; IDM_FILE_SAVE
    start := A_TickCount
    while (Sci(2159) && A_TickCount - start < 5000) ; SCI_GETMODIFY
        Sleep(50)
    Sleep(200)
}

; --- dialogs ----------------------------------------------------------------------------------------

; A dialog (#32770) of the current instance, optionally with a title part; 0 on timeout.
WaitDlg(title := "", timeoutSec := 3) {
    return WinWait(title . " ahk_class #32770 ahk_pid " . Np3Pid, , timeoutSec)
}

DlgItem(dlg, id) => DllCall("GetDlgItem", "Ptr", dlg, "Int", id, "Ptr")
DlgSetCheck(dlg, id, on) => SendMessage(BM_SETCHECK, on ? 1 : 0, 0, DlgItem(dlg, id))
DlgIsChecked(dlg, id) => SendMessage(BM_GETCHECK, 0, 0, DlgItem(dlg, id)) = 1
DlgIsEnabled(dlg, id) => DllCall("IsWindowEnabled", "Ptr", DlgItem(dlg, id))
DlgClick(dlg, id) => PostMessage(BM_CLICK, 0, 0, DlgItem(dlg, id))
DlgGetText(dlg, id) => ControlGetText(DlgItem(dlg, id))
DlgSetText(dlg, id, text) => ControlSetText(text, DlgItem(dlg, id))

; Ends a dialog with a button command (IDOK by default) and waits for it to close.
DlgEnd(dlg, id := 1, timeoutSec := 3) {
    PostMessage(WM_COMMAND, id, 0, , "ahk_id " . dlg)
    return WinWaitClose("ahk_id " . dlg, , timeoutSec)
}

; --- window state ----------------------------------------------------------------------------------

; Text of a status bar part (1-based). The bar is owner-drawn: SB_GETTEXT returns the pointer to the
; text in Notepad3's memory (StatusSetText in src\Dialogs.cpp), read from there.
StatusText(part := 1) {
    bar := ControlGetHwnd("msctls_statusbar321", "ahk_id " . Np3Hwnd)
    ptr := SendMessage(0x040D, part - 1, 0, bar) ; SB_GETTEXTW
    if !ptr
        return ""
    hProc := DllCall("OpenProcess", "UInt", 0x0010, "Int", 0, "UInt", Np3Pid, "Ptr") ; PROCESS_VM_READ
    buf := Buffer(1024, 0)
    ok := DllCall("ReadProcessMemory", "Ptr", hProc, "Ptr", ptr, "Ptr", buf, "UPtr", buf.Size - 2, "Ptr", 0)
    DllCall("CloseHandle", "Ptr", hProc)
    return ok ? StrGet(buf, "UTF-16") : ""
}

; GetMenuState flags of a command in the main menu, or -1 when absent (8 = MF_CHECKED, 3 = MF_GRAYED|MF_DISABLED).
MenuState(id) {
    hMenu := DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr")
    return DllCall("GetMenuState", "Ptr", hMenu, "UInt", id, "UInt", 0, "Int")
}
MenuChecked(id) {
    s := MenuState(id)
    return s != -1 && (s & 8)
}
; Lets Notepad3 refresh the checked and enabled states of every popup, as opening the hMenu would:
; WM_INITMENU sets the states (MsgInitMenu), WM_INITMENUPOPUP fills lazy popups.
RefreshMenus() {
    hMenu := DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr")
    SendMessage(0x0116, hMenu, 0, , "ahk_id " . Np3Hwnd) ; WM_INITMENU
    Loop DllCall("GetMenuItemCount", "Ptr", hMenu, "Int") {
        popup := DllCall("GetSubMenu", "Ptr", hMenu, "Int", A_Index - 1, "Ptr")
        SendMessage(0x0117, popup, A_Index - 1, , "ahk_id " . Np3Hwnd) ; WM_INITMENUPOPUP
    }
}

ReadText(path, enc := "UTF-8") => FileRead(path, enc)
WriteText(path, text, enc := "UTF-8-RAW") {
    f := FileOpen(path, "w", enc)
    f.Write(text)
    f.Close()
}
