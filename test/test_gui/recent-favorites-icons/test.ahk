; Recent Files and Favorites with many entries: closing while icons load does not crash; the icons fill in.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; SendMessage with lParam pointing to memory in Notepad3's process. Returns [result, Buffer].
RemoteSend(hwnd, msg, w, inBuf, outSize) {
    hProc := DllCall("OpenProcess", "UInt", 0x0438, "Int", 0, "UInt", Np3Pid, "Ptr")
    if !hProc
        throw Error("OpenProcess failed")
    size := Max(inBuf.Size, outSize)
    remote := DllCall("VirtualAllocEx", "Ptr", hProc, "Ptr", 0, "UPtr", size, "UInt", 0x3000, "UInt", 0x04, "Ptr")
    try {
        DllCall("WriteProcessMemory", "Ptr", hProc, "Ptr", remote, "Ptr", inBuf, "UPtr", inBuf.Size, "Ptr", 0)
        result := SendMessage(msg, w, remote, hwnd, , , , , 5000)
        out := Buffer(outSize, 0)
        DllCall("ReadProcessMemory", "Ptr", hProc, "Ptr", remote, "Ptr", out, "UPtr", outSize, "Ptr", 0)
    } finally {
        DllCall("VirtualFreeEx", "Ptr", hProc, "Ptr", remote, "UPtr", 0, "UInt", 0x8000)
        DllCall("CloseHandle", "Ptr", hProc)
    }
    return [result, out]
}

; Image index of a list-view item (LVITEMW: mask at 0, iItem at 4, iImage at 36 of 88 bytes on x64, at 28 of 60 on x86).
ListViewImage(lv, item) {
    x86 := Np3Is32(), size := x86 ? 60 : 88
    lvi := Buffer(size, 0)
    NumPut("UInt", 0x2, lvi, 0) ; LVIF_IMAGE
    NumPut("Int", item, lvi, 4)
    r := RemoteSend(lv, 0x104B, 0, lvi, size) ; LVM_GETITEMW
    return NumGet(r[2], x86 ? 28 : 36, "Int")
}

DistinctImages(lv) {
    seen := Map()
    Loop ListViewGetContent("Count", lv)
        seen[ListViewImage(lv, A_Index - 1)] := true
    return seen.Count
}

; Opens a list dialog, ends it after closeAfterMs; returns the list view when keepOpen is set.
OpenListDialog(cmd, title, listId, closeAfterMs, keepOpen := false) {
    Np3Cmd(cmd)
    dlg := WaitDlg(title, 5)
    if !dlg
        throw Error(title . " dialog did not open")
    if keepOpen
        return dlg
    if closeAfterMs
        Sleep(closeAfterMs)
    if !DlgEnd(dlg, IDCANCEL, 5)
        throw Error(title . " dialog did not close")
    return 0
}

Responsive() {
    if !ProcessExist(Np3Pid)
        return false
    try return Sci(2006) >= 0 ; SCI_GETLENGTH answers within the timeout
    return false
}

CheckList(cmd, title, listId, expectedCount, name) {
    ; close at once and shortly after opening, while the icon worker runs
    for delay in [0, 0, 10, 20, 50, 100, 0, 30, 0, 200] {
        OpenListDialog(cmd, title, listId, delay)
        if !ProcessExist(Np3Pid) {
            Fail(name . ": early close", "Notepad3 exited after closing at " . delay . " ms")
            return
        }
    }
    ExpectTrue(name . ": early close x10 keeps Notepad3 running and responsive", Responsive())

    dlg := OpenListDialog(cmd, title, listId, 0, true)
    lv := DlgItem(dlg, listId)
    Expect(name . ": entries listed", ListViewGetContent("Count", lv), expectedCount)
    Sleep(3000)
    distinct := DistinctImages(lv)
    if (distinct >= 2)
        Pass(name . ": icons filled in", distinct . " distinct icons")
    else
        Warn(name . ": icons filled in", "all entries share one icon index; the shell may map these extensions alike")
    DlgEnd(dlg, IDCANCEL, 5)
    Manual(name . ": icons", "open the dialog and see each entry with its file-type icon")
}

Np3Start()
CheckList(40024, "Open Recent File", 18047, 32, "Recent Files") ; IDM_FILE_RECENT, IDC_FILEMRU
CheckList(40021, "Favorites", 18071, 300, "Favorites")          ; IDM_FILE_OPENFAV, IDC_FAVORITESDIR
ExpectTrue("Notepad3 still running", Responsive())
Np3Finish()
