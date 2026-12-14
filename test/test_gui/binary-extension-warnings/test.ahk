; A text file with an extension from the binary list (Styles.cpp Style_MaybeBinaryFile) gets no line-ending
; and no indentation warning, and its indentation is still detected; the same text as .txt is warned about.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; Starts Notepad3 on a file without waiting for the foreground: a warning box may own it.
StartOn(file) {
    global Np3Pid, Np3Hwnd, Np3Pids
    Run('"' . Np3Exe . '" /n /f "settings.ini" "' . file . '"', RunDir, , &pid)
    Np3Pids.Push(pid)
    Np3Pid := pid
    Np3Hwnd := Np3WaitMain(pid)
    if !Np3Hwnd
        throw Error("Notepad3 main window did not appear for " . file)
}
; Titles of the warning dialogs that appear within the time, each closed with Cancel. The question
; whether to load a file with an unknown extension is answered with Yes and not listed: only a
; loaded file reaches the checks.
CloseDialogs(timeoutMs := 2500) {
    titles := "", start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        dlg := WinExist("ahk_class #32770 ahk_pid " . Np3Pid)
        if dlg {
            unknown := InStr(WinGetText("ahk_id " . dlg), "unknown")
            if !unknown
                titles .= "[" . WinGetTitle("ahk_id " . dlg) . "]"
            PostMessage(WM_COMMAND, unknown ? IDYES : IDCANCEL, 0, , "ahk_id " . dlg)
            WinWaitClose("ahk_id " . dlg, , 2)
            start := A_TickCount
        }
        Sleep(100)
    }
    return titles
}

mixed := "one`r`ntwo`nthree`r`n`tfour`r`n    five`r`n`tsix`r`n    seven`r`n"
for ext in ["iso", "pdb", "txt"]
    WriteText(RunDir . "\mixed." . ext, mixed)
WriteText(RunDir . "\model.obj", "v 1 2 3`r`n    a`r`n    b`r`n    c`r`n    d`r`n")
WriteText(RunDir . "\model.txt", "v 1 2 3`r`n    a`r`n    b`r`n    c`r`n    d`r`n")

for ext in ["iso", "pdb"] {
    StartOn("mixed." . ext)
    Expect("mixed." . ext . " - no warning", CloseDialogs(), "")
    Expect("mixed." . ext . " - loaded", Sci(2154), 8) ; SCI_GETLINECOUNT
    Np3Close()
}

StartOn("mixed.txt")
titles := CloseDialogs()
ExpectTrue("mixed.txt - line ending warning", InStr(titles, "Inconsistent Line Endings"), titles)
ExpectTrue("mixed.txt - indentation warning", InStr(titles, "Inconsistent Indentation"), titles)
Np3Close()

StartOn("model.obj")
Expect("model.obj - no warning", CloseDialogs(), "")
Expect("model.obj - spaces detected (Use Tabs off)", Sci(2084), 0) ; SCI_GETUSETABS
Np3Close()

StartOn("model.txt")
Expect("model.txt - no warning", CloseDialogs(), "")
Expect("model.txt - spaces detected (Use Tabs off)", Sci(2084), 0)

Np3Finish()
