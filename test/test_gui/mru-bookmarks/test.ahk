; Bookmarks with the Recent Files entry (SaveRecentFiles=1): 150 bookmarks on lines 10000 to 19983, an 899-character
; list, are saved as BMRK01 on exit and return on the same lines when the file is opened again.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; Lines carrying MARKER_NP3_BOOKMARK (9), joined by ";" as EditGetBookmarkList stores them.
BookmarkList() {
    count := Sci(2154) ; SCI_GETLINECOUNT
    list := "", line := 0
    loop {
        line := Sci(2047, line, 0x200) ; SCI_MARKERNEXT
        if (line < 0 || line >= count)
            break
        list .= (list = "" ? "" : ";") . line
        line += 1
    }
    return list
}

expected := ""
Loop 150
    expected .= (A_Index = 1 ? "" : ";") . (10000 + 67 * (A_Index - 1))
Info("bookmark list", StrLen(expected) . " characters")

Np3Start('"big.txt"')
Expect("first open: lines loaded", Sci(2154), 20001) ; SCI_GETLINECOUNT
for line in StrSplit(expected, ";")
    Sci(2043, line, 9) ; SCI_MARKERADD, MARKER_NP3_BOOKMARK
Expect("first open: bookmarks set", BookmarkList(), expected)
Np3Close()

Expect("exit: BMRK01 holds every bookmark", IniRead("settings.ini", "Recent Files", "BMRK01", ""), expected)

; the command line opens a file in Recent Files with its bookmarks, as the Recent Files dialog does (FileLoad)
Np3Start('"big.txt"')
Expect("reopen: every bookmark on its line", BookmarkList(), expected)
Np3Finish()
