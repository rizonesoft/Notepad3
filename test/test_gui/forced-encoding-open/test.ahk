; A file opened with a forced encoding (/e cp1251), a UTF-8 file with signature and a .nfo file with
; LoadNFOasOEM: each loads in the expected encoding (document text and the Set Encoding dialog's selection).
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

InitMenu() => SendMessage(0x0116, DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr"), 0, , "ahk_id " . Np3Hwnd)
; The status bar is owner-drawn (SB_GETTEXT gives no text): read the encoding selected in Set Encoding.
EncodingText(*) {
    Np3Cmd(40105) ; IDM_ENCODING_SELECT
    dlg := WaitDlg("Set Encoding")
    if !dlg
        return "(Set Encoding dialog did not open)"
    text := ListViewGetContent("Selected", DlgItem(dlg, 18031)) ; IDC_ENCODINGLIST
    DlgEnd(dlg, IDCANCEL)
    return text
}

Np3Start('/e cp1251 "cyrillic.txt"')
cyr := Chr(0x410) . Chr(0x411) . Chr(0x412) . " " . Chr(0x430) . Chr(0x431) . Chr(0x432)
Expect("/e cp1251: text", GetDocText(), cyr . "`r`n")
enc := EncodingText("1251")
ExpectTrue("/e cp1251: selected encoding", InStr(enc, "Windows-1251"), "selected: " . enc)
Np3Close()

Np3Start('"utf8-bom.txt"')
Expect("UTF-8 signature: text", GetDocText(), "Gr" . Chr(0xFC) . Chr(0xDF) . "e`r`n")
enc := EncodingText("Signature")
ExpectTrue("UTF-8 signature: selected encoding", InStr(enc, "UTF-8") && InStr(enc, "Signature"), "selected: " . enc)
InitMenu()
ExpectTrue("UTF-8 signature: menu radio", MenuChecked(40104), "IDM_ENCODING_UTF8SIGN state " . MenuState(40104))
Np3Close()

; DB B0 B1 B2 are block and shade characters in both DOS-437 and DOS-850.
Np3Start('"art.nfo"')
Info("OEM code page", DllCall("GetOEMCP", "UInt"))
Expect(".nfo as OEM: text", GetDocText(), Chr(0x2588) . Chr(0x2591) . Chr(0x2592) . Chr(0x2593) . "`r`n")
enc := EncodingText("OEM")
ExpectTrue(".nfo as OEM: selected encoding", InStr(enc, "OEM") || InStr(enc, "DOS-" . DllCall("GetOEMCP", "UInt")), "selected: " . enc)
Np3Finish()
