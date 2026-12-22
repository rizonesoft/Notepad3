; File watching: external changes, an atomic re-create and the read-only attribute of the open file, the overwrite
; question, the size question and the file lock, as one suite in one Notepad3 instance. Each case loads its documents from files\<case>.
; timeout: 240
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk
#Include %A_ScriptDir%\cases\file-lock.ahk
#Include %A_ScriptDir%\cases\file-size-question.ahk
#Include %A_ScriptDir%\cases\file-watch-modes.ahk
#Include %A_ScriptDir%\cases\file-watch-overwrite.ahk
#Include %A_ScriptDir%\cases\file-watch-readonly.ahk
#Include %A_ScriptDir%\cases\file-watch-recreate.ahk

; Sets the watching mode (0 none .. 4 lock) of the open file with File Change Notification. With "Reset on
; New" checked (ResetFileWatching, the default) it changes only this file's mode: the next load or File New
; returns to FileWatchingMode, so no case restores it. reset sets that check box instead: 0 makes the mode the
; FileWatchingMode, which the case then restores.
SetWatchMode(mode, reset := -1) {
    Np3Cmd(42022) ; IDM_SET_CHANGENOTIFY
    dlg := WaitDlg("File Change Notification")
    if !dlg
        throw Error("File Change Notification dialog did not open")
    if (reset != -1)
        DlgSetCheck(dlg, 18251, reset) ; IDC_CHECK_BOX_A
    else if !DlgIsChecked(dlg, 18251) {
        DlgEnd(dlg, IDCANCEL)
        throw Error("Reset on New is off: the mode would change FileWatchingMode")
    }
    Loop 5
        DlgSetCheck(dlg, 18199 + A_Index, A_Index - 1 = mode) ; IDC_RADIO_BTN_A..E
    if !DlgEnd(dlg)
        throw Error("File Change Notification dialog did not close")
    Sleep(800) ; the watcher starts after the dialog
}

Np3Start()
RunSuite([
    ["file-watch-modes", Case_FileWatchModes],
    ["file-watch-recreate", Case_FileWatchRecreate],
    ["file-watch-readonly", Case_FileWatchReadOnly],
    ["file-watch-overwrite", Case_FileWatchOverwrite],
    ["file-lock", Case_FileLock],
    ["file-size-question", Case_FileSizeQuestion]
])
Np3Finish()
