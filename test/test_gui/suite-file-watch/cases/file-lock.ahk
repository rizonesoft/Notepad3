; File > Lock File (Read-Shared): no other program can write the file, also after Save, Reload and Save As, and the
; file left by Save As is free; a file another program writes shows an error box and is not locked.
Case_FileLock() {
    LOCKED := RunDir . "\files\file-lock\locked.txt"
    SECOND := RunDir . "\files\file-lock\saved-as.txt"
    ; Whether another program can open the file for writing; a missing file can be written.
    CanWrite(path) {
        local h := DllCall("CreateFileW", "Str", path, "UInt", 0x40000000, "UInt", 7, "Ptr", 0, "UInt", 3, "UInt", 0, "Ptr", 0, "Ptr") ; GENERIC_WRITE, share all, OPEN_EXISTING
        if (h = -1)
            return A_LastError != 32 ; ERROR_SHARING_VIOLATION
        DllCall("CloseHandle", "Ptr", h)
        return true
    }
    WaitWritable(path, writable) {
        local start := A_TickCount
        while (A_TickCount - start < 3000) {
            if (CanWrite(path) = writable)
                return true
            Sleep(100)
        }
        return false
    }
    MenuLocked() {
        RefreshMenus()
        return MenuChecked(40027) ; IDM_FILE_LOCK_SHARE_READ
    }

    Np3OpenFile("files\file-lock\locked.txt")
    ExpectTrue("writable before the lock", CanWrite(LOCKED))
    Np3CmdSync(40027)
    ExpectTrue("locked", WaitWritable(LOCKED, false))
    ExpectTrue("menu item checked", MenuLocked())
    Sci(2329) ; SCI_NEWLINE
    Np3Save()
    Expect("saved while locked", FileRead(LOCKED, "UTF-8"), GetDocText())
    ExpectTrue("locked after Save", WaitWritable(LOCKED, false))
    Np3CmdSync(40002) ; IDM_FILE_REVERT
    ExpectTrue("locked after Reload", WaitWritable(LOCKED, false))

    ; Save As keeps the lock only without "Reset on New", which makes it the global mode.
    try {
        SetWatchMode(4, 0)
        Np3Cmd(40007) ; IDM_FILE_SAVEAS
        dlg := WaitDlg("", 5)
        if ExpectTrue("Save As dialog", dlg) {
            ControlSetText(SECOND, "Edit1", "ahk_id " . dlg)
            ControlSend("{Enter}", "Edit1", "ahk_id " . dlg)
            ExpectTrue("Save As dialog closed", WinWaitClose("ahk_id " . dlg, , 5))
            ExpectTrue("Save As finished", WinWait("saved-as.txt ahk_id " . Np3Hwnd, , 5))
            ExpectTrue("the new file is locked after Save As", WaitWritable(SECOND, false))
            ExpectTrue("the previous file is free after Save As", WaitWritable(LOCKED, true))
        }
    } finally {
        SetWatchMode(2, 0) ; settings.ini's FileWatchingMode
        SetWatchMode(2, 1)
    }

    Np3OpenFile("files\file-lock\locked.txt")
    writer := FileOpen(LOCKED, "rw")
    Np3Cmd(40027)
    box := WaitDlg("Notepad3", 5)
    if ExpectTrue("open elsewhere: error box", box) {
        text := DlgGetText(box, 18083) ; IDC_INFOBOXTEXT
        ExpectTrue("open elsewhere: text", InStr(text, "exclusive file lock") && InStr(text, "locked.txt"), Esc(text))
        DlgEnd(box)
    }
    ExpectTrue("open elsewhere: menu item not checked", !MenuLocked())
    writer.Close()
    ExpectTrue("open elsewhere: not locked", WaitWritable(LOCKED, true))
}
