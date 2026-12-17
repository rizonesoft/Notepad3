; Find, Replace, regular expressions and Mark Occurrences, as one suite in one Notepad3 instance.
; Each case loads its documents from files\<case>; setup.ps1 writes the two large files.
; timeout: 300
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk
#Include %A_ScriptDir%\cases\find-box-patterns.ahk
#Include %A_ScriptDir%\cases\find-next-prev-close.ahk
#Include %A_ScriptDir%\cases\find-nonascii-selection.ahk
#Include %A_ScriptDir%\cases\find-statusbar.ahk
#Include %A_ScriptDir%\cases\replace-statusbar.ahk
#Include %A_ScriptDir%\cases\regex-backward.ahk
#Include %A_ScriptDir%\cases\regex-replace.ahk
#Include %A_ScriptDir%\cases\mark-occurrences-large.ahk
#Include %A_ScriptDir%\cases\mark-occurrences-long-word.ahk

; The Find and Replace options outlive the dialog: sets each option box of the open dialog to its value in a
; fresh instance (Defaults.EFR_Data in src\Config\Config.cpp), for cases that set only some of them.
FindDefaults(dlg) {
    for id in [18004, 18005, 18006, 18007, 18009, 18010, 18011, 18012, 18015] ; case .. dot-all, no-wrap, close, wildcard
        if DlgItem(dlg, id)
            DlgSetCheck(dlg, id, false)
    for id in [18013, 18014] ; IDC_ALL_OCCURRENCES, IDC_INST_INCR_SEARCH
        if DlgItem(dlg, id)
            DlgSetCheck(dlg, id, true)
}

Np3Start()
RunSuite([
    ["find-box-patterns", Case_FindBoxPatterns],
    ["find-next-prev-close", Case_FindNextPrevClose],
    ["find-nonascii-selection", Case_FindNonasciiSelection],
    ["find-statusbar", Case_FindStatusbar],
    ["replace-statusbar", Case_ReplaceStatusbar],
    ["regex-replace", Case_RegexReplace],
    ["mark-occurrences-large", Case_MarkOccurrencesLarge],
    ["mark-occurrences-long-word", Case_MarkOccurrencesLongWord],
    ["regex-backward", Case_RegexBackward] ; last: the baseline exe hangs in it, which ends its run
])
Np3Finish()
