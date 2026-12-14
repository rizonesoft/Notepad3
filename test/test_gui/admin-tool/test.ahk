; Administration tool ([Settings2] AdministrationTool.exe=): a name on PATH starts it from there; a name
; only in the program directory starts it from the program directory; neither asks to visit the website.
; A name that exists nowhere offers the website.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

EnvSet("PATH", RunDir . "\pathdir;" . EnvGet("PATH"))

WaitInfoBox(timeoutMs := 5000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
            if DlgItem(hwnd, 18083)
                return hwnd
        Sleep(50)
    }
    return 0
}
WaitFile(path, timeoutMs := 5000) {
    start := A_TickCount
    while (!FileExist(path) && A_TickCount - start < timeoutMs)
        Sleep(100)
    Sleep(200)
    return FileExist(path)
}
; Runs Help > Administration tool; a box offering the website is canceled.
RunAdminTool(check, marker, expectedScript) {
    Np3Cmd(43003) ; IDM_HELP_ADMINEXE
    if ExpectTrue(check . ": tool started", WaitFile(marker), "no marker " . marker)
        Expect(check . ": started script", Trim(FileRead(marker), " `r`n"), expectedScript)
    ib := WaitInfoBox(1500)
    if !ExpectTrue(check . ": no website box", !ib, "box [" . (ib ? DlgGetText(ib, 18083) : "") . "]")
        DlgEnd(ib, IDCANCEL)
}

Np3Start('"input.txt"')
RunAdminTool("name on PATH", RunDir . "\admin_onpath.txt", RunDir . "\pathdir\np3_admin_onpath.cmd")
Np3Close()

Np3Start('"input.txt"', "settings_appdir.ini")
RunAdminTool("name in the program directory", RunDir . "\admin_appdir.txt", RunDir . "\np3_admin_appdir.cmd")
Np3Close()

; SearchPath also searches the program directory, so only a missing tool reaches the explicit fallback.
Np3Start('"input.txt"', "settings_missing.ini")
Np3Cmd(43003) ; IDM_HELP_ADMINEXE
ib := WaitInfoBox()
if ExpectTrue("missing tool: website box", ib, "no box") {
    text := DlgGetText(ib, 18083)
    ExpectTrue("missing tool: box text", InStr(text, "No administration executable found"), "text [" . text . "]")
    DlgEnd(ib, IDCANCEL)
}
Np3Finish()
