; File Change Notification dialog: each of the five modes is preselected, saves, and survives a restart;
; FileWatchingMode in the INI keeps its number (0 none, 1 silent, 2 message box, 3 auto-reload, 4 lock).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

names := ["none", "silent indicator", "message box", "auto-reload", "exclusive lock"]
expected := 0 ; settings.ini starts with FileWatchingMode=0
Loop 5 {
    next := Mod(expected + 1, 5)
    Np3Start('"watched.txt"')
    Np3Cmd(42022) ; IDM_SET_CHANGENOTIFY
    dlg := WaitDlg("File Change Notification")
    if !dlg
        throw Error("File Change Notification dialog did not open")
    checked := ""
    Loop 5
        if DlgIsChecked(dlg, 18199 + A_Index) ; IDC_RADIO_BTN_A..E
            checked .= A_Index - 1
    Expect("mode " . expected . " (" . names[expected + 1] . ") preselected after restart", checked, expected)
    Loop 5
        DlgSetCheck(dlg, 18199 + A_Index, A_Index - 1 = next)
    ExpectTrue("mode " . next . " selected, dialog closed with OK", DlgEnd(dlg))
    Np3Close()
    ; the default (2) is saved by removing the key
    Expect("mode " . next . " saved as FileWatchingMode=" . next, IniRead("settings.ini", "Settings", "FileWatchingMode", 2), next)
    expected := next
}
Np3Finish()
