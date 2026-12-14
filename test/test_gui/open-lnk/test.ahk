; Open a .lnk file: the link target loads.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

if !FileExist(RunDir . "\target.lnk") {
    Fail("fixture", "setup.ps1 did not create target.lnk")
    ExitApp(1)
}

; command line
Np3Start('"target.lnk"')
Expect("command line: target text", GetDocText(), "lnk target marker`n")
title := WinGetTitle("ahk_id " . Np3Hwnd)
ExpectTrue("command line: title names the target", InStr(title, "target.txt") && !InStr(title, ".lnk"), "title: " . title)
Np3Close()

; File > Open with the link typed into the file name box
Np3Start()
Np3Cmd(40001) ; IDM_FILE_OPEN
dlg := WaitDlg("", 5)
if dlg {
    ControlSetText(RunDir . "\target.lnk", "Edit1", "ahk_id " . dlg)
    ControlSend("{Enter}", "Edit1", "ahk_id " . dlg)
    if !WinWaitClose("ahk_id " . dlg, , 5)
        Fail("Open dialog: link accepted", "the Open dialog stayed open")
    Sleep(500)
    Expect("Open dialog: target text", GetDocText(), "lnk target marker`n")
    title := WinGetTitle("ahk_id " . Np3Hwnd)
    ExpectTrue("Open dialog: title names the target", InStr(title, "target.txt"), "title: " . title)
} else
    Fail("Open dialog", "File > Open showed no dialog")
Np3Finish()
