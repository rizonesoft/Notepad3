; File watching: external changes and an atomic re-create of the open file in each watching mode, as one
; suite in one Notepad3 instance. Each case loads its documents from files\<case>.
; timeout: 180
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk
#Include %A_ScriptDir%\cases\file-watch-modes.ahk
#Include %A_ScriptDir%\cases\file-watch-recreate.ahk

; Sets the watching mode (0 none .. 4 lock) of the open file with File Change Notification. With "Reset on
; New" checked (ResetFileWatching, the default) it changes only this file's mode: the next load or File New
; returns to FileWatchingMode, so no case restores it.
SetWatchMode(mode) {
    Np3Cmd(42022) ; IDM_SET_CHANGENOTIFY
    dlg := WaitDlg("File Change Notification")
    if !dlg
        throw Error("File Change Notification dialog did not open")
    if !DlgIsChecked(dlg, 18251) { ; IDC_CHECK_BOX_A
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
    ["file-watch-recreate", Case_FileWatchRecreate]
])
Np3Finish()
