; Log monitoring (/l, View > Monitoring Log): the read-only document follows appends to the end, also a
; quick burst; the menu turns it off (FileWatchingMode 1, silent indicator, applies) and on again; a log
; rotation (delete, re-create) keeps it on; a file that does not reappear ends it.
; The script is the only writer and checks only after writing: each check waits until the document
; matches the file, never an intermediate state.
; timeout: 120
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

LogFile := RunDir . "\log.txt"
IDM_VIEW_CHASING_DOCTAIL := 41052
global LineNo := 0

; Shares read access like a logger: FileAppend's handle makes Notepad3's reload fail with a sharing violation.
Append(count := 1) {
    global LineNo
    Loop count {
        LineNo += 1
        f := FileOpen(LogFile, "a", "UTF-8-RAW")
        f.Write("New Log Line " . LineNo . "`r`n")
        f.Close()
        if (count > 1)
            Sleep(50)
    }
}
AnyDialog() => WinExist("ahk_class #32770 ahk_pid " . Np3Pid)
Monitoring() {
    RefreshMenus()
    return MenuChecked(IDM_VIEW_CHASING_DOCTAIL)
}
WaitMonitoring(on, timeoutMs) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        if (!!Monitoring() == on)
            return true
        Sleep(100)
    }
    return false
}
CaretAtEnd() => Sci(2008) == Sci(2006) ; SCI_GETCURRENTPOS, SCI_GETLENGTH
; SCI_GETFIRSTVISIBLELINE + SCI_LINESONSCREEN reaches SCI_GETLINECOUNT
LastLineVisible() => Sci(2152) + Sci(2370) >= Sci(2154) - 1
ReadOnly() => Sci(2140) ; SCI_GETREADONLY
; The document equals the file with the caret at its end; a read during a reload fails one poll only.
WaitConverged(timeoutMs) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        if (GetDocText() == FileRead(LogFile, "UTF-8") && CaretAtEnd())
            return true
        Sleep(100)
    }
    doc := GetDocText(), file := FileExist(LogFile) ? FileRead(LogFile, "UTF-8") : ""
    Info("not converged", Format("document {} chars, last line [{}]; file {} chars, last line [{}]; caret {} of {}",
        StrLen(doc), LastLine(doc), StrLen(file), LastLine(file), Sci(2008), Sci(2006)))
    return false
}
LastLine(text) => RegExReplace(text, "s)^.*\n(?=.)|\r?\n$")

text := ""
Loop 300
    text .= "New Log Line " . A_Index . "`r`n"
LineNo := 300
WriteText(LogFile, text)

; --- start with /l ---
Np3Start('/l "log.txt"')
ExpectTrue("start: monitoring on", WaitMonitoring(true, 5000))
ExpectTrue("start: document follows the file, caret at the end", WaitConverged(5000))
ExpectTrue("start: read-only", ReadOnly())
ExpectTrue("start: last line visible", LastLineVisible(), Format("first visible {}, on screen {}, lines {}", Sci(2152), Sci(2370), Sci(2154)))

; --- single appends ---
follows := 0
Loop 5 {
    Append()
    follows += WaitConverged(5000)
}
Expect("appends: document follows each of 5 appends", follows, 5)

; --- burst: 100 lines at 50 ms ---
Append(100)
ExpectTrue("burst: document follows 100 quick appends", WaitConverged(10000))
ExpectTrue("burst: last line visible", LastLineVisible(), Format("first visible {}, on screen {}, lines {}", Sci(2152), Sci(2370), Sci(2154)))
ExpectTrue("burst: no dialog", !AnyDialog())
ExpectTrue("burst: still monitoring", Monitoring())
ExpectTrue("burst: still read-only", ReadOnly())

; --- menu off: the silent indicator of FileWatchingMode=1 applies ---
Np3CmdSync(IDM_VIEW_CHASING_DOCTAIL)
ExpectTrue("menu off: monitoring off", !Monitoring())
ExpectTrue("menu off: not read-only", !ReadOnly())
before := GetDocText()
Append()
flagged := false
start := A_TickCount
while (A_TickCount - start < 5000 && !flagged) {
    Sleep(100)
    flagged := InStr(WinGetTitle("ahk_id " . Np3Hwnd), "[@]")
}
ExpectTrue("menu off: title shows the changed indicator", flagged, WinGetTitle("ahk_id " . Np3Hwnd))
ExpectTrue("menu off: document not reloaded", GetDocText() == before)

; --- menu on: reloads and follows again ---
Np3CmdSync(IDM_VIEW_CHASING_DOCTAIL)
ExpectTrue("menu on: monitoring on", Monitoring())
ExpectTrue("menu on: document reloads", WaitConverged(5000))
ExpectTrue("menu on: read-only", ReadOnly())
ExpectTrue("menu on: title has no changed indicator", !InStr(WinGetTitle("ahk_id " . Np3Hwnd), "[@]"), WinGetTitle("ahk_id " . Np3Hwnd))
Append()
ExpectTrue("menu on: document follows an append", WaitConverged(5000))

; --- log rotation: the file reappears within the retry time ---
FileDelete(LogFile)
Sleep(1000)
LineNo := 0
Append()
ExpectTrue("rotation: document shows the re-created file", WaitConverged(5000))
ExpectTrue("rotation: still monitoring", Monitoring())
ExpectTrue("rotation: no dialog", !AnyDialog())
Append()
ExpectTrue("rotation: document follows an append", WaitConverged(5000))

; --- the file does not reappear: monitoring ends after the retries (10 s) ---
FileDelete(LogFile)
dialog := 0
ended := false
start := A_TickCount
while (A_TickCount - start < 15000 && !ended && !dialog) {
    Sleep(200)
    dialog := AnyDialog()
    ended := !Monitoring()
}
Info("deleted: monitoring ended after", (A_TickCount - start) . " ms")
ExpectTrue("deleted: monitoring ends", ended)
ExpectTrue("deleted: no dialog", !dialog, dialog ? WinGetTitle("ahk_id " . dialog) . ": " . StrReplace(WinGetText("ahk_id " . dialog), "`r`n", " | ") : "")
ExpectTrue("deleted: not read-only", !ReadOnly())

; The deleted file leaves the document unsaved: answer the save prompt with No.
PostMessage(0x0010, 0, 0, , "ahk_id " . Np3Hwnd) ; WM_CLOSE
if (box := WaitDlg("Notepad3", 3)) {
    Info("close: prompt", StrReplace(WinGetText("ahk_id " . box), "`r`n", " | "))
    DlgEnd(box, DlgItem(box, IDNO) ? IDNO : IDCANCEL)
}
if ProcessWaitClose(Np3Pid, 5) {
    Fail("close", "Notepad3 did not exit; killed")
    ProcessClose(Np3Pid)
}
ExitApp(Np3Failures ? 1 : 0)
