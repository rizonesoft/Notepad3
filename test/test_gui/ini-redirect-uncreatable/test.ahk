; Notepad3.ini next to the exe redirects to np3guitest-redirect.ini, which a folder of that name keeps
; from being created (CreateIniFile in src\Config\Config.cpp fails on CREATE_ALWAYS): one error box at
; start, the redirecting INI's settings apply and it stays load-only, so every save command but "Save
; Settings Now" is disabled, that one repeats the error, and the INI is unchanged after exit.
; The INI sets SaveSettings=1 and SaveRecentFiles=1 so that exiting would write it if it were writable.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

global Redirecting := RunDir . "\Notepad3.ini"
global Shipped := A_ScriptDir . "\Notepad3.ini"
global Target := RunDir . "\np3guitest-redirect.ini"

; Message of an InfoBox (IDC_INFOBOXTEXT), else the dialog title.
BoxText(dlg) {
    try return StrReplace(DlgGetText(dlg, 18083), "`r`n", " ")
    return WinGetTitle("ahk_id " . dlg)
}
CreateFailed(text) => InStr(text, "FAILED TO CREATE INITIAL INI FILE") && InStr(text, "np3guitest-redirect.ini")
Disabled(id) {
    s := MenuState(id)
    return s != -1 && (s & 3)
}

DirCreate(Target)

; FindIniFile runs before the main window exists: Np3Start would wait for the window behind the box.
Run('"' . Np3Exe . '" /n', RunDir, , &pid)
Np3Pids.Push(pid)
Np3Pid := pid
box := WinWait("ahk_class #32770 ahk_pid " . pid, , 10)
if box {
    text := BoxText(box)
    ExpectTrue("start: creation error names the target", CreateFailed(text), "text: " . text)
    DlgEnd(box, IDOK)
} else
    Fail("start: creation error names the target", "no error box")

Np3Hwnd := Np3WaitMain(pid)
if !Np3Hwnd {
    Fail("start: main window", "none after the error box")
    ExitApp(1)
}
Sleep(1000)
again := WinExist("ahk_class #32770 ahk_pid " . pid)
ExpectTrue("start: error box shown once", !again, again ? "second box: " . BoxText(again) : "")
if again
    DlgEnd(again, IDOK)

Expect("redirecting INI settings apply: long-line limit", Sci(2360), 73) ; SCI_GETEDGECOLUMN

; UpdateSaveSettingsCmds (src\Notepad3.cpp): the load-only INI fails CanAccessPath(GENERIC_WRITE)
RefreshMenus()
ExpectTrue("menu: Save Settings Now enabled", !Disabled(42035) && MenuState(42035) != -1, "state " . MenuState(42035)) ; IDM_SET_SAVESETTINGSNOW
; IDM_SET_SAVESETTINGS, IDM_SET_REUSEWINDOW, IDM_SET_SINGLEFILEINSTANCE, IDM_VIEW_STICKYWINPOS, CMD_SAVEASDEFWINPOS,
; IDM_SET_NOSAVERECENT, IDM_SET_NOPRESERVECARET, IDM_SET_NOSAVEFINDREPL, IDM_SET_AUTOLOAD_MRU_FILE
saveCmds := Map(42034, "Save Settings On Exit", 42016, "Reuse Window", 42021, "Only One Instance per File",
    41021, "Sticky Window Position", 20057, "Save as Default Position", 42031, "Remember Recent Files",
    42039, "Preserve Caret Position", 42032, "Remember Search Pattern", 42033, "Autoload Recent File")
for id, name in saveCmds
    ExpectTrue("menu: " . name . " disabled", Disabled(id), "state " . MenuState(id))

; CmdSaveSettingsNow (src\Config\Config.cpp): CreateIniFile's error box, then "Error creating configuration file"
Np3Cmd(42035) ; IDM_SET_SAVESETTINGSNOW
box := WaitDlg("", 5)
if box {
    text := BoxText(box)
    ExpectTrue("Save Settings Now: creation error names the target", CreateFailed(text), "text: " . text)
    DlgEnd(box, IDOK)
    box := WaitDlg("", 5)
    if box {
        text := BoxText(box)
        ExpectTrue("Save Settings Now: configuration file error", InStr(text, "Error creating configuration file"), "text: " . text)
        DlgEnd(box, IDOK)
    } else
        Fail("Save Settings Now: configuration file error", "no second box")
} else
    Fail("Save Settings Now: creation error names the target", "no box")
ExpectFile("Save Settings Now: redirecting INI unchanged", Redirecting, Shipped)
ExpectTrue("Save Settings Now: target stays a folder", InStr(FileExist(Target), "D"), "attributes: " . FileExist(Target))

Np3Close()
ExpectFile("exit: redirecting INI unchanged", Redirecting, Shipped)
Np3Finish()
