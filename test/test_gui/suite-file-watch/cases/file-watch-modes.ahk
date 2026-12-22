; External changes to the open file in each file-watching mode (2 message box, 3 auto-reload, 1 silent
; indicator), several in quick succession: one prompt or reload per change, no stuck state; a change
; pending while the document is switched reports nothing stale.
Case_FileWatchModes() {
    WATCHED := RunDir . "\files\file-watch-modes\watched.txt"
    StartMode(mode) {
        Np3Reset()
        Np3OpenFile("files\file-watch-modes\watched.txt")
        SetWatchMode(mode)
    }
    Change(n := 1) {
        Loop n {
            FileAppend("change " . A_TickCount . "`n", WATCHED)
            Sleep(120)
        }
    }
    ; The file-changed box (IDD_MUI_INFOBOX_FILECHANGED: Reload = IDRETRY 4, Ignore = IDCANCEL, Monitor = IDCONTINUE 11), or 0.
    WaitChangeBox(timeoutSec) {
        dlg := WaitDlg("Notepad3", timeoutSec)
        return (dlg && DlgItem(dlg, 11)) ? dlg : 0
    }
    AnyDialog() => WinExist("ahk_class #32770 ahk_pid " . Np3Pid)
    DocMatchesFile() => GetDocText() == FileRead(WATCHED, "UTF-8")
    WaitDocMatchesFile(timeoutMs) {
        local start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            if DocMatchesFile()
                return true
            Sleep(100)
        }
        return false
    }

    ; --- message box ---
    StartMode(2)
    Change(1)
    box := WaitChangeBox(5)
    if ExpectTrue("message box: prompt on a change", box) {
        DlgEnd(box, 4)
        ExpectTrue("message box: Reload loads the file", WaitDocMatchesFile(3000))
    }
    Change(3)
    prompts := 0
    while (box := WaitChangeBox(3)) {
        prompts += 1
        DlgEnd(box, 4)
        if (prompts > 5)
            break
    }
    ExpectTrue("message box: 1 to 3 prompts for 3 quick changes", prompts >= 1 && prompts <= 3, prompts . " prompts")
    ExpectTrue("message box: document matches the file afterwards", WaitDocMatchesFile(3000))
    Change(1)
    box := WaitChangeBox(5)
    if ExpectTrue("message box: still watching afterwards", box)
        DlgEnd(box, 4)

    ; Change, then switch to a new document at once: no prompt may follow for the closed file.
    Change(1)
    Np3Cmd(40000) ; IDM_FILE_NEW
    stale := false
    start := A_TickCount
    while (A_TickCount - start < 4000) {
        if (box := WaitChangeBox(0.2)) {
            if InStr(WinGetTitle("ahk_id " . Np3Hwnd), "watched.txt")
                DlgEnd(box, 4) ; the change was reported before the switch
            else {
                stale := true
                DlgEnd(box, IDCANCEL)
            }
        }
    }
    for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
        Info("message box: dialog open after the switch", WinGetTitle("ahk_id " . hwnd) . ": " . StrReplace(WinGetText("ahk_id " . hwnd), "`r`n", " | "))
    Info("message box: after File New", "length " . Sci(2006) . ", modified " . Sci(2159) . ", title " . WinGetTitle("ahk_id " . Np3Hwnd))
    ExpectTrue("message box: no stale prompt after switching documents", !stale)
    ExpectTrue("message box: switched to a new document", !InStr(WinGetTitle("ahk_id " . Np3Hwnd), "watched.txt"), WinGetTitle("ahk_id " . Np3Hwnd))

    ; --- auto-reload ---
    StartMode(3)
    Sci(2025, 3) ; SCI_GOTOPOS: far enough from the end, which a reload would follow
    Change(3)
    ExpectTrue("auto-reload: document follows 3 quick changes", WaitDocMatchesFile(5000))
    Sleep(300)
    Expect("auto-reload: caret stays", Sci(2008), 3) ; SCI_GETCURRENTPOS
    ExpectTrue("auto-reload: no dialog", !AnyDialog())
    Change(1)
    ExpectTrue("auto-reload: still reloading afterwards", WaitDocMatchesFile(5000))

    ; --- silent indicator: title shows FileChangedIndicator "[@]", the document stays ---
    StartMode(1)
    before := GetDocText()
    Change(1)
    flagged := false
    start := A_TickCount
    while (A_TickCount - start < 5000 && !flagged) {
        Sleep(100)
        flagged := InStr(WinGetTitle("ahk_id " . Np3Hwnd), "[@]")
    }
    ExpectTrue("silent indicator: title shows the changed indicator", flagged, WinGetTitle("ahk_id " . Np3Hwnd))
    Expect("silent indicator: document unchanged", GetDocText(), before)
    ExpectTrue("silent indicator: no dialog", !AnyDialog())

    ; Only an explicit Save writes the kept buffer: File New asks nothing for an unmodified one.
    Np3Cmd(40000) ; IDM_FILE_NEW
    box := WaitDlg("Notepad3", 3)
    ExpectTrue("silent indicator: File New asks nothing", !box, box ? StrReplace(WinGetText("ahk_id " . box), "`r`n", " | ") : "")
    if box
        DlgEnd(box, IDNO)
}
