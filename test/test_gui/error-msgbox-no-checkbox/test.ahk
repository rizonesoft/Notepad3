; An error message (saving a file another process holds without sharing) shows no "do not show again"
; check box; a suppressible message ("No match found") shows it, as a control.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

CheckBoxVisible(box) {
    chk := DlgItem(box, 18084) ; IDC_INFOBOXCHECK
    return chk && DllCall("IsWindowVisible", "Ptr", chk)
}
; Answers No where offered, cancels anything that is not an InfoBox (a Save As dialog), else OK.
Dismiss(box) => DlgEnd(box, !DlgItem(box, 18083) ? IDCANCEL : (DlgItem(box, IDNO) ? IDNO : IDOK))
; Screen rectangle [left, top, right, bottom] of a dialog control.
CtlRect(box, id) {
    rc := Buffer(16)
    DllCall("GetWindowRect", "Ptr", DlgItem(box, id), "Ptr", rc)
    return [NumGet(rc, 0, "Int"), NumGet(rc, 4, "Int"), NumGet(rc, 8, "Int"), NumGet(rc, 12, "Int")]
}
; Pixels between the message text (IDC_INFOBOXTEXT) and the topmost visible button.
TextToButtonGap(box) {
    top := 0x7FFFFFFF
    for id in [IDOK, IDCANCEL, 3, 4, 5, IDYES, IDNO, 10, 11]
        if (DlgItem(box, id) && DllCall("IsWindowVisible", "Ptr", DlgItem(box, id)))
            top := Min(top, CtlRect(box, id)[2])
    return top - CtlRect(box, 18083)[4]
}
BoxText(box) =>DlgItem(box, 18083) ? DlgGetText(box, 18083) : WinGetText("ahk_id " . box) ; IDC_INFOBOXTEXT

Np3Start('"locked.txt"')
lock := FileOpen(RunDir . "\locked.txt", "rw -rwd") ; no sharing: Notepad3's write or replace fails
Sci(2025, Sci(2006)) ; SCI_GOTOPOS end
SciRemote(2001, 1, HexBytes("78")) ; SCI_ADDTEXT "x": the document needs saving
Sleep(300)
Np3Cmd(40006) ; IDM_FILE_SAVE
box := WaitDlg("", 5)
if !box {
    Fail("save error box", "no message box after a failed save")
} else {
    text := BoxText(box)
    Info("save error box text", StrReplace(text, "`r`n", " | "))
    errorGap := DlgItem(box, 18083) ? TextToButtonGap(box) : ""
    ExpectTrue("save error box: no check box", !CheckBoxVisible(box), "the check box is visible")
    ; An access-denied failure asks to relaunch elevated: answer No, never Yes.
    Dismiss(box)
    second := WaitDlg("", 2)
    if second {
        Info("second box text", StrReplace(BoxText(second), "`r`n", " | "))
        ExpectTrue("second box: no check box", !CheckBoxVisible(second), "the check box is visible")
        Dismiss(second)
    }
}
lock.Close()

; Control: "No match found" is suppressible and shows the check box.
Np3Cmd(40375) ; IDM_EDIT_FIND
dlg := WaitDlg("Find Text", 3)
for id in [18004, 18005, 18006, 18009, 18011, 18012, 18013, 18014, 18015]
    DlgSetCheck(dlg, id, false)
DlgSetText(dlg, 18002, "zzz_no_such_text")
PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
box := 0
start := A_TickCount
while (!box && A_TickCount - start < 3000) {
    for hwnd in WinGetList("ahk_class #32770 ahk_pid " . Np3Pid)
        if (hwnd != dlg)
            box := hwnd
    Sleep(50)
}
if !box {
    Fail("not-found box", "no message box for a search without match")
} else {
    ExpectTrue("not-found box: check box shown", CheckBoxVisible(box), "the check box is hidden")
    DlgEnd(box, IDOK)
}
DlgEnd(dlg, IDCANCEL)

; Only the Yes/No/Cancel template (IDD_MUI_INFOBOX4) puts the check box between text and buttons; the others
; keep it in the button row. "Save changes?" hides it, and its band must be collapsed: its text-to-button
; gap matches that of the OK error box, which has no band.
SciRemote(2001, 1, HexBytes("78")) ; SCI_ADDTEXT "x": the document needs saving
Np3Cmd(40000) ; IDM_FILE_NEW
ask := WaitDlg("", 5)
if !ask {
    Fail("save prompt", "no prompt for a modified document")
} else {
    ExpectTrue("save prompt: no check box", !CheckBoxVisible(ask), "the check box is visible")
    if (IsSet(errorGap) && errorGap != "") {
        askGap := TextToButtonGap(ask)
        ExpectTrue("box layout - no gap where the check box would be", askGap <= errorGap + 4
            , "text-to-button gap " . askGap . " px in the save prompt, " . errorGap . " px in the OK error box")
    } else {
        Fail("box layout - no gap where the check box would be", "the save error box was not an InfoBox")
    }
    DlgEnd(ask, IDCANCEL)
}

Np3Finish()
