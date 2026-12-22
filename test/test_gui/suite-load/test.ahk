; Loading files: encoding detection, binary-extension warnings, file variables, encrypted and missing files, as one
; suite in one Notepad3 instance. Each case loads its documents from files\<case>; setup.ps1 writes the generated ones.
; The status bar shows only the encoding section (VisibleSections=7), which encoding-load reads.
; timeout: 240
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk
#Include %A_ScriptDir%\cases\encoding-load.ahk
#Include %A_ScriptDir%\cases\binary-extension-warnings.ahk
#Include %A_ScriptDir%\cases\modeline-fill-column.ahk
#Include %A_ScriptDir%\cases\modelines-encoding.ahk
#Include %A_ScriptDir%\cases\encrypted-load.ahk
#Include %A_ScriptDir%\cases\missing-file.ahk

Np3Start()
RunSuite([
    ["encoding-load", Case_EncodingLoad],
    ["binary-extension-warnings", Case_BinaryExtensionWarnings],
    ["modeline-fill-column", Case_ModelineFillColumn],
    ["modelines-encoding", Case_ModelinesEncoding],
    ["encrypted-load", Case_EncryptedLoad],
    ["missing-file", Case_MissingFile]
])
Np3Finish()
