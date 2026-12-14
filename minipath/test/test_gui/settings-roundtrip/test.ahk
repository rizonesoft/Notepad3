; Settings round trip: Options sets a Quick View program with parameters and the favorites folder; Quick
; View runs it with them; Save Settings writes Quikview.exe and QuikviewParams apart, and the favorites
; and Open With folders application-relative where PathLib stores them so; after a restart the values
; are back; clearing the parameters deletes only QuikviewParams.
#Include %A_ScriptDir%\..\lib\MpGui.ahk

global Ini := RunDir . "\settings.ini"
global Viewer := RunDir . "\qv dir\viewer.cmd"
global Launched := RunDir . "\launched.txt"
global Sample := RunDir . "\docs\sample.txt"

; Runs Quick View on docs\sample.txt; returns the arguments viewer.cmd received.
QuickView() {
    if FileExist(Launched)
        FileDelete(Launched)
    if !ListSelect("sample.txt")
        return "<sample.txt not listed>"
    MpCmd(IDM_FILE_QUICKVIEW)
    return WaitFileText(Launched)
}

; Sets the Quick View text in Options and closes it with OK; false when Options did not open.
SetQuickView(text, favorites := "") {
    opts := OpenOptionsPrograms()
    if !opts
        return false
    DlgSetText(opts[2], 100, text) ; IDC_QUICKVIEW
    if (favorites != "")
        DlgSetText(opts[2], 102, favorites) ; IDC_FAVORITES
    return CloseOptions(opts[1])
}

IniValue(key) => IniRead(Ini, "Settings", key, "<none>")

MpStart('"' . RunDir . '\docs"')
if !ExpectTrue("options - Quick View and favorites set", SetQuickView('"' . Viewer . '" -x', RunDir . "\fav2"), "Options did not open or close")
    MpFinish()
Expect("Quick View runs the program with its parameters", QuickView(), "-x " . Quoted(Sample))
ExpectTrue("save settings - confirmed", InStr(MpSaveSettings(), "have been saved"), "no confirmation")
Expect("save settings - QuikviewParams", IniValue("QuikviewParams"), "-x")
if StoresAppRelative() {
    Expect("save settings - Quikview.exe application-relative", IniValue("Quikview.exe"), "qv dir\viewer.cmd")
    Expect("save settings - Favorites application-relative", IniValue("Favorites"), "fav2\")
    Expect("save settings - OpenWithDir application-relative", IniValue("OpenWithDir"), "owdir\")
} else {
    Warn("save settings - stored form", "MiniPath runs on the Program Files drive or in a shell folder; absolute forms not checked")
    Info("stored values", IniValue("Quikview.exe") . " | " . IniValue("Favorites") . " | " . IniValue("OpenWithDir"))
}
MpClose()

MpStart('"' . RunDir . '\docs"')
opts := OpenOptionsPrograms()
if ExpectTrue("restart - options open", opts, "no Options dialog") {
    Expect("restart - Quick View with parameters", DlgGetText(opts[2], 100), '"' . Viewer . '" -x')
    ExpectPath("restart - favorites folder", DlgGetText(opts[2], 102), RunDir . "\fav2")
    CloseOptions(opts[1], false)
}
Expect("restart - Quick View runs with its parameters", QuickView(), "-x " . Quoted(Sample))
MpCmd(IDM_VIEW_FAVORITES)
ExpectPath("restart - Favorites opens the favorites folder", WaitDir(RunDir . "\fav2"), RunDir . "\fav2")

; Without parameters the program stays and only QuikviewParams goes.
MpCmd(IDT_HISTORY_BACK)
WaitDir(RunDir . "\docs")
SetQuickView('"' . Viewer . '"')
MpSaveSettings()
Expect("no parameters - QuikviewParams deleted", IniValue("QuikviewParams"), "<none>")
ExpectTrue("no parameters - Quikview.exe kept", IniValue("Quikview.exe") != "<none>", "key missing")
Expect("no parameters - Quick View runs the program", QuickView(), Quoted(Sample))
MpClose()
MpStart('"' . RunDir . '\docs"')
Expect("no parameters - restart keeps the program", QuickView(), Quoted(Sample))
Manual("browse buttons", "Options > Programs: the two browse buttons fill Quick View (keeping its parameters) and the favorites folder")
MpFinish()
