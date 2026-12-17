; A file in a path beyond 4100 characters, opened from the command line: after a restart Recent Files holds the
; whole path, in the INI and in the Open Recent File dialog, and OK there loads the file (SaveRecentFiles=1).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

WaitTitle(part) {
    start := A_TickCount
    while (A_TickCount - start < 3000) {
        title := WinGetTitle("ahk_id " . Np3Hwnd)
        if InStr(title, part)
            return title
        Sleep(100)
    }
    return WinGetTitle("ahk_id " . Np3Hwnd)
}
EndsWith(text, tail) => StrLen(text) >= StrLen(tail) && SubStr(text, -StrLen(tail)) == tail

; Text of a list-view item through memory in Notepad3's process (LVM_GETITEMTEXTW; LVITEMW: pszText at 24,
; cchTextMax at 32, 88 bytes on x64; at 20 and 24, 60 bytes on x86).
ListViewText(lv, item, cch) {
    x86 := Np3Is32(), size := x86 ? 60 : 88
    hProc := DllCall("OpenProcess", "UInt", 0x0438, "Int", 0, "UInt", Np3Pid, "Ptr")
    if !hProc
        throw Error("OpenProcess failed")
    remote := DllCall("VirtualAllocEx", "Ptr", hProc, "Ptr", 0, "UPtr", size + cch * 2, "UInt", 0x3000, "UInt", 0x04, "Ptr")
    try {
        lvi := Buffer(size, 0)
        NumPut(x86 ? "UInt" : "Ptr", remote + size, lvi, x86 ? 20 : 24)
        NumPut("Int", cch, lvi, x86 ? 24 : 32)
        DllCall("WriteProcessMemory", "Ptr", hProc, "Ptr", remote, "Ptr", lvi, "UPtr", size, "Ptr", 0)
        len := SendMessage(0x1073, item, remote, lv, , , , , 5000) ; LVM_GETITEMTEXTW
        text := Buffer(cch * 2, 0)
        DllCall("ReadProcessMemory", "Ptr", hProc, "Ptr", remote + size, "Ptr", text, "UPtr", cch * 2, "Ptr", 0)
    } finally {
        DllCall("VirtualFreeEx", "Ptr", hProc, "Ptr", remote, "UPtr", 0, "UInt", 0x8000)
        DllCall("CloseHandle", "Ptr", hProc)
    }
    return StrGet(text, len, "UTF-16")
}

longPath := FileRead("long-path.txt", "UTF-8")
; the folders below the run folder and the file name; the stored entry may be relative to the program folder
tail := RegExReplace(longPath, "^.*?\\(?=A{200}\\)")
Info("long path length", StrLen(longPath))
; PathLib adds the \\?\ prefix itself when long paths are not enabled: the test runs either way
Info("LongPathsEnabled", RegRead("HKLM\SYSTEM\CurrentControlSet\Control\FileSystem", "LongPathsEnabled", 0))

Np3Start('"' . longPath . '"')
Expect("first start: text loaded", GetDocText(), "long path file`r`n")
Np3Close()

entry := Trim(IniRead("settings.ini", "Recent Files", "01", ""), '"')
Info("INI entry length", StrLen(entry))
ExpectTrue("exit: Recent Files entry 01 holds the whole path", EndsWith(entry, tail), "entry: " . SubStr(entry, 1, 80) . "...")

Np3Start()
Np3Cmd(40024) ; IDM_FILE_RECENT
dlg := WaitDlg("Open Recent File", 5)
if !dlg
    throw Error("Open Recent File dialog did not open")
lv := DlgItem(dlg, 18047) ; IDC_FILEMRU
Expect("restart: Recent Files lists one entry", ListViewGetContent("Count", lv), 1)
text := ListViewText(lv, 0, 32770)
ExpectTrue("restart: dialog entry holds the whole path", EndsWith(text, tail), "length " . StrLen(text))
; the only entry is selected when the dialog opens (_FileMRU_UpdateView)
ExpectTrue("restart: OK opens the entry", DlgEnd(dlg, IDOK, 5))
ExpectTrue("restart: title shows the file name", InStr(WaitTitle("long_mru.txt"), "long_mru.txt"), "title: " . WinGetTitle("ahk_id " . Np3Hwnd))
Expect("restart: text loaded", GetDocText(), "long path file`r`n")
Np3Finish()
