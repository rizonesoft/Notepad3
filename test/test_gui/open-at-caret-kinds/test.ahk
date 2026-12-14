; "Open file at caret" on a file path, a folder path and a missing name, without and with "Reuse Window":
; the file opens, the folder shows the Open dialog there, the missing name changes nothing (it beeps).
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
Title() => WinGetTitle("ahk_id " . Np3Hwnd)
WaitTitle(part, timeoutMs := 5000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        if InStr(Title(), part)
            return true
        Sleep(100)
    }
    return false
}
CaretInLine(line, column) => Sci(2025, Sci(2167, line) + column) ; SCI_GOTOPOS
OpenAtCaret() => Np3Cmd(40396)                                    ; IDM_EDIT_OPEN_FILE_FROM_SEL

; Cancels an Open dialog after checking that it shows the folder.
CheckFolderDialog(check, dlg) {
    if !dlg {
        Fail(check, "no Open dialog")
        return
    }
    Pass(check)
    if InStr(WinGetText("ahk_id " . dlg), "folder")
        Pass(check . ": shows the folder")
    else
        Warn(check . ": shows the folder", "folder name not found in the dialog text")
    if !DlgEnd(dlg, IDCANCEL, 3)
        WinClose("ahk_id " . dlg)
}

ExpectNothingOpens(check, mainPid) {
    child := WaitNewNp3(1500)
    dlg := WinExist("ahk_class #32770 ahk_pid " . mainPid)
    detail := child ? "a new Notepad3 started" : dlg ? "a dialog opened: " . WinGetTitle("ahk_id " . dlg) : ""
    ExpectTrue(check . ": no window, no dialog", !child && !dlg, detail)
    if child
        ProcessClose(child)
    if dlg
        WinClose("ahk_id " . dlg)
    ExpectTrue(check . ": document unchanged", InStr(Title(), "paths.txt"), "title: " . Title())
}

DirCreate(RunDir . "\folder")
mainHwnd := Np3Start('"paths.txt"', "Notepad3.ini")
mainPid := Np3Pid
RefreshMenus()
ExpectTrue("Reuse Window off with /n", !MenuChecked(42016)) ; IDM_SET_REUSEWINDOW

; --- new window per open --------------------------------------------------------------------------
CaretInLine(0, 3)
OpenAtCaret()
child := WaitNewNp3()
if child {
    UseInstance(child, Np3WaitMain(child))
    if Np3Hwnd {
        ExpectTrue("file: opens in a new window", WaitTitle("target.txt"), "title: " . Title())
        Expect("file: text", GetDocText(), "open at caret marker`n")
        Np3Close()
    } else {
        Fail("file: opens in a new window", "the new Notepad3 shows no main window")
        ProcessClose(child)
    }
} else
    Fail("file: opens in a new window", "no second Notepad3 started")
UseInstance(mainPid, mainHwnd)

CaretInLine(1, 2)
OpenAtCaret()
child := WaitNewNp3()
if child {
    CheckFolderDialog("folder: new window shows the Open dialog", WinWait("ahk_class #32770 ahk_pid " . child, , 10))
    hwnd := ProcessExist(child) ? Np3WaitMain(child, 5000) : 0
    if hwnd {
        UseInstance(child, hwnd)
        Np3Close()
    }
} else
    Fail("folder: new window", "no second Notepad3 started")
UseInstance(mainPid, mainHwnd)

CaretInLine(2, 3)
OpenAtCaret()
ExpectNothingOpens("missing name", mainPid)

; --- Reuse Window: everything stays in this window ------------------------------------------------
Np3CmdSync(42016)
RefreshMenus()
if !ExpectTrue("Reuse Window on", MenuChecked(42016)) {
    Np3Finish()
}

CaretInLine(1, 2)
OpenAtCaret()
CheckFolderDialog("reuse, folder: Open dialog in this window", WaitDlg("", 5))
ExpectTrue("reuse, folder: no new window", !WaitNewNp3(1000))

CaretInLine(2, 3)
OpenAtCaret()
ExpectNothingOpens("reuse, missing name", mainPid)

CaretInLine(0, 3)
OpenAtCaret()
ExpectTrue("reuse, file: loads in this window", WaitTitle("target.txt"), "title: " . Title())
Expect("reuse, file: text", GetDocText(), "open at caret marker`n")
ExpectTrue("reuse, file: no new window", !WaitNewNp3(1000))

Manual("missing name", "Open file at caret on a missing name beeps")
Manual("Ctrl+click", "Ctrl+click a file:/// link to a file and to a folder: the file opens with its associated program, the folder in Explorer")
Np3Finish()
