; Automatic saves: periodic ones on a worker while the user types, in each file-watching mode and with a direct write;
; an external change is never overwritten; the saves at suspend and at session end, by their window messages; Shift+Esc.
; timeout: 180
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

DOC := RunDir . "\docs\saved.txt"
global PERIODIC := 1, AT_SUSPEND := 2, AT_SHUTDOWN := 4 ; AutoSaveOptions

StartWith(options, mode := 0, atomic := 1, method := 0, args := '"docs\saved.txt"') {
    IniWrite(options, "settings.ini", "Settings", "AutoSaveOptions")
    IniWrite(mode, "settings.ini", "Settings", "FileWatchingMode")
    IniWrite(atomic, "settings.ini", "Settings2", "AtomicFileSave")
    IniWrite(method, "settings.ini", "Settings2", "FileWatchingMethod")
    Np3Start(args)
}
IsModified() => Sci(2159) ; SCI_GETMODIFY
WaitSaved(timeoutMs) {
    start := A_TickCount
    while (IsModified() && A_TickCount - start < timeoutMs)
        Sleep(100)
    Sleep(300) ; the title follows
    return !IsModified()
}
AnyDialog() => WinExist("ahk_class #32770 ahk_pid " . Np3Pid)
; Read only while no save runs: an open handle can fail the replacement.
FileText() => FileRead(DOC, "UTF-8")
AppendOutside() {
    f := FileOpen(DOC, "a")
    f.Write("from elsewhere`n")
    f.Close()
}
Listing() {
    names := ""
    Loop Files, RunDir . "\docs\*", "FD"
        names .= A_LoopFileName . "|"
    return names
}
; The text of the box that appears, closed with the button; "" for none.
AnswerBox(button, timeoutSec := 5) {
    box := WaitDlg("Notepad3", timeoutSec)
    if !box
        return ""
    text := DlgGetText(box, 18083) ; IDC_INFOBOXTEXT
    DlgEnd(box, button)
    return text
}

; --- periodic ---
for variant in [["watching off", 0, 1, 0], ["silent indicator", 1, 1, 0], ["message box, polling only", 2, 1, 1],
            ["auto-reload", 3, 1, 0], ["exclusive lock", 4, 1, 0], ["direct write", 2, 0, 0]] {
    name := "periodic, " . variant[1]
    StartWith(PERIODIC, variant[2], variant[3], variant[4])
    slowest := 0
    Loop 16 { ; four seconds: two saves run meanwhile
        start := A_TickCount
        Sci(2329) ; SCI_NEWLINE
        slowest := Max(slowest, A_TickCount - start)
        Sleep(250)
    }
    ExpectTrue(name . ": typing is not held up", slowest < 500, slowest . " ms for one key")
    ExpectTrue(name . ": saved once typing stops", WaitSaved(6000))
    title := WinGetTitle("ahk_id " . Np3Hwnd)
    ExpectTrue(name . ": title without * and [@]", !InStr(title, "*") && !InStr(title, "[@]"), title)
    Expect(name . ": file", FileText(), GetDocText())
    Expect(name . ": no temporary file left", Listing(), "saved.txt|")
    Sleep(1000)
    ExpectTrue(name . ": no dialog", !AnyDialog())
    if (variant[4] = 1) { ; FileWatchingMethod=1
        AppendOutside()
        box := WaitDlg("Notepad3", 5)
        if ExpectTrue(name . ": a later external change is reported", box && DlgItem(box, 11)) ; IDCONTINUE, only in the file-changed box
            DlgEnd(box, 4) ; IDRETRY = Reload
    }
    Np3Close()
}

; --- an external change ---
StartWith(PERIODIC)
AppendOutside()
external := FileText()
Sci(2329)
text := AnswerBox(IDOK, 6)
ExpectTrue("external change: the failed save is reported", InStr(text, "Error saving"), Esc(text))
Expect("external change: not overwritten", FileText(), external)
ExpectTrue("external change: the document stays modified", IsModified())
Np3Close()

; --- suspend: WM_POWERBROADCAST, PBT_APMSUSPEND ---
Suspend() => PostMessage(0x0218, 4, 0, , "ahk_id " . Np3Hwnd)
StartWith(AT_SUSPEND)
Sci(2329)
Suspend()
ExpectTrue("suspend: saved", WaitSaved(5000))
Expect("suspend: file", FileText(), GetDocText())
ExpectTrue("suspend: no dialog", !AnyDialog())
try {
    FileSetAttrib("+R", DOC)
    Sci(2329)
    Suspend()
    text := AnswerBox(IDOK)
    ExpectTrue("suspend, read-only file: reported", InStr(text, "Error saving"), Esc(text))
    Suspend()
    Expect("suspend, read-only file: reported once", AnswerBox(IDOK, 3), "")
} finally
    FileSetAttrib("-R", DOC)
Np3Close()
Manual("suspend: real", "with AutoSaveOptions=2 and a changed file, put Windows to sleep and resume: the file is saved")

; --- session end: WM_QUERYENDSESSION alone, so Notepad3 goes on ---
EndSession() => PostMessage(0x0011, 0, 0, , "ahk_id " . Np3Hwnd)
StartWith(AT_SHUTDOWN)
Sci(2329)
EndSession()
ExpectTrue("session end: saved", WaitSaved(5000))
Expect("session end: file", FileText(), GetDocText())
ExpectTrue("session end: no question", !AnyDialog())
Np3Close()

StartWith(AT_SHUTDOWN, , , , "")
SciSetBytes("unsaved")
EndSession()
text := AnswerBox(IDCANCEL)
ExpectTrue("session end, untitled: asks", text != "")
ExpectTrue("session end, untitled: Cancel keeps the document", IsModified() && GetDocText() == "unsaved", Esc(GetDocText()))
Np3Close()
Manual("session end: real", "with AutoSaveOptions=4 and a changed file, sign out of Windows: the file is saved")

; --- Shift+Esc: saves and closes without a question; the settings, with the window position, are saved too ---
IniWrite(1, "settings.ini", "Settings", "SaveSettings")
StartWith(0)
MonitorGetWorkArea(MonitorGetPrimary(), &left, &top)
WinMove(left + 120, top + 90, 900, 600, "ahk_id " . Np3Hwnd)
Sleep(300)
WinGetPos(&x, &y, &w, &h, "ahk_id " . Np3Hwnd)
Sci(2329)
expected := GetDocText()
PostMessage(WM_COMMAND, 20001, 0, , "ahk_id " . Np3Hwnd) ; CMD_SHIFTESC
if ExpectTrue("Shift+Esc: closed without a question", !ProcessWaitClose(Np3Pid, 5), AnyDialog() ? WinGetText("ahk_id " . AnyDialog()) : "") {
    Expect("Shift+Esc: file", FileText(), expected)
    StartWith(0)
    WinGetPos(&x2, &y2, &w2, &h2, "ahk_id " . Np3Hwnd)
    Expect("Shift+Esc: window position kept", x2 . "," . y2 . " " . w2 . "x" . h2, x . "," . y . " " . w . "x" . h)
}
Np3Finish()
