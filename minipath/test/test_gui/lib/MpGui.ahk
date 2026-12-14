; Shared helpers for the MiniPath GUI tests: #Include'd by every <item>\test.ahk.
; A test runs as: AutoHotkey64.exe /ErrorStdOut <item>\test.ahk "<run dir>"
; The run dir holds minipath.exe, lng\ and copies of the fixture files (see RunGuiTests.ps1).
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
global MpExe := RunDir . "\minipath.exe"
global MpPid := 0
global MpHwnd := 0
global MpPids := []
global MpFailures := 0
SetWorkingDir(RunDir)
; MiniPath is per-monitor aware; the same awareness keeps window and mouse coordinates unscaled.
DllCall("SetThreadDpiAwarenessContext", "Ptr", -4, "Ptr")
OnError(MpOnError)
OnExit(MpOnExit)
MpBlockKeyboard()

; Physical key presses would land in the focused test window; the script's own Send input is not
; matched by its hotkeys and passes. Pause aborts the test.
MpBlockKeyboard() {
    Loop 254 {
        if (A_Index <= 6 && A_Index != 3) || A_Index = 0x13 ; mouse buttons, Pause
            continue
        try Hotkey("*vk" . Format("{:02X}", A_Index), (*) => 0)
    }
    Hotkey("*Pause", MpAbort)
}
MpAbort(*) {
    Fail("aborted", "Pause pressed")
    ExitApp(3)
}

; --- command and message ids (minipath\language\common_res.h) ------------------------------------
global WM_COMMAND := 0x0111, BM_SETCHECK := 0x00F1, BM_GETCHECK := 0x00F0, BM_CLICK := 0x00F5
global IDOK := 1, IDCANCEL := 2, IDYES := 6, IDNO := 7
global IDM_FILE_OPEN := 40001, IDM_FILE_QUICKVIEW := 40005, IDM_FILE_GOTO := 40007, IDM_FILE_NEWDIR := 40009
global IDM_FILE_COPYMOVE := 40012, IDM_FILE_RENAME := 40016
global IDM_VIEW_FAVORITES := 40206, IDM_VIEW_FILTER := 40208, IDM_VIEW_FILTERALL := 40209
global IDM_VIEW_SAVESETTINGS := 40214, IDM_VIEW_FINDTARGET := 40215, IDM_VIEW_OPTIONS := 40216
global IDT_HISTORY_BACK := 42001, IDT_HISTORY_FORWARD := 42002, IDT_UPDIR := 42003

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
    global MpFailures
    MpFailures += 1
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

; Path comparison: case-insensitive, a trailing backslash ignored.
ExpectPath(check, actual, expected) {
    if (RTrim(actual, "\") = RTrim(expected, "\")) {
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

; --- process control ------------------------------------------------------------------------------

; Starts MiniPath with /n and the fixture INI, in workDir (the run dir by default); returns the main
; window, or 0 with waitMain false (a message box shows before the window).
MpStart(args := "", ini := "settings.ini", waitMain := true, workDir := RunDir) {
    global MpPid, MpHwnd, MpPids
    cmd := '"' . MpExe . '" /n' . (ini != "" ? ' /f "' . ini . '"' : "") . (args != "" ? " " . args : "")
    Run(cmd, workDir, , &pid)
    MpPids.Push(pid)
    MpPid := pid
    MpHwnd := 0
    if !waitMain
        return 0
    return MpAttach(cmd)
}

; Waits for the main window of the current instance and brings it to the foreground.
MpAttach(cmd := "") {
    global MpHwnd
    MpHwnd := MpWaitMain(MpPid)
    if !MpHwnd {
        blocking := ""
        for hwnd in WinGetList("ahk_class #32770 ahk_pid " . MpPid)
            blocking .= " [" . WinGetTitle("ahk_id " . hwnd) . ": " . StrReplace(WinGetText("ahk_id " . hwnd), "`r`n", " | ") . "]"
        throw Error("MiniPath main window did not appear: " . cmd . (blocking != "" ? "; dialog at startup:" . blocking : ""))
    }
    WinActivate("ahk_id " . MpHwnd)
    if !WinWaitActive("ahk_id " . MpHwnd, , 3)
        throw Error("MiniPath did not get the foreground (locked desktop?); key and mouse input would go nowhere")
    MpWaitIdle()
    return MpHwnd
}

; Main window of a MiniPath process (class MiniPath with its directory list), or 0.
MpWaitMain(pid, timeoutMs := 10000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        for hwnd in WinGetList("ahk_class MiniPath ahk_pid " . pid) {
            if ControlGetHwndOrZero("SysListView321", hwnd)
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

; Returns after MiniPath processed the messages posted before (the directory list fills on a posted command).
MpWaitIdle() {
    SendMessage(0, 0, 0, , "ahk_id " . MpHwnd, , , , 10000) ; WM_NULL
    Sleep(200)
}

; Closes the current instance; fails when it does not exit.
MpClose() {
    global MpPid, MpHwnd
    if !MpPid || !ProcessExist(MpPid)
        return
    if MpHwnd
        PostMessage(0x0010, 0, 0, , "ahk_id " . MpHwnd) ; WM_CLOSE
    if ProcessWaitClose(MpPid, 5) { ; returns the PID while it still runs
        blocking := ""
        for hwnd in WinGetList("ahk_class #32770 ahk_pid " . MpPid)
            blocking .= " [" . WinGetTitle("ahk_id " . hwnd) . ": " . StrReplace(WinGetText("ahk_id " . hwnd), "`r`n", " | ") . "]"
        Fail("close", "MiniPath did not exit; killed" . blocking)
        ProcessClose(MpPid)
    }
    MpPid := 0, MpHwnd := 0
}

MpFinish() {
    global MpFailures
    MpClose()
    ExitApp(MpFailures ? 1 : 0)
}

; An error inside the exit and error handlers would show a message box: they must not throw.
MpOnExit(*) {
    global MpPids
    for pid in MpPids
        try ProcessClose(pid)
}

MpOnError(err, mode) {
    try Fail("exception", err.Message . (err.Extra != "" ? " (" . err.Extra . ")" : "") . " at line " . err.Line . " of " . err.File)
    ExitApp(2)
    return 1
}

; --- real input ------------------------------------------------------------------------------------
; Keys and clicks go to whatever window is active: they are sent only while a window of a MiniPath
; started from the run dir is in the foreground, otherwise the test aborts.
EnsureForeground() {
    if MpIsForeground()
        return
    if MpHwnd {
        target := DllCall("GetLastActivePopup", "Ptr", MpHwnd, "Ptr") ; an open dialog, else the main window
        WinActivate("ahk_id " . target)
        Sleep(300)
    }
    if !MpIsForeground()
        throw Error("no test window in the foreground (the desktop is in use or locked); input not sent")
}
MpIsForeground() {
    try return InStr(WinGetProcessPath("A"), RunDir . "\") = 1
    return false
}
SafeSend(keys) {
    EnsureForeground()
    Send(keys)
}

; --- commands --------------------------------------------------------------------------------------

; Posts a menu command (use for commands that open a modal dialog).
MpCmd(id) => PostMessage(WM_COMMAND, id, 0, , "ahk_id " . MpHwnd)
; Sends a menu command and returns after it ran.
MpCmdSync(id) => SendMessage(WM_COMMAND, id, 0, , "ahk_id " . MpHwnd, , , , 10000)

; Calls a message whose lParam points to a buffer, through memory allocated in MiniPath's process
; (pointer messages do not marshal across processes). inBuf: Buffer copied before the call;
; outSize: bytes copied back after it. Returns [result, Buffer].
MpRemote(hwnd, msg, w, inBuf := "", outSize := 0) {
    size := Max(outSize, inBuf != "" ? inBuf.Size : 0, 1)
    hProc := DllCall("OpenProcess", "UInt", 0x0438, "Int", 0, "UInt", MpPid, "Ptr") ; VM_OPERATION|VM_READ|VM_WRITE|QUERY_INFORMATION
    if !hProc
        throw Error("OpenProcess failed")
    remote := DllCall("VirtualAllocEx", "Ptr", hProc, "Ptr", 0, "UPtr", size, "UInt", 0x3000, "UInt", 0x04, "Ptr")
    try {
        if (inBuf != "")
            DllCall("WriteProcessMemory", "Ptr", hProc, "Ptr", remote, "Ptr", inBuf, "UPtr", inBuf.Size, "Ptr", 0)
        result := SendMessage(msg, w, remote, hwnd, , , , , 10000)
        outBuf := Buffer(Max(outSize, 1), 0)
        if outSize
            DllCall("ReadProcessMemory", "Ptr", hProc, "Ptr", remote, "Ptr", outBuf, "UPtr", outSize, "Ptr", 0)
    } finally {
        DllCall("VirtualFreeEx", "Ptr", hProc, "Ptr", remote, "UPtr", 0, "UInt", 0x8000)
        DllCall("CloseHandle", "Ptr", hProc)
    }
    return [result, outBuf]
}

; --- directory list --------------------------------------------------------------------------------

ListHwnd() => ControlGetHwnd("SysListView321", "ahk_id " . MpHwnd)

; Display names of the list items, in list order.
ListNames() {
    text := ListViewGetContent("Col1", ListHwnd())
    return text = "" ? [] : StrSplit(text, "`n")
}
ListCount() => ListNames().Length
ListSelectedName() => ListViewGetContent("Selected Col1", ListHwnd())

; The list shows Shell display names, which drop known extensions when Explorer hides them.
NameMatches(display, name) {
    SplitPath(name, , , , &stem)
    return display = name || display = stem
}

; 0-based index of the item named name (with or without its extension), or -1.
ListIndexOf(name) {
    for display in ListNames()
        if NameMatches(display, name)
            return A_Index - 1
    return -1
}

; Selects and focuses the item named name, as a click would; false when it is not listed.
ListSelect(name) {
    index := ListIndexOf(name)
    if (index < 0)
        return false
    item := Buffer(A_PtrSize = 8 ? 88 : 60, 0) ; LVITEMW: mask, iItem, iSubItem, state, stateMask
    NumPut("UInt", 0, item, 12), NumPut("UInt", 3, item, 16) ; clear LVIS_SELECTED | LVIS_FOCUSED everywhere
    MpRemote(ListHwnd(), 0x102B, -1, item) ; LVM_SETITEMSTATE
    NumPut("UInt", 3, item, 12)
    MpRemote(ListHwnd(), 0x102B, index, item)
    SendMessage(0x1013, index, 0, ListHwnd()) ; LVM_ENSUREVISIBLE
    return true
}

; The directory shown: the title is "<name> - [<parent>\]" (SetWindowPathTitle in minipath\src\Helpers.cpp).
MpCurrentDir() {
    title := WinGetTitle("ahk_id " . MpHwnd)
    if !RegExMatch(title, "^(.*) - \[(.*)\]$", &m)
        return title ; a drive root is shown as is
    return RTrim(m[2], "\") . "\" . m[1]
}

; Waits until the shown directory is dir (case-insensitive); returns the directory shown.
WaitDir(dir, timeoutMs := 3000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        if (RTrim(MpCurrentDir(), "\") = RTrim(dir, "\"))
            break
        Sleep(100)
    }
    return MpCurrentDir()
}

ToolbarHwnd() => ControlGetHwnd("ToolbarWindow321", "ahk_id " . MpHwnd)
ToolbarEnabled(id) => SendMessage(0x0409, id, 0, ToolbarHwnd()) != 0 ; TB_ISBUTTONENABLED

; --- dialogs ----------------------------------------------------------------------------------------

; A dialog (#32770) of the current instance, optionally with a title part; 0 on timeout.
WaitDlg(title := "", timeoutSec := 3) {
    return WinWait(title . " ahk_class #32770 ahk_pid " . MpPid, , timeoutSec)
}

DlgItem(dlg, id) => DllCall("GetDlgItem", "Ptr", dlg, "Int", id, "Ptr")
DlgSetCheck(dlg, id, on) => SendMessage(BM_SETCHECK, on ? 1 : 0, 0, DlgItem(dlg, id))
DlgIsChecked(dlg, id) => SendMessage(BM_GETCHECK, 0, 0, DlgItem(dlg, id)) = 1
DlgClick(dlg, id) => PostMessage(BM_CLICK, 0, 0, DlgItem(dlg, id))
DlgGetText(dlg, id) => ControlGetText(DlgItem(dlg, id))
DlgSetText(dlg, id, text) => ControlSetText(text, DlgItem(dlg, id))

; Ends a dialog with a button command (IDOK by default) and waits for it to close.
DlgEnd(dlg, id := 1, timeoutSec := 3) {
    PostMessage(WM_COMMAND, id, 0, , "ahk_id " . dlg)
    return WinWaitClose("ahk_id " . dlg, , timeoutSec)
}

; Opens Options on the "Programs" page (Quick View, favorites); returns [sheet, page] or 0.
OpenOptionsPrograms() {
    MpCmd(IDM_VIEW_OPTIONS)
    sheet := WaitDlg("MiniPath", 5)
    if !sheet
        return 0
    SendMessage(0x0465, 3, 0, , "ahk_id " . sheet) ; PSM_SETCURSEL: the fourth page
    page := SendMessage(0x0476, 0, 0, , "ahk_id " . sheet) ; PSM_GETCURRENTPAGEHWND
    return [sheet, page]
}
; Closes the property sheet with OK or Cancel (a posted PSM_PRESSBUTTON leaves it open).
CloseOptions(sheet, ok := true) => DlgEnd(sheet, ok ? IDOK : IDCANCEL)

; Save Settings from the menu, confirming its message box; returns the box text, "" when none appeared.
MpSaveSettings() {
    MpCmd(IDM_VIEW_SAVESETTINGS)
    box := WaitDlg("", 5)
    if !box
        return ""
    text := WinGetText("ahk_id " . box)
    BoxEnd(box)
    return text
}

; Closes a MessageBox: the only button of an OK box has the id IDCANCEL and ignores IDOK.
BoxEnd(box) => DlgEnd(box, IDCANCEL)

; --- files ------------------------------------------------------------------------------------------

ReadText(path, enc := "UTF-8") => FileRead(path, enc)
WriteText(path, text, enc := "UTF-8-RAW") {
    f := FileOpen(path, "w", enc)
    f.Write(text)
    f.Close()
}

; Waits for a file written by a launched helper; returns its text without the trailing line break, or "".
WaitFileText(path, timeoutMs := 5000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        if FileExist(path) {
            Sleep(200) ; the helper may still be writing
            try return RTrim(FileRead(path), "`r`n ")
        }
        Sleep(100)
    }
    return ""
}

; Path as MiniPath quotes a launch argument: in quotes when it holds a blank (PathQuoteSpaces).
Quoted(path) => InStr(path, " ") ? '"' . path . '"' : path

; True when Path_RelativeToAppText (src\PathLib.cpp) stores paths below the run dir application-relative:
; MiniPath lies on another drive than Program Files and outside the Documents, Desktop and Favorites folders.
StoresAppRelative() {
    if (SubStr(RunDir, 1, 2) = SubStr(EnvGet("ProgramFiles"), 1, 2))
        return false
    for name in ["Personal", "Desktop", "Favorites"] {
        folder := RegRead("HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders", name, "")
        if (folder != "" && InStr(RunDir . "\", RTrim(folder, "\") . "\") = 1)
            return false
    }
    return true
}
