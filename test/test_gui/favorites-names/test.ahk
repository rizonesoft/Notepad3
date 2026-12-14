; Add to Favorites: the prefilled name, an edited name and a name with non-ASCII characters create the
; matching .lnk in the Favorites folder (inside the run dir), pointing at the current file.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; ids: IDC_ADDFAV_FILES 18119; InfoBox text 18083
favDir := RunDir . "\Favorites"
DirCreate(favDir)
target := RunDir . "\input.txt"

WaitInfoBox(timeoutMs := 3000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
            if DlgItem(hwnd, 18083)
                return hwnd
        Sleep(50)
    }
    return 0
}
; Opens Add to Favorites, optionally replaces the name, confirms and checks the created link.
AddFavorite(check, name := "") {
    global favDir, target
    Np3Cmd(40022) ; IDM_FILE_ADDTOFAV
    dlg := WaitDlg("Add to Favorites")
    if !dlg {
        Fail(check . ": dialog opens")
        return ""
    }
    prefill := DlgGetText(dlg, 18119)
    if (name != "")
        DlgSetText(dlg, 18119, name)
    else
        name := prefill
    DlgEnd(dlg, IDOK)
    ib := WaitInfoBox()
    if ib {
        Info(check . ": result", DlgGetText(ib, 18083))
        DlgEnd(ib, IDOK)
    }
    link := favDir . "\" . name . ".lnk"
    if ExpectTrue(check . ": link created", FileExist(link), "missing " . link) {
        ; WScript.Shell cannot open a .lnk whose name is outside the ANSI code page
        item := ComObject("Shell.Application").NameSpace(favDir).ParseName(name . ".lnk")
        Expect(check . ": link target", item.GetLink.Path, target)
    }
    return prefill
}

Np3Start('"input.txt"')
prefill := AddFavorite("prefilled name")
ExpectTrue("prefilled name is the file's display name", InStr(prefill, "input"), "prefill [" . prefill . "]")
AddFavorite("edited name", "Edited Favorite Name")
AddFavorite("non-ASCII name", "Fav " . Chr(0xDC) . "ml" . Chr(0xE4) . "ut " . Chr(0x20AC) . " " . Chr(0x4E2D) . Chr(0x6587))

Manual("Open Favorites", "File > Favorites: the three links are listed and open the file")
Np3Finish()
