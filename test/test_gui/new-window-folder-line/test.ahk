; File > New Window with a selected folder path and with a selected "file.txt:12":
; the folder opens without a line jump, the file opens at line 12.
; Child instances find the run dir's Notepad3.ini, as they start without /f.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

KnownPid(pid) {
    for p in Np3Pids
        if (p = pid)
            return true
    return false
}
; A Notepad3 process started from the run dir by Notepad3 itself; 0 on timeout. Joins Np3Pids for cleanup.
WaitNewNp3(timeoutMs := 10000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        for hwnd in WinGetList("ahk_exe Notepad3.exe") {
            pid := WinGetPID("ahk_id " . hwnd)
            if KnownPid(pid)
                continue
            try path := ProcessGetPath(pid)
            catch
                continue
            if (SubStr(path, 1, StrLen(RunDir) + 1) = RunDir . "\") {
                Np3Pids.Push(pid)
                return pid
            }
        }
        Sleep(100)
    }
    return 0
}
UseInstance(pid, hwnd) {
    global Np3Pid, Np3Hwnd
    Np3Pid := pid, Np3Hwnd := hwnd
}
CaretLine() => Sci(2166, Sci(2008)) ; SCI_LINEFROMPOSITION(SCI_GETCURRENTPOS)
WaitTitle(part, timeoutMs := 5000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        if InStr(WinGetTitle("ahk_id " . Np3Hwnd), part)
            return true
        Sleep(100)
    }
    return false
}

DirCreate(RunDir . "\sub")
mainHwnd := Np3Start('"links.txt"', "Notepad3.ini")
mainPid := Np3Pid

; --- selected "file.txt:12" ----------------------------------------------------------------------
Sci(2160, Sci(2167, 1), Sci(2136, 1)) ; SCI_SETSEL line 2: SCI_POSITIONFROMLINE .. SCI_GETLINEENDPOSITION
Np3Cmd(40015) ; IDM_FILE_NEWWINDOW
child := WaitNewNp3()
if child {
    UseInstance(child, Np3WaitMain(child))
    ExpectTrue("file:line: new window opens file.txt", Np3Hwnd && WaitTitle("file.txt"), "title: " . (Np3Hwnd ? WinGetTitle("ahk_id " . Np3Hwnd) : "no window"))
    Sleep(300)
    if Np3Hwnd {
        Expect("file:line: caret on line 12", CaretLine() + 1, 12)
        Np3Close()
    } else
        ProcessClose(child)
} else
    Fail("file:line: new window", "no second Notepad3 started")
UseInstance(mainPid, mainHwnd)

; --- selected folder ------------------------------------------------------------------------------
Sci(2160, 0, 3) ; "sub"
Np3Cmd(40015)
child := WaitNewNp3()
if child {
    dlg := WinWait("ahk_class #32770 ahk_pid " . child, , 10)
    if dlg {
        Pass("folder: new window shows the Open dialog")
        if InStr(WinGetText("ahk_id " . dlg), "sub")
            Pass("folder: Open dialog shows the folder")
        else
            Warn("folder: Open dialog shows the folder", "folder name not found in the dialog text")
        if !DlgEnd(dlg, IDCANCEL, 3)
            WinClose("ahk_id " . dlg)
    } else
        Fail("folder: new window shows the Open dialog", "no dialog in the new window")
    hwnd := ProcessExist(child) ? Np3WaitMain(child, 5000) : 0
    if hwnd {
        UseInstance(child, hwnd)
        Expect("folder: no line jump", CaretLine(), 0)
        ExpectTrue("folder: no file loaded", !InStr(WinGetTitle("ahk_id " . hwnd), "file.txt"))
        Np3Close()
    } else
        Info("folder", "the new window exited after the Open dialog was cancelled")
} else
    Fail("folder: new window", "no second Notepad3 started")
UseInstance(mainPid, mainHwnd)

Manual("folder: start folder", "the Open dialog of the new window starts in the selected folder")
Np3Finish()
