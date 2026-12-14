; INI discovery (FindIniFile, CheckIniFile, CheckIniFileRedirect, TestIniFile in minipath\src\Config.cpp):
; /f with a path relative to the working directory (/fx: to the executable), an absolute path and a directory; without /f, minipath.ini
; next to the executable and its [minipath] redirect, also to a missing file, which MiniPath creates;
; without any INI, Save Settings creates minipath.ini next to the executable.
; Each test INI starts in its own folder (StartupDirectory=2, Favorites), which shows which INI loaded.
; Nothing outside the run dir is changed.
#Include %A_ScriptDir%\..\lib\MpGui.ahk

global ExeIni := RunDir . "\minipath.ini"

; Starts MiniPath, dismissing a missing-language warning (no INI: the language follows Windows).
StartTolerant(args, ini) {
    MpStart(args, ini, false)
    if (box := WaitDlg("not available", 2)) {
        Info("language", WinGetTitle("ahk_id " . box))
        BoxEnd(box)
    }
    MpAttach()
}

ExpectStartDir(check, folder) {
    ExpectPath(check, MpCurrentDir(), RunDir . "\dirs\" . folder)
    MpClose()
}

if FileExist(ExeIni)
    FileDelete(ExeIni) ; run dir only

MpStart(, "custom.ini", , RunDir . "\sub")
ExpectStartDir("/f relative to the working directory", "rel")

MpStart('/fx "sub\custom.ini"', "", , RunDir . "\dirs")
ExpectStartDir("/fx relative to the executable", "rel")

MpStart(, RunDir . "\abs.ini")
ExpectStartDir("/f absolute path", "abs")

MpStart(, RunDir . "\inidir\")
ExpectStartDir("/f directory - its minipath.ini", "dir")

FileCopy(RunDir . "\redirect-source.ini", ExeIni)
MpStart(, "")
ExpectStartDir("no /f - minipath.ini next to the executable redirects", "redirect")

FileCopy(RunDir . "\redirect-missing.ini", ExeIni, true)
StartTolerant('"' . RunDir . '\docs"', "")
ExpectTrue("redirect to a missing file - the file is created", FileExist(RunDir . "\redir\created.ini"))
MpClose()
FileDelete(ExeIni)

appDataIni := EnvGet("APPDATA") . "\Rizonesoft\Notepad3\minipath.ini"
profileIni := EnvGet("USERPROFILE") . "\minipath.ini"
if FileExist(appDataIni) || FileExist(profileIni) {
    Warn("no INI", (FileExist(appDataIni) ? appDataIni : profileIni) . " exists and would be found; case skipped")
} else {
    StartTolerant('"' . RunDir . '\docs"', "")
    ExpectTrue("no INI - Save Settings confirms", MpSaveSettings() != "", "no message after Save Settings")
    ExpectTrue("no INI - minipath.ini created next to the executable", FileExist(ExeIni))
    ExpectTrue("no INI - nothing created in APPDATA", !FileExist(appDataIni), appDataIni . " exists")
    MpClose()
}
MpFinish()
