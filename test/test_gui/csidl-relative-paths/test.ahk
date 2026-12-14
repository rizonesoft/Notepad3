; Settings with %CSIDL:MYDOCUMENTS%-relative paths (Favorites, Open With directory) stay relative after a save.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

ini := RunDir . "\settings.ini"
docs := DocumentsFolder()
dirs := [docs . "\NP3GuiTestFavorites", docs . "\NP3GuiTestOpenWith"]
existed := [DirExist(dirs[1]) != "", DirExist(dirs[2]) != ""]

DocumentsFolder() {
    ; FOLDERID_Documents {FDD39AD0-238F-46AF-ADB4-6C85480369C7}
    guid := Buffer(16)
    DllCall("ole32\CLSIDFromString", "Str", "{FDD39AD0-238F-46AF-ADB4-6C85480369C7}", "Ptr", guid)
    DllCall("shell32\SHGetKnownFolderPath", "Ptr", guid, "UInt", 0, "Ptr", 0, "Ptr*", &p := 0)
    path := StrGet(p, "UTF-16")
    DllCall("ole32\CoTaskMemFree", "Ptr", p)
    return path
}
IniValue(text, key) => RegExMatch(text, "m)^" . key . "=(.*?)\R?$", &m) ? m[1] : "(missing)"

Np3Start()
Np3Cmd(42035) ; IDM_SET_SAVESETTINGSNOW (forced save writes every non-default path)
dlg := WaitDlg("Notepad3", 5)
if dlg {
    text := DlgGetText(dlg, 18083) ; IDC_INFOBOXTEXT
    ExpectTrue("save confirmed", InStr(text, "have been saved"), "text: " . text)
    DlgEnd(dlg, IDOK)
} else
    Fail("save confirmed", "no message after Save Settings")
Np3Close()

saved := FileRead(ini)
for key in ["Favorites", "OpenWithDir"] {
    value := IniValue(saved, key)
    ExpectTrue(key . " stays %CSIDL:MYDOCUMENTS%-relative", RegExMatch(value, "^%CSIDL:MYDOCUMENTS%\\NP3GuiTest" . (key = "Favorites" ? "Favorites" : "OpenWith") . "\\?$"), "saved as " . value)
}

; The paths need not exist; the test leaves Documents as it found it.
for i, dir in dirs {
    if !existed[i] && DirExist(dir) {
        Warn("Documents untouched", dir . " was created; removed")
        try DirDelete(dir)
    }
}
Manual("themes", "a theme or toolbar bitmap path under Documents saved by Notepad3 starts with %CSIDL:MYDOCUMENTS%")
Np3Finish()
