; Menus and toolbar: Word Wrap, Pin on Top, zoom in/out/reset and Toggle View show the right checked and
; enabled state; the View submenus Mark Occurrences, Highlight Current Line, Change History and Color
; Definition Hotspots are checked by position.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

Np3Start('"input.txt"')
tb := ControlGetHwnd("ToolbarWindow321", "ahk_id " . Np3Hwnd)

; WM_INITMENU runs MsgInitMenu, which sets every checked and enabled state of the main menu.
InitMenu() => SendMessage(0x0116, DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr"), 0, , "ahk_id " . Np3Hwnd)
MenuEnabled(id) {
    s := MenuState(id)
    return s != -1 && !(s & 3)
}
TbPresent(id) => SendMessage(0x0419, id, 0, tb) != -1 && SendMessage(0x0419, id, 0, tb) != 0xFFFFFFFF ; TB_COMMANDTOINDEX
TbChecked(id) => SendMessage(0x040A, id, 0, tb) != 0 ; TB_ISBUTTONCHECKED
TbEnabled(id) => SendMessage(0x0409, id, 0, tb) != 0 ; TB_ISBUTTONENABLED
; The toolbar refresh is deferred: poll until the state matches or the timeout ends.
TbWait(fn, id, want) {
    start := A_TickCount
    while (A_TickCount - start < 2000) {
        if (!!fn(id) = !!want)
            return true
        Sleep(50)
    }
    return false
}
ExpectTb(check, fn, id, want) {
    if !TbPresent(id) {
        Warn(check, "toolbar button " . id . " not on the toolbar")
        return
    }
    ExpectTrue(check, TbWait(fn, id, want), "toolbar state is " . (fn(id) ? "on" : "off") . ", expected " . (want ? "on" : "off"))
}
; Change history off, or on from off, asks whether to clear the undo history (_ApplyChangeHistoryMode): Yes.
ChgHist(cmd) {
    Np3Cmd(cmd)
    if (dlg := WaitDlg("", 2))
        DlgEnd(dlg, IDYES)
    Sleep(200)
}
ExpectMenu(check, id, wantChecked) {
    InitMenu()
    ExpectTrue(check, !!MenuChecked(id) = !!wantChecked, "GetMenuState " . MenuState(id))
}

; Position in popup of the item whose submenu (at any depth) holds cmd, or -1.
MenuContains(popup, cmd) {
    Loop DllCall("GetMenuItemCount", "Ptr", popup, "Int") {
        pos := A_Index - 1
        if (DllCall("GetMenuItemID", "Ptr", popup, "Int", pos, "UInt") = cmd)
            return true
        sub := DllCall("GetSubMenu", "Ptr", popup, "Int", pos, "Ptr")
        if (sub && MenuContains(sub, cmd))
            return true
    }
    return false
}
SubMenuPos(popup, cmd) {
    Loop DllCall("GetMenuItemCount", "Ptr", popup, "Int") {
        sub := DllCall("GetSubMenu", "Ptr", popup, "Int", A_Index - 1, "Ptr")
        if (sub && MenuContains(sub, cmd))
            return A_Index - 1
    }
    return -1
}
ViewMenu() {
    menu := DllCall("GetMenu", "Ptr", Np3Hwnd, "Ptr")
    return DllCall("GetSubMenu", "Ptr", menu, "Int", SubMenuPos(menu, 41005), "Ptr") ; IDM_VIEW_WORDWRAP
}
ExpectPos(check, popup, cmd, wantChecked) {
    InitMenu()
    pos := SubMenuPos(popup, cmd)
    if (pos < 0) {
        Fail(check, "no submenu holds command " . cmd)
        return
    }
    s := DllCall("GetMenuState", "Ptr", popup, "UInt", pos, "UInt", 0x400, "Int") ; MF_BYPOSITION
    ExpectTrue(check, !!(s & 8) = !!wantChecked, "submenu at position " . pos . " state " . s)
}

; --- Word Wrap (IDM_VIEW_WORDWRAP 41005, IDT_VIEW_WORDWRAP 11011)
ExpectMenu("word wrap off: menu", 41005, false)
ExpectTb("word wrap off: toolbar", TbChecked, 11011, false)
Np3CmdSync(41005)
ExpectMenu("word wrap on: menu", 41005, true)
ExpectTb("word wrap on: toolbar", TbChecked, 11011, true)
Expect("word wrap on: Scintilla wrap mode", Sci(2269) != 0, 1) ; SCI_GETWRAPMODE

; --- Pin on Top (IDM_SET_ALWAYSONTOP 42018, IDT_VIEW_PIN_ON_TOP 11028)
ExpectMenu("pin on top off: menu", 42018, false)
Np3CmdSync(42018)
ExpectMenu("pin on top on: menu", 42018, true)
ExpectTb("pin on top on: toolbar", TbChecked, 11028, true)
ExpectTrue("pin on top on: window topmost", WinGetExStyle("ahk_id " . Np3Hwnd) & 0x8, "WS_EX_TOPMOST missing")
Np3CmdSync(42018)
ExpectMenu("pin on top off again: menu", 42018, false)
ExpectTb("pin on top off again: toolbar", TbChecked, 11028, false)
ExpectTrue("pin on top off again: window not topmost", !(WinGetExStyle("ahk_id " . Np3Hwnd) & 0x8), "WS_EX_TOPMOST set")

; --- Zoom (IDM_VIEW_ZOOMIN 41018, ZOOMOUT 41019, RESETZOOM 41020; toolbar 11012, 11013, 11030)
ExpectTb("zoom 100%: reset checked", TbChecked, 11030, true)
Np3CmdSync(41018)
ExpectTb("zoomed in: zoom-in checked", TbChecked, 11012, true)
ExpectTb("zoomed in: reset unchecked", TbChecked, 11030, false)
Np3CmdSync(41019)
Np3CmdSync(41019)
ExpectTb("zoomed out: zoom-out checked", TbChecked, 11013, true)
ExpectTb("zoomed out: zoom-in unchecked", TbChecked, 11012, false)
Np3CmdSync(41020)
ExpectTb("zoom reset: reset checked", TbChecked, 11030, true)
ExpectTb("zoom reset: zoom-out unchecked", TbChecked, 11013, false)

; --- Toggle View (IDM_VIEW_TOGGLE_VIEW 41046, IDT_VIEW_TOGGLE_VIEW 11025): allowed with mark occurrences on
InitMenu()
ExpectTrue("toggle view: menu enabled", MenuEnabled(41046), "GetMenuState " . MenuState(41046))
ExpectTb("toggle view: toolbar enabled", TbEnabled, 11025, true)
Sci(2160, 0, 5) ; select "apple" to mark its occurrences
Sleep(500)
Np3CmdSync(41046)
ExpectMenu("toggle view on: menu", 41046, true)
ExpectTb("toggle view on: toolbar", TbChecked, 11025, true)
Np3CmdSync(41046)
ExpectMenu("toggle view off: menu", 41046, false)
Np3CmdSync(41032) ; IDM_VIEW_MARKOCCUR_ONOFF: off
InitMenu()
ExpectTrue("toggle view: menu disabled without mark occurrences", !MenuEnabled(41046), "GetMenuState " . MenuState(41046))
ExpectTb("toggle view: toolbar disabled without mark occurrences", TbEnabled, 11025, false)

; --- View submenus checked by position
view := ViewMenu()
ExpectPos("mark occurrences submenu unchecked when off", view, 41032, false)
Np3CmdSync(41032)
ExpectPos("mark occurrences submenu checked when on", view, 41032, true)
occ := DllCall("GetSubMenu", "Ptr", view, "Int", SubMenuPos(view, 41032), "Ptr")
ExpectPos("whole word submenu checked for whole words", occ, 41035, true)
Np3CmdSync(41035) ; IDM_VIEW_MARKOCCUR_WNONE
ExpectPos("whole word submenu unchecked for none", occ, 41035, false)
Np3CmdSync(41037) ; IDM_VIEW_MARKOCCUR_CURRENT
ExpectPos("whole word submenu checked for current word", occ, 41035, true)
ExpectMenu("current word radio checked", 41037, true)

ExpectPos("highlight current line submenu checked (back)", view, 41013, true)
Np3CmdSync(41013) ; IDM_VIEW_HILITCURLN_NONE
ExpectPos("highlight current line submenu unchecked (none)", view, 41013, false)
Np3CmdSync(41015) ; FRAME
ExpectPos("highlight current line submenu checked (frame)", view, 41013, true)
ExpectMenu("highlight frame radio checked", 41015, true)

ExpectPos("change history submenu checked (margin)", view, 41059, true)
ExpectMenu("change history margin radio checked", 41060, true)
ChgHist(41059) ; IDM_VIEW_CHGHIST_NONE
ExpectPos("change history submenu unchecked (none)", view, 41059, false)
ChgHist(41062) ; ALL
ExpectPos("change history submenu checked (all)", view, 41059, true)
ExpectMenu("change history all radio checked", 41062, true)

ExpectPos("color definition submenu checked (RGBA)", view, 41040, true)
ExpectMenu("color RGBA radio checked", 41042, true)
Np3CmdSync(41040) ; off
ExpectPos("color definition submenu unchecked (off)", view, 41040, false)
Np3CmdSync(41043) ; BGRA
ExpectPos("color definition submenu checked (BGRA)", view, 41040, true)
ExpectMenu("color BGRA radio checked", 41043, true)

Manual("menu look", "open View and the toolbar once: check marks and greyed items render as the states above")
Np3Finish()
