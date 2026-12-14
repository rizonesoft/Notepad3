; A file in a folder path beyond MAX_PATH, and a file given by its 8.3 short name: both load, the title
; shows the long file name (PathNameFormat=0) and Copy Path Name gives the long path.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

WaitTitle(part) {
    start := A_TickCount
    while (A_TickCount - start < 3000) {
        title := WinGetTitle("ahk_id " . Np3Hwnd)
        if InStr(title, part)
            return title
        Sleep(100)
    }
    return WinGetTitle("ahk_id " . Np3Hwnd)
}
CopiedPath() {
    A_Clipboard := ""
    Np3CmdSync(20042) ; CMD_COPYPATHNAME
    ClipWait(2)
    path := A_Clipboard
    Info("copied path", path)
    return SubStr(path, 1, 4) = "\\?\" ? SubStr(path, 5) : path
}

longPath := FileRead("long-path.txt", "UTF-8")
Info("long path length", StrLen(longPath))
Np3Start('"' . longPath . '"')
Expect("long path: text loaded", GetDocText(), "long path file`r`n")
ExpectTrue("long path: title shows file name", InStr(WaitTitle("long_target.txt"), "long_target.txt"), "title: " . WinGetTitle("ahk_id " . Np3Hwnd))
p := CopiedPath()
ExpectTrue("long path: current file", p = longPath, "got " . p)
Np3Close()

longName := RunDir . "\LongerFileName_Short.txt"
shortBuf := Buffer(2048 * 2)
DllCall("GetShortPathNameW", "WStr", longName, "Ptr", shortBuf, "UInt", 2048)
shortName := StrGet(shortBuf)
if (shortName = "" || shortName = longName || !InStr(shortName, "~")) {
    Warn("8.3 name", "volume creates no 8.3 names (" . shortName . "); short-name check skipped")
} else {
    Info("short name", shortName)
    Np3Start('"' . shortName . '"')
    Expect("8.3 name: text loaded", GetDocText(), "short name file`r`n")
    ExpectTrue("8.3 name: title shows long name", InStr(WaitTitle("LongerFileName_Short.txt"), "LongerFileName_Short.txt"), "title: " . WinGetTitle("ahk_id " . Np3Hwnd))
    p := CopiedPath()
    ExpectTrue("8.3 name: current file is the long path", p = longName, "got " . p)
}
Np3Finish()
