; Web actions 1 to 3 with %NP3_GUI_DIR% in the template launch the expanded target with the selection.
; Templates %NP3_GUI_DIR%\webN_${SEL}.cmd (1, 2) and %NP3_GUI_DIR%\web3_%s.cmd (3, printf-formatted);
; the marker script writes webN.hit with its own name.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

EnvSet("NP3_GUI_DIR", RunDir)
Np3Start('"input.txt"')

WaitHit(file) {
    start := A_TickCount
    while (!FileExist(file) && A_TickCount - start < 8000)
        Sleep(100)
    Sleep(200)
    return FileExist(file) ? Trim(FileRead(file), " `r`n") : ""
}

Sci(2160, 0, 5) ; SCI_SETSEL "alpha"
Np3Cmd(20025)   ; CMD_WEBACTION1
Expect("web action 1 runs the expanded template", WaitHit("web1.hit"), "web1_alpha.cmd")

Sci(2160, 6, 10) ; "beta"
Np3Cmd(20026)    ; CMD_WEBACTION2
Expect("web action 2 runs the expanded template", WaitHit("web2.hit"), "web2_beta.cmd")

Sci(2160, 11, 16) ; "gamma"
Np3Cmd(20071)     ; CMD_WEBACTION3
Expect("web action 3 runs the expanded percent template", WaitHit("web3.hit"), "web3_gamma.cmd")

dlg := WaitDlg("", 1)
ExpectTrue("no error box", !dlg, dlg ? "dialog open: " . WinGetTitle("ahk_id " . dlg) : "")
Np3Finish()
