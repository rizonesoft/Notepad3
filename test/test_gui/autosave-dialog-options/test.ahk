; Auto-Save & Backup Settings, opened by its command (no language has the menu entry): "Backup on Auto-Save"
; without "Side-by-Side Backup" shows again after OK, is saved as AutoSaveOptions=24 (SaveSettings=1) and kept after a restart.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; IDM_SET_AUTOSAVE_BACKUP 42009
OpenDlg() {
    Np3Cmd(42009)
    dlg := WaitDlg("Auto-Save")
    if !dlg
        throw Error("Auto-Save & Backup Settings dialog did not open")
    return dlg
}
; Check boxes as "0"/"1": IDC_AUTOSAVE_ENABLE 18127, IDC_AUTOSAVE_SUSPEND 18129, IDC_AUTOSAVE_SHUTDOWN 18130,
; IDC_AS_BACKUP_ENABLE 18131, IDC_AS_BACKUP_AUTOSAVE 18132, IDC_AS_BACKUP_SIDEBYSIDE 18133
States(dlg) {
    s := ""
    for id in [18127, 18129, 18130, 18131, 18132, 18133]
        s .= DlgIsChecked(dlg, id) ? 1 : 0
    return s
}

Np3Start()
RefreshMenus()
Info("menu entry state", MenuState(42009))

dlg := OpenDlg()
Expect("defaults: no option checked", States(dlg), "000000")
Expect("defaults: interval 60 s", DlgGetText(dlg, 18128), "60") ; IDC_AUTOSAVE_INTERVAL
DlgSetCheck(dlg, 18131, true)
DlgSetCheck(dlg, 18132, true)
DlgSetCheck(dlg, 18133, false)
ExpectTrue("backup on auto-save: dialog closes with OK", DlgEnd(dlg))
Sleep(300)

dlg := OpenDlg()
Expect("reopen: backup and backup on auto-save kept, side-by-side off", States(dlg), "000110")
ExpectTrue("reopen: backup options enabled", DlgIsEnabled(dlg, 18132) && DlgIsEnabled(dlg, 18133))
DlgEnd(dlg, IDCANCEL)
Np3Close()

; ASB_Backup 8 | ASB_OnAutoSave 16
Expect("exit: saved as AutoSaveOptions=24", IniRead("settings.ini", "Settings", "AutoSaveOptions", 0), 24)

Np3Start()
dlg := OpenDlg()
Expect("restart: options kept", States(dlg), "000110")
DlgEnd(dlg, IDCANCEL)
Np3Finish()
