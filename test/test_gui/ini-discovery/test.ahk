; INI discovery without /f: Notepad3.ini next to the executable, else %APPDATA%\Rizonesoft\Notepad3\Notepad3.ini,
; else none; with none, Save Settings creates Notepad3.ini next to the executable.
; An existing %APPDATA% INI is renamed aside for the test and restored on every exit path.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

global AppDir := EnvGet("APPDATA") . "\Rizonesoft\Notepad3"
global AppIni := AppDir . "\Notepad3.ini"
global Backup := AppIni . ".np3guitest-backup"
global ExeIni := RunDir . "\Notepad3.ini"
global ProfileIni := EnvGet("USERPROFILE") . "\Notepad3.ini"
global Marker := "np3guitest-ini-discovery"
global BackedUp := false
global CreatedDirs := []

; Test INIs carry the marker section; only such files are ever deleted outside the run dir.
TestIni(limit) {
    return "[Notepad3]`r`n[Settings]`r`nSaveSettings=0`r`nSaveRecentFiles=0`r`nMarkLongLines=1`r`nLongLinesLimit=" . limit
        . "`r`n[Settings2]`r`nPreferredLanguageLocaleName=en-US`r`nSingleFileInstance=0`r`n[GuiTestMarker]`r`nMarker=" . Marker . "`r`n"
}
IsTestIni(path) => FileExist(path) && InStr(FileRead(path), Marker)

RemoveTestAppIni() {
    if !FileExist(AppIni)
        return true
    if IsTestIni(AppIni) {
        FileDelete(AppIni)
        return true
    }
    return false
}

RestoreAppIni(*) {
    global BackedUp
    for pid in Np3Pids ; Notepad3 writes its INI on exit: stop it before touching the files
        if ProcessExist(pid)
            ProcessClose(pid)
    if !RemoveTestAppIni()
        Out("FAIL", "restore", AppIni . " is not the test INI; left in place, your INI stays at " . Backup)
    else if BackedUp {
        FileMove(Backup, AppIni)
        BackedUp := false
        Out("INFO", "restore", "your INI is back at " . AppIni)
    }
    Loop CreatedDirs.Length {
        dir := CreatedDirs[CreatedDirs.Length - A_Index + 1]
        try DirDelete(dir) ; only when empty
    }
    return 0
}
OnExit(RestoreAppIni)

EdgeColumn() => Sci(2360) ; SCI_GETEDGECOLUMN

; Language folder whose IDS_MUI_SAVEDSETTINGS (14013) occurs in text, or "".
SavedSettingsText(text) {
    Loop Files, RunDir . "\lng\*", "D" {
        h := DllCall("LoadLibraryExW", "Str", A_LoopFileFullPath . "\np3lng.dll.mui", "Ptr", 0, "UInt", 0x22, "Ptr") ; AS_DATAFILE | AS_IMAGE_RESOURCE
        if !h
            continue
        buf := Buffer(1024, 0)
        n := DllCall("LoadStringW", "Ptr", h, "UInt", 14013, "Ptr", buf, "Int", 512)
        DllCall("FreeLibrary", "Ptr", h)
        if (n > 0 && InStr(text, StrGet(buf, n, "UTF-16")))
            return A_LoopFileName
    }
    return ""
}

; --- recover from an aborted run, then set the user's INI aside ---------------------------------
if FileExist(Backup) {
    if FileExist(AppIni) && !IsTestIni(AppIni) {
        Fail("backup", Backup . " and " . AppIni . " both exist; resolve by hand")
        ExitApp(1)
    }
    RemoveTestAppIni()
    FileMove(Backup, AppIni)
    Warn("backup", "restored " . AppIni . " left aside by an aborted run")
}
if FileExist(AppIni) {
    FileMove(AppIni, Backup)
    BackedUp := true
    Info("backup", "your INI is renamed to " . Backup . " until the test ends")
}
if !DirExist(AppDir) {
    parent := EnvGet("APPDATA") . "\Rizonesoft"
    if !DirExist(parent)
        CreatedDirs.Push(parent)
    CreatedDirs.Push(AppDir)
    DirCreate(AppDir)
}
if FileExist(ExeIni)
    FileDelete(ExeIni) ; run dir only

; --- %APPDATA% INI is found when none is next to the executable ----------------------------------
WriteText(AppIni, TestIni(72), "UTF-8-RAW")
Np3Start(, "")
Expect("APPDATA INI loads", EdgeColumn(), 72)
Np3Close()

; --- the INI next to the executable wins over the %APPDATA% one ---------------------------------
WriteText(ExeIni, TestIni(71), "UTF-8-RAW")
Np3Start(, "")
Expect("INI next to the executable wins", EdgeColumn(), 71)
Np3Close()
FileDelete(ExeIni)
if !RemoveTestAppIni() {
    Fail("cleanup", AppIni . " changed to a file without the test marker")
    ExitApp(1)
}

; --- no INI: defaults; Save Settings creates Notepad3.ini next to the executable -----------------
if FileExist(ProfileIni) {
    Warn("no INI", ProfileIni . " exists and would be found; case skipped")
} else {
    Np3Start(, "")
    Expect("no INI: default long-line limit", EdgeColumn(), 80)
    Np3Cmd(42035) ; IDM_SET_SAVESETTINGSNOW
    dlg := WaitDlg("Notepad3", 5)
    if dlg {
        ; without an INI the UI language follows Windows: match the message in any shipped language
        text := DlgGetText(dlg, 18083) ; IDC_INFOBOXTEXT
        ExpectTrue("no INI: save confirmed", SavedSettingsText(text) != "", "text: " . text)
        DlgEnd(dlg, IDOK)
    } else
        Fail("no INI: save confirmed", "no message after Save Settings")
    ExpectTrue("no INI: Notepad3.ini created next to the executable", FileExist(ExeIni))
    ExpectTrue("no INI: nothing created in APPDATA", !FileExist(AppIni), AppIni . " exists")
    Np3Close()
}
Np3Finish()
