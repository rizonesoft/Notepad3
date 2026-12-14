; Message boxes after a failed save: system error text, layout and the hidden "don't display again" box.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; System message text as InfoBoxLng appends it for the en-US UI (FormatMessage with LANGID 0x0409).
SysMessage(err) {
    buf := Buffer(4096, 0)
    n := DllCall("FormatMessageW", "UInt", 0x1200, "Ptr", 0, "UInt", err, "UInt", 0x0409, "Ptr", buf, "UInt", 2048, "Ptr", 0, "UInt")
    return n ? StrGet(buf, n) : ""
}

; [left, top, right, bottom] of the work area of the monitor nearest to a window.
WorkArea(hwnd) {
    mon := DllCall("MonitorFromWindow", "Ptr", hwnd, "UInt", 2, "Ptr")
    mi := Buffer(40, 0)
    NumPut("UInt", 40, mi)
    DllCall("GetMonitorInfoW", "Ptr", mon, "Ptr", mi)
    return [NumGet(mi, 20, "Int"), NumGet(mi, 24, "Int"), NumGet(mi, 28, "Int"), NumGet(mi, 32, "Int")]
}

CheckLayout(check, dlg, buttons) {
    WinGetPos(&tx, &ty, &tw, &th, "ahk_id " . DlgItem(dlg, 18083)) ; IDC_INFOBOXTEXT
    for id in buttons {
        WinGetPos(&bx, &by, , , "ahk_id " . DlgItem(dlg, id))
        ExpectTrue(check . ": button " . id . " below the text", by >= ty + th, "button top " . by . ", text bottom " . (ty + th))
    }
    ExpectTrue(check . ": no 'don't display again' box", !DllCall("IsWindowVisible", "Ptr", DlgItem(dlg, 18084)))
    WinGetPos(&dx, &dy, &dw, &dh, "ahk_id " . dlg)
    wa := WorkArea(dlg)
    ExpectTrue(check . ": box inside the work area", dx >= wa[1] && dy >= wa[2] && dx + dw <= wa[3] && dy + dh <= wa[4],
        Format("box {},{} {}x{}, work area {},{}-{},{}", dx, dy, dw, dh, wa*))
}

; --- file locked by another process: generic save error with the system text ---------------------
Np3Start('"locked.txt"')
Sci(2329) ; SCI_NEWLINE: a save is needed
lock := FileOpen(RunDir . "\locked.txt", "rw-rwd")
Np3Cmd(40006) ; IDM_FILE_SAVE
dlg := WaitDlg("", 5)
if !dlg {
    Fail("locked file: error box", "no box after a failed save")
} else {
    text := DlgGetText(dlg, 18083)
    Info("locked file: box text", Esc(text))
    ExpectTrue("locked file: names the file", InStr(text, 'Error saving "') = 1 && InStr(text, 'locked.txt"'), Esc(text))
    sys := SysMessage(32) ; ERROR_SHARING_VIOLATION
    if (sys = "") {
        Warn("locked file: system text", "no en-US system message table on this Windows; the box shows no system text")
        ExpectTrue("locked file: no system text appended", !InStr(text, "`n`n"), Esc(text))
    } else {
        ExpectTrue("locked file: system text appended", SubStr(text, -StrLen(sys)) == sys && InStr(text, "`n`n" . sys), "expected suffix [" . Esc(sys) . "]")
    }
    CheckLayout("locked file", dlg, [IDOK])
    Manual("locked file: DPI", "with the box open, move it to a monitor with another DPI: text and button keep their layout")
    DlgEnd(dlg, IDOK)
}
lock.Close()
Np3Close()

; --- read-only file attribute: Notepad3 asks before saving elsewhere ------------------------------
Np3Start('"readonly.txt"')
Sci(2329)
FileSetAttrib("+R", RunDir . "\readonly.txt") ; after loading, so the document is not view-only
Np3Cmd(40006)
dlg := WaitDlg("", 5)
if !dlg {
    Fail("read-only file: question box", "no box")
} else {
    text := DlgGetText(dlg, 18083)
    ExpectTrue("read-only file: text", InStr(text, 'readonly.txt" is read only. Save to a different file?') && SubStr(text, 1, 1) = '"', Esc(text))
    CheckLayout("read-only file", dlg, [IDYES, IDNO])
    DlgEnd(dlg, IDNO)
}
FileSetAttrib("-R", RunDir . "\readonly.txt")
Np3Close()

Manual("read-only folder", "save into a folder without write access: the elevation question (or, elevated, the error with 'Access is denied.') looks as before")
Np3Finish()
