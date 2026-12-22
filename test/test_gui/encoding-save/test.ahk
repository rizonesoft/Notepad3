; Change Encoding to ANSI and to Windows-1251 converts the text and saves it in that code page; UTF-16 LE and BE
; with BOM and Windows-1252 files round-trip after an edit, with atomic save off and on, and leave no temporary file;
; a hidden file is saved and stays hidden.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; settings.ini sets AtomicFileSave=0, settings-atomic.ini AtomicFileSave=1. Both show only the encoding section
; (STATUS_CODEPAGE = 7) with empty prefix and postfix: status bar part 1 is the label of the current encoding.
ACP := DllCall("GetACP", "UInt")

; Starts Notepad3 on a file without waiting for the foreground: a message box may own it.
StartOn(file, args := "", ini := "settings.ini") {
    global Np3Pid, Np3Hwnd, Np3Pids
    Run('"' . Np3Exe . '" /n /f "' . ini . '" ' . (args != "" ? args . " " : "") . '"' . file . '"', RunDir, , &pid)
    Np3Pids.Push(pid)
    Np3Pid := pid
    Np3Hwnd := Np3WaitMain(pid)
    if !Np3Hwnd
        throw Error("Notepad3 main window did not appear for " . file)
}
; Text of the message boxes that appear within the time, each closed with OK.
CloseDialogs(timeoutMs := 1500) {
    texts := "", start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        dlg := WinExist("ahk_class #32770 ahk_pid " . Np3Pid)
        if dlg {
            texts .= "[" . StrReplace(WinGetText("ahk_id " . dlg), "`r`n", " | ") . "]"
            PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
            WinWaitClose("ahk_id " . dlg, , 2)
            start := A_TickCount
        }
        Sleep(100)
    }
    return texts
}
; Status bar encoding label, once it differs from `previous`.
EncodingLabel(previous := "") {
    start := A_TickCount
    while (((label := StatusText(1)) = "" || label == previous) && A_TickCount - start < 2000)
        Sleep(100)
    return label
}
AppendText(text) {
    buf := Buffer(StrPut(text, "UTF-8"))
    StrPut(text, buf, "UTF-8")
    SciRemote(2282, buf.Size - 1, buf) ; SCI_APPENDTEXT
}
Listing() {
    names := ""
    Loop Files, RunDir . "\*", "FD"
        names .= A_LoopFileName . "|"
    return Sort(names, "D|")
}
SaveNow(check) {
    try {
        Np3CmdSync(40006) ; IDM_FILE_SAVE
        return true
    } catch {
        Fail(check, "save did not return; message boxes: " . CloseDialogs())
        return false
    }
}
; EditSetNewEncoding asks before converting a non-empty document (IDS_MUI_ASK_ENCODING); answered with Yes.
ConfirmRecode(check) {
    dlg := WaitDlg("", 3)
    if !dlg {
        Fail(check, "no question before the conversion")
        return
    }
    text := DlgGetText(dlg, 18083) ; IDC_INFOBOXTEXT
    ExpectTrue(check, InStr(text, "Switching the file encoding"), "text: " . text)
    DlgEnd(dlg, IDYES)
}

; --- Change Encoding (EditConvertText): the text is converted, characters missing in the code page become '?' ---
cjk := Chr(0x4E2D)
if (ACP = 1252) {
    StartOn("convert-ansi.txt")
    Expect("convert to ANSI: no message box", CloseDialogs(), "")
    Expect("convert to ANSI: loaded as UTF-8", EncodingLabel(), "Unicode (UTF-8)")
    SetDocText("Gr" . Chr(0xFC) . Chr(0xDF) . "e " . Chr(0x20AC) . " caf" . Chr(0xE9) . " " . cjk . "`r`n")
    Np3Cmd(40100) ; IDM_ENCODING_ANSI
    ConfirmRecode("convert to ANSI: question")
    label := EncodingLabel("Unicode (UTF-8)")
    ExpectTrue("convert to ANSI: encoding", RegExMatch(label, "^ANSI"), "encoding: " . label)
    Expect("convert to ANSI: text", GetDocText(), "Gr" . Chr(0xFC) . Chr(0xDF) . "e " . Chr(0x20AC) . " caf" . Chr(0xE9) . " ?`r`n")
    if SaveNow("convert to ANSI: saved")
        ExpectFile("convert to ANSI: saved bytes", RunDir . "\convert-ansi.txt", RunDir . "\expected-convert-ansi.txt")
    Expect("convert to ANSI: no message box after save", CloseDialogs(800), "")
    Np3Close()
} else
    Warn("convert to ANSI", "system ANSI code page is " . ACP . ", not 1252")

cyr := Chr(0x41F) . Chr(0x440) . Chr(0x438) . Chr(0x432) . Chr(0x435) . Chr(0x442) . ", " . Chr(0x43C) . Chr(0x438) . Chr(0x440) . "! " . Chr(0x2116) . " " . Chr(0x20AC) . " "
StartOn("convert-1251.txt")
Expect("convert to Windows-1251: no message box", CloseDialogs(), "")
Expect("convert to Windows-1251: loaded as UTF-8", EncodingLabel(), "Unicode (UTF-8)")
SetDocText(cyr . cjk . "`r`n")
; IDM_ENCODING_SELECT with HIWORD = IDM_ENCODING_SELECT + encoding index skips the dialog, as the command line's
; encoding switch sends it; 30 is Windows-1251 in g_Encodings (src\uchardet\EncodingDetection.cpp).
PostMessage(WM_COMMAND, ((40105 + 30) << 16) | 40105, 0, , "ahk_id " . Np3Hwnd)
ConfirmRecode("convert to Windows-1251: question")
label := EncodingLabel("Unicode (UTF-8)")
ExpectTrue("convert to Windows-1251: encoding", RegExMatch(label, "^Windows-1251"), "encoding: " . label)
Expect("convert to Windows-1251: text", GetDocText(), cyr . "?`r`n")
if SaveNow("convert to Windows-1251: saved")
    ExpectFile("convert to Windows-1251: saved bytes", RunDir . "\convert-1251.txt", RunDir . "\expected-convert-1251.txt")
Expect("convert to Windows-1251: no message box after save", CloseDialogs(800), "")
Np3Close()

; --- Round trips: load, append a line, save; the bytes before the edit stay as they were ---
RoundTrip(scenario, file, args, ini, labelPattern, expected) {
    StartOn(file, args, ini)
    Expect(scenario . ": no message box", CloseDialogs(), "")
    label := EncodingLabel()
    ExpectTrue(scenario . ": encoding", RegExMatch(label, labelPattern), "encoding: " . label)
    AppendText("Ende " . Chr(0xE4) . "`r`n")
    before := Listing()
    if SaveNow(scenario . ": saved")
        ExpectFile(scenario . ": saved bytes", RunDir . "\" . file, RunDir . "\" . expected)
    Expect(scenario . ": no message box after save", CloseDialogs(800), "")
    Expect(scenario . ": no temporary file left", Listing(), before)
    Np3Close()
}
for mode in [["save", "settings.ini", "atomic save off"], ["atomic", "settings-atomic.ini", "atomic save on"]] {
    RoundTrip(mode[3] . " - UTF-16 LE BOM", mode[1] . "-utf16le.txt", "", mode[2], "^Unicode \(UTF-16\) LE BOM$", "expected-utf16le.txt")
    RoundTrip(mode[3] . " - UTF-16 BE BOM", mode[1] . "-utf16be.txt", "", mode[2], "^Unicode \(UTF-16\) BE BOM$", "expected-utf16be.txt")
    ; forced: a short Windows-1252 text is not detected reliably
    RoundTrip(mode[3] . " - Windows-1252", mode[1] . "-1252.txt", "/e cp1252", mode[2], "^Windows-1252|^ANSI \(CP-1252\)", "expected-1252.txt")

    hidden := RunDir . "\" . mode[1] . "-hidden.txt"
    WriteText(hidden, "line 1`r`n")
    FileSetAttrib("+H", hidden)
    StartOn(mode[1] . "-hidden.txt", "", mode[2])
    Expect(mode[3] . " - hidden: no message box", CloseDialogs(), "")
    AppendText("line 2`r`n")
    if SaveNow(mode[3] . " - hidden: saved")
        Expect(mode[3] . " - hidden: file", FileRead(hidden), "line 1`r`nline 2`r`n")
    Expect(mode[3] . " - hidden: no message box after save", CloseDialogs(800), "")
    ExpectTrue(mode[3] . " - hidden: stays hidden", InStr(FileGetAttrib(hidden), "H"), FileGetAttrib(hidden))
    Np3Close()
}
Np3Finish()
