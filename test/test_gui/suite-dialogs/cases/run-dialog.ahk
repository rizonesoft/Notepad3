; Run dialog: prefilled with the current file; a command with %ENVVAR% runs; Browse opens the file dialog
; with the expanded command's file name; a command of several hundred characters is passed whole.
Case_RunDialog() {
    ; test.ahk sets NP3_GUI_RUNDIR before Notepad3 starts.
    ; ids: IDC_COMMANDLINE 18000, IDC_SEARCHEXE 18001; file dialog file name box 1148

    WaitOtherDlg(known, timeoutMs := 5000) {
        start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
                if (hwnd != known)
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
    OpenRun() {
        Np3Cmd(40014) ; IDM_FILE_RUN
        dlg := WaitDlg("Run")
        if !dlg
            throw Error("Run dialog did not open")
        return dlg
    }
    ; Runs a command through the dialog and returns the marker file's text ("" when it was not written).
    RunCommand(command, tag) {
        dlg := OpenRun()
        DlgSetText(dlg, 18000, command)
        PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
        ExpectTrue(tag . ": dialog closes after the launch", WinWaitClose("ahk_id " . dlg, , 5))
        marker := RunDir . "\files\run-dialog\run_" . tag . ".txt"
        return WaitFile(marker) ? Trim(FileRead(marker), " `r`n") : ""
    }

    Np3OpenFile("files\run-dialog\input.txt")

    dlg := OpenRun()
    prefill := DlgGetText(dlg, 18000)
    ExpectTrue("prefilled with the current file", SubStr(prefill, -10) = "\input.txt" || SubStr(prefill, -11) = "\input.txt`"", "text [" . prefill . "]")

    ; Browse: the file dialog starts with the file name of the expanded command.
    DlgSetText(dlg, 18000, '"%NP3_GUI_RUNDIR%\files\run-dialog\marker.cmd" browse')
    DlgClick(dlg, 18001)
    fd := WaitOtherDlg(dlg)
    if ExpectTrue("Browse opens the file dialog", fd) {
        Sleep(500)
        name := DlgGetText(fd, 1148)
        Expect("Browse: file name of the expanded command", name, "marker.cmd")
        DlgEnd(fd, IDCANCEL, 5)
        Sleep(300)
        Expect("Browse canceled: command unchanged", DlgGetText(dlg, 18000), '"%NP3_GUI_RUNDIR%\files\run-dialog\marker.cmd" browse')
    }
    DlgEnd(dlg, IDCANCEL)

    Expect("command with %ENVVAR% runs", RunCommand('"%NP3_GUI_RUNDIR%\files\run-dialog\marker.cmd" env', "env"), "env")

    long := ""
    Loop 40
        long .= " arg" . Format("{:06}", A_Index)
    Expect("command of " . StrLen(long) + 40 . " characters is read whole", RunCommand('"%NP3_GUI_RUNDIR%\files\run-dialog\marker.cmd" long' . long, "long"), "long" . long)

    Manual("Browse folder", "Browse with a command in another folder: check the file dialog's folder and that a picked file replaces the command, keeping its arguments")
}
