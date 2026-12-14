; Navigation and file operations: open a folder, up, back and forward; Go To with the same folder in
; another case adds no history entry; File Filter and Show All; Rename selects the renamed item; New
; Directory creates the folder; Copy to a destination typed in two cases keeps one Copy/Move history entry.
#Include %A_ScriptDir%\..\lib\MpGui.ahk

global Tree := RunDir . "\tree"
global Sub := Tree . "\sub"

; Opens the Go To dialog and goes to path.
GoToFolder(path) {
    MpCmd(IDM_FILE_GOTO)
    dlg := WaitDlg("Goto", 3)
    if !dlg
        return false
    DlgSetText(dlg, 100, path) ; IDC_GOTO
    return DlgEnd(dlg, IDOK)
}

; Runs a dialog command on the selected item: sets the edit control id to text and confirms.
ItemDialog(cmd, title, id, text) {
    MpCmd(cmd)
    dlg := WaitDlg(title, 3)
    if !dlg
        return false
    DlgSetText(dlg, id, text)
    SendMessage(0x00B9, 1, 0, DlgItem(dlg, id)) ; EM_SETMODIFY: Rename acts on a changed name only
    return DlgEnd(dlg, IDOK)
}

; Copies the named item to destination with the Copy/Move dialog.
CopyTo(name, destination) {
    if !ListSelect(name)
        return false
    MpCmd(IDM_FILE_COPYMOVE)
    dlg := WaitDlg("Copy/Move", 3)
    if !dlg
        return false
    DlgSetText(dlg, 101, destination) ; IDC_DESTINATION
    DlgSetCheck(dlg, 103, true)  ; IDC_FUNCCOPY
    DlgSetCheck(dlg, 104, false) ; IDC_FUNCMOVE
    return DlgEnd(dlg, IDOK)
}

; Waits until the selected item is name; returns the selected display name.
WaitSelected(name, timeoutMs := 3000) {
    start := A_TickCount
    while (A_TickCount - start < timeoutMs) {
        if NameMatches(ListSelectedName(), name)
            break
        Sleep(100)
    }
    return ListSelectedName()
}

MpStart('"' . Tree . '"')
ExpectPath("start folder", MpCurrentDir(), Tree)
ListSelect("sub")
MpCmd(IDM_FILE_OPEN)
ExpectPath("open a folder", WaitDir(Sub), Sub)
MpCmd(IDT_UPDIR)
ExpectPath("up", WaitDir(Tree), Tree)
MpCmd(IDT_HISTORY_BACK)
ExpectPath("back", WaitDir(Sub), Sub)
MpCmd(IDT_HISTORY_FORWARD)
ExpectPath("forward", WaitDir(Tree), Tree)
MpClose()

; History: tree, sub; the same folder in upper case is no new entry, so Back returns to tree.
MpStart('"' . Tree . '"')
GoToFolder(Sub)
ExpectPath("go to - folder", WaitDir(Sub), Sub)
GoToFolder(StrUpper(Sub))
ExpectPath("go to - same folder in another case", WaitDir(Sub), Sub)
MpCmd(IDT_HISTORY_BACK)
ExpectPath("go to - back returns to the start folder", WaitDir(Tree), Tree)
MpCmd(IDT_HISTORY_FORWARD)
WaitDir(Sub)

MpCmd(IDM_VIEW_FILTER)
dlg := WaitDlg("File Filter", 3)
if ExpectTrue("filter dialog opens", dlg, "not displayed") {
    DlgSetText(dlg, 100, "*.txt") ; IDC_FILTER
    DlgSetCheck(dlg, 102, false)  ; IDC_NEGFILTER
    DlgEnd(dlg, IDOK)
    MpWaitIdle()
    Expect("filter *.txt - items", ListCount(), 2)
    MpCmd(IDM_VIEW_FILTERALL)
    MpWaitIdle()
    Expect("show all - items", ListCount(), 3)
}

ListSelect("a.txt")
ItemDialog(IDM_FILE_RENAME, "Rename", 101, "renamed.txt") ; IDC_NEWNAME
ExpectTrue("rename - renamed item selected", NameMatches(WaitSelected("renamed.txt"), "renamed.txt"), ListSelectedName())
ExpectTrue("rename - file renamed", FileExist(Sub . "\renamed.txt") && !FileExist(Sub . "\a.txt"))

ItemDialog(IDM_FILE_NEWDIR, "New Directory", 100, "made") ; IDC_NEWDIR
MpWaitIdle()
ExpectTrue("new directory - created", DirExist(Sub . "\made"))

dest := RunDir . "\dest"
CopyTo("b.txt", dest)
ExpectTrue("copy - b.txt copied", WaitFileText(dest . "\b.txt") != "")
CopyTo("c.log", StrUpper(dest))
ExpectTrue("copy - c.log copied to the destination in upper case", WaitFileText(dest . "\c.log") != "")
ExpectPath("copy - destination history entry", IniRead(RunDir . "\settings.ini", "Copy/Move MRU", "01", ""), StrUpper(dest))
Expect("copy - one destination history entry", IniRead(RunDir . "\settings.ini", "Copy/Move MRU", "02", "<none>"), "<none>")
Manual("delete and move", "Delete (recycle bin and confirmation) and Move: the item leaves the list")
MpFinish()
