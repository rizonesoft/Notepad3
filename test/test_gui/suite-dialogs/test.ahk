; Dialogs: settings limits, resizing, Run, Customize Schemes and themes, as one suite in one Notepad3
; instance. Each case loads its documents from files\<case>. The INI sets light mode (WinThemeDarkMode=2)
; and the Favorites and Open With folders resizable-dialogs creates.
; timeout: 240
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk
#Include %A_ScriptDir%\cases\settings-dialog-limits.ahk
#Include %A_ScriptDir%\cases\resizable-dialogs.ahk
#Include %A_ScriptDir%\cases\run-dialog.ahk
#Include %A_ScriptDir%\cases\customize-schemes-clamp.ahk
#Include %A_ScriptDir%\cases\theme-menu.ahk
#Include %A_ScriptDir%\cases\theme-readonly-switch.ahk
#Include %A_ScriptDir%\cases\customize-schemes-font.ahk

; run-dialog expands it in Notepad3, which inherits the environment at its start
EnvSet("NP3_GUI_RUNDIR", RunDir)
Np3Start()
RunSuite([
    ["settings-dialog-limits", Case_SettingsDialogLimits],
    ["resizable-dialogs", Case_ResizableDialogs],
    ["run-dialog", Case_RunDialog],
    ["customize-schemes-clamp", Case_CustomizeSchemesClamp],
    ["theme-menu", Case_ThemeMenu],
    ["theme-readonly-switch", Case_ThemeReadonlySwitch],
    ["customize-schemes-font", Case_CustomizeSchemesFont]
])
Np3Finish()
