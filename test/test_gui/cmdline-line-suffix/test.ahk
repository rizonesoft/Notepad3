; Line suffixes on paths: Open file at caret strips ":line:col" and ":line" (SplitFilePathLineColNum in
; src\Helpers.cpp) and jumps to that line and column, but a line number of more than 9 digits keeps
; "file.txt:99999999999" a file name, which does not exist; the command line splits no suffix, so
; Notepad3 offers to create that file.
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
CaretLine() => Sci(2166, Sci(2008)) + 1                         ; SCI_LINEFROMPOSITION(SCI_GETCURRENTPOS), 1-based
CaretColumn() => Sci(2129, Sci(2008))                           ; SCI_GETCOLUMN, 0-based
CaretInLine(line, column) => Sci(2025, Sci(2167, line) + column) ; SCI_GOTOPOS
OpenAtCaret() => Np3Cmd(40396)                                  ; IDM_EDIT_OPEN_FILE_FROM_SEL
; Message of an InfoBox (IDC_INFOBOXTEXT), else the dialog title.
BoxText(dlg) {
    try return StrReplace(DlgGetText(dlg, 18083), "`r`n", " ")
    return WinGetTitle("ahk_id " . dlg)
}

; Starts Notepad3 with args and returns the dialog it shows before or after its main window, or 0.
StartWithDialog(args, timeoutSec := 10) {
    global Np3Pid, Np3Hwnd
    Run('"' . Np3Exe . '" /n /f "Notepad3.ini" ' . args, RunDir, , &pid)
    Np3Pids.Push(pid)
    Np3Pid := pid, Np3Hwnd := 0
    return WinWait("ahk_class #32770 ahk_pid " . pid, , timeoutSec)
}
CloseStarted() {
    global Np3Pid
    if Np3Hwnd
        Np3Close()
    else if Np3Pid {
        ProcessClose(Np3Pid)
        Np3Pid := 0
    }
}

ExpectNothingOpens(check, mainPid) {
    child := WaitNewNp3(1500)
    dlg := WinExist("ahk_class #32770 ahk_pid " . mainPid)
    detail := child ? "a new Notepad3 started" : dlg ? "a dialog opened: " . BoxText(dlg) : ""
    ExpectTrue(check . ": no window, no dialog", !child && !dlg, detail)
    if child
        ProcessClose(child)
    if dlg
        WinClose("ahk_id " . dlg)
    ExpectTrue(check . ": document unchanged", InStr(Title(), "links.txt"), "title: " . Title())
}

; --- command line ---------------------------------------------------------------------------------
dlg := StartWithDialog('"file.txt:99999999999"')
if dlg {
    text := BoxText(dlg)
    ExpectTrue("command line file.txt:99999999999: offers to create that file", InStr(text, "file.txt:99999999999") && InStr(text, "Would you like to create this file?"), "text: " . text)
    DlgEnd(dlg, IDNO)
    Np3Hwnd := Np3WaitMain(Np3Pid)
    Sleep(300)
    if Np3Hwnd {
        Expect("command line file.txt:99999999999: No leaves an empty document", Sci(2006), 0) ; SCI_GETLENGTH
        ExpectTrue("command line file.txt:99999999999: file.txt not loaded", !InStr(Title(), "file.txt"), "title: " . Title())
    } else
        Fail("command line file.txt:99999999999: main window", "none after the prompt")
} else
    Fail("command line file.txt:99999999999: offers to create that file", "no prompt")
CloseStarted()

; The command line splits no ":line:col" either (ParseCommandLine): "/g line,col" is the explicit form, and
; "name:stream" is a valid NTFS name; "file.txt:12:3" is not one, so loading it fails with an error box.
dlg := StartWithDialog('"file.txt:12:3"', 5)
if dlg {
    text := BoxText(dlg)
    ExpectTrue("command line file.txt:12:3: error box names that file", InStr(text, "file.txt:12:3"), "text: " . text)
    DlgEnd(dlg, IDNO)
    Np3Hwnd := Np3WaitMain(Np3Pid)
} else {
    Np3Hwnd := Np3WaitMain(Np3Pid)
    Fail("command line file.txt:12:3: error box names that file", Np3Hwnd ? "no box; title: " . Title() : "no box, no main window")
}
CloseStarted()

; --- Open file at caret, new window per open ------------------------------------------------------
mainHwnd := Np3Start('"links.txt"', "Notepad3.ini")
mainPid := Np3Pid
RefreshMenus()
ExpectTrue("Reuse Window off with /n", !MenuChecked(42016)) ; IDM_SET_REUSEWINDOW

CaretInLine(0, 3)
OpenAtCaret()
ExpectNothingOpens("at caret file.txt:99999999999", mainPid)

CaretInLine(1, 3)
OpenAtCaret()
child := WaitNewNp3()
if child {
    UseInstance(child, Np3WaitMain(child))
    if Np3Hwnd {
        ExpectTrue("at caret file.txt:12:3: new window opens file.txt", WaitTitle("file.txt"), "title: " . Title())
        Sleep(300)
        Expect("at caret file.txt:12:3: caret on line 12", CaretLine(), 12)
        Expect("at caret file.txt:12:3: caret in column 3", CaretColumn() + 1, 3)
        Np3Close()
    } else {
        Fail("at caret file.txt:12:3: new window opens file.txt", "the new Notepad3 shows no main window")
        ProcessClose(child)
    }
} else
    Fail("at caret file.txt:12:3: new window opens file.txt", "no second Notepad3 started")
UseInstance(mainPid, mainHwnd)

; --- Open file at caret with Reuse Window ---------------------------------------------------------
Np3CmdSync(42016)
RefreshMenus()
if !ExpectTrue("Reuse Window on", MenuChecked(42016)) {
    Np3Finish()
}

CaretInLine(0, 3)
OpenAtCaret()
ExpectNothingOpens("reuse, at caret file.txt:99999999999", mainPid)

CaretInLine(1, 3)
OpenAtCaret()
ExpectTrue("reuse, at caret file.txt:12:3: loads file.txt in this window", WaitTitle("file.txt"), "title: " . Title())
Sleep(300)
Expect("reuse, at caret file.txt:12:3: caret on line 12", CaretLine(), 12)
Expect("reuse, at caret file.txt:12:3: caret in column 3", CaretColumn() + 1, 3)
ExpectTrue("reuse, at caret file.txt:12:3: no new window", !WaitNewNp3(1000))

Np3Finish()
