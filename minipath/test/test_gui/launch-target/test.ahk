; Opening files (IDM_FILE_OPEN, LaunchTarget in minipath\src\minipath.cpp) with a target application
; that runs each time: a file, a name with a blank (quoted) and a .lnk (its target) reach the program
; with its parameters; the Target Application dialog sets another program and writes the INI. In
; launch mode (no target application) a .lnk runs its target itself.
; recorder.cmd and "tools\other recorder.cmd" write their arguments to launched.txt.
#Include %A_ScriptDir%\..\lib\MpGui.ahk

global Docs := RunDir . "\docs"
global Launched := RunDir . "\launched.txt"

; Opens the named item of docs; returns what the launched program recorded in file, or "".
OpenItem(name, file := Launched) {
    if FileExist(file)
        FileDelete(file)
    if !ListSelect(name)
        return "<" . name . " not listed>"
    MpCmd(IDM_FILE_OPEN)
    return WaitFileText(file)
}

MpStart('"' . Docs . '"')
Expect("target - plain file", OpenItem("plain.txt"), "/p " . Quoted(Docs . "\plain.txt"))
Expect("target - name with a blank is quoted", OpenItem("with blank.txt"), '/p "' . Docs . '\with blank.txt"')
Expect("target - .lnk passes its target", OpenItem("link.lnk"), "/p " . Quoted(Docs . "\target.txt"))

; The Target Application dialog: another program with its own parameters, run each time.
other := RunDir . "\tools\other recorder.cmd"
MpCmd(IDM_VIEW_FINDTARGET)
dlg := WaitDlg("Target Application", 3)
if ExpectTrue("target dialog opens", dlg, "not displayed") {
    DlgSetCheck(dlg, 100, false) ; IDC_LAUNCH
    DlgSetCheck(dlg, 101, true)  ; IDC_TARGET
    DlgSetCheck(dlg, 104, true)  ; IDC_ALWAYSRUN
    DlgSetCheck(dlg, 105, false) ; IDC_SENDDROPMSG
    DlgSetCheck(dlg, 106, false) ; IDC_USEDDE
    DlgSetText(dlg, 102, '"' . other . '" /q') ; IDC_TARGETPATH
    ExpectTrue("target dialog closes", DlgEnd(dlg, IDOK), "still open after OK")
    section := "Target Application"
    Expect("target dialog - path written", IniRead(RunDir . "\settings.ini", section, "TargetApplicationPath", ""), other)
    Expect("target dialog - parameters written", IniRead(RunDir . "\settings.ini", section, "TargetApplicationParams", ""), "/q")
    Expect("target dialog - mode written", IniRead(RunDir . "\settings.ini", section, "TargetApplicationMode", ""), "0")
    Expect("target dialog - the new program opens the file", OpenItem("plain.txt"), "other /q " . Quoted(Docs . "\plain.txt"))
}
MpClose()

MpStart('"' . Docs . '"', "settings_launch.ini")
Expect("launch mode - .lnk runs its target", OpenItem("direct.lnk", RunDir . "\launched-direct.txt"), "direct")
Manual("browse and find window", "Target Application: Browse picks a program (quoted, application-relative where possible); Find Window takes a window class")
MpFinish()
