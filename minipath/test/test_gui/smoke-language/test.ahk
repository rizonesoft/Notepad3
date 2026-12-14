; MiniPath starts with /f, shows the start directory, its list, drive box, toolbar and status bar, and
; opens the About box; SaveSettings=0 writes no window position. The About box's translator line
; proves the UI language: en-US built in, de-DE from lng\de-DE\mplng.dll.mui; an unknown locale warns
; and falls back to en-US, which it writes to the INI.
#Include %A_ScriptDir%\..\lib\MpGui.ahk

; Translator line of the About box (IDC_TRANSL_AUTH, IDS_MUI_TRANSL_AUTHOR), or "".
AboutTranslator() {
    PostMessage(0x0112, 60002, 0, , "ahk_id " . MpHwnd) ; WM_SYSCOMMAND, SC_ABOUT
    about := WaitDlg("MiniPath", 3)
    if !about
        return ""
    text := DlgGetText(about, 114) ; IDC_TRANSL_AUTH
    DlgEnd(about, IDOK)
    return text
}

docs := RunDir . "\docs"
MpStart('"' . docs . '"')
Pass("main window")
ExpectPath("start directory from the command line", MpCurrentDir(), docs)
Expect("directory list shows the folder's items", ListCount(), 2)
ExpectTrue("drive box", ControlGetHwndOrZero("ComboBoxEx321", MpHwnd))
ExpectTrue("toolbar", ControlGetHwndOrZero("ToolbarWindow321", MpHwnd))
ExpectTrue("status bar", ControlGetHwndOrZero("msctls_statusbar321", MpHwnd))
author := AboutTranslator()
ExpectTrue("en-US - About box shows the built-in translator line", InStr(author, "(en-US)") = 1, author)
MpClose()
Expect("SaveSettings=0 - no window position written", IniRead(RunDir . "\settings.ini", "Window", "", ""), "")

if !FileExist(RunDir . "\lng\de-DE\mplng.dll.mui") {
    Warn("de-DE", "no German language pack next to the binary")
} else {
    MpStart('"' . docs . '"', "settings_de.ini")
    author := AboutTranslator()
    ExpectTrue("de-DE - About box shows the German translator line", InStr(author, "(de-DE)") = 1, author)
    MpClose()
}

MpStart('"' . docs . '"', "settings_unknown.ini", false)
box := WaitDlg("not available", 5)
if ExpectTrue("unknown locale - warning shown", box, "no message box") {
    BoxEnd(box)
    MpAttach()
    author := AboutTranslator()
    ExpectTrue("unknown locale - falls back to en-US", InStr(author, "(en-US)") = 1, author)
    MpClose()
    Expect("unknown locale - en-US written to the INI", IniRead(RunDir . "\settings_unknown.ini", "Settings2", "PreferredLanguageLocaleName", ""), "en-US")
    MpStart('"' . docs . '"', "settings_unknown.ini", false)
    ExpectTrue("unknown locale - no warning on the next start", !WaitDlg("not available", 2), "warning shown again")
    MpAttach()
}
MpFinish()
