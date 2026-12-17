; Editing commands that change only the document text, as one suite in one Notepad3 instance.
; Each case loads its documents from files\<case>.
; timeout: 240
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk
#Include %A_ScriptDir%\cases\edit-commands.ahk
#Include %A_ScriptDir%\cases\column-wrap.ahk
#Include %A_ScriptDir%\cases\line-comments.ahk
#Include %A_ScriptDir%\cases\codec-commands.ahk
#Include %A_ScriptDir%\cases\sort-lines-options.ahk
#Include %A_ScriptDir%\cases\sort-lines-collation.ahk
#Include %A_ScriptDir%\cases\sort-lines-invalid-utf8.ahk
#Include %A_ScriptDir%\cases\text-conversions.ahk
#Include %A_ScriptDir%\cases\swap-autoclose.ahk
#Include %A_ScriptDir%\cases\bookmarks-changehistory.ahk
#Include %A_ScriptDir%\cases\folding-commands.ahk
#Include %A_ScriptDir%\cases\comments-per-language.ahk

Np3Start()
RunSuite([
    ["edit-commands", Case_EditCommands],
    ["column-wrap", Case_ColumnWrap],
    ["line-comments", Case_LineComments],
    ["codec-commands", Case_CodecCommands],
    ["sort-lines-options", Case_SortLinesOptions],
    ["sort-lines-collation", Case_SortLinesCollation],
    ["sort-lines-invalid-utf8", Case_SortLinesInvalidUtf8],
    ["text-conversions", Case_TextConversions],
    ["swap-autoclose", Case_SwapAutoclose],
    ["bookmarks-changehistory", Case_BookmarksChangeHistory],
    ["folding-commands", Case_FoldingCommands],
    ["comments-per-language", Case_CommentsPerLanguage]
])
Np3Finish()
