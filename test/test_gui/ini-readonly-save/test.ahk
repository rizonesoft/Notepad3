; A read-only INI: Save Settings asks to override, saves, and the file is read-only again afterwards.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

ini := RunDir . "\settings.ini"
OnExit((*) => (FileSetAttrib("-R", ini), 0)) ; leaves the run dir removable
FileSetAttrib("+R", ini)
before := FileRead(ini)
ExpectTrue("fixture has no SettingsVersion", !InStr(before, "SettingsVersion"), "settings.ini already holds SettingsVersion")

Np3Start()
Np3Cmd(42035) ; IDM_SET_SAVESETTINGSNOW

ask := WaitDlg("Notepad3", 5)
if !ask {
    Fail("override prompt", "no prompt for the read-only INI")
    Np3Finish()
}
text := DlgGetText(ask, 18083) ; IDC_INFOBOXTEXT
ExpectTrue("override prompt: text", InStr(text, "readonly"), "text: " . text)
ExpectTrue("override prompt: Yes and No buttons", DlgItem(ask, IDYES) && DlgItem(ask, IDNO))
DlgEnd(ask, IDYES)

saved := WaitDlg("Notepad3", 5)
if saved {
    text := DlgGetText(saved, 18083)
    ExpectTrue("saved confirmation", InStr(text, "have been saved"), "text: " . text)
    DlgEnd(saved, IDOK)
} else
    Fail("saved confirmation", "no confirmation after the override")

after := FileRead(ini)
ExpectTrue("settings written", InStr(after, "SettingsVersion="), "settings.ini unchanged")
ExpectTrue("read-only again", InStr(FileGetAttrib(ini), "R"), "attributes: " . FileGetAttrib(ini))
Np3Finish()
