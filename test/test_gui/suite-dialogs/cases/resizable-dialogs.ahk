; Resizable dialogs grow and shrink by dragging the size grip: the anchored buttons move, the list grows,
; the dialog never gets smaller than its initial size; Add to Favorites resizes horizontally only.
Case_ResizableDialogs() {
    DirCreate(RunDir . "\Favorites")
    DirCreate(RunDir . "\OpenWith")
    FileAppend("", RunDir . "\OpenWith\placeholder.txt")

    Np3OpenFile("files\resizable-dialogs\input.txt") ; also the entry the Recent Files dialog lists
    ; A DPI mismatch between this script and Notepad3 puts the mouse beside the grip.
    aw := DllCall("GetAwarenessFromDpiAwarenessContext", "Ptr", DllCall("GetThreadDpiAwarenessContext", "Ptr"), "Int")
    Info("dpi", Format("A_ScreenDPI {}, AHK awareness {}, Notepad3 window DPI {}", A_ScreenDPI, aw, DllCall("GetDpiForWindow", "Ptr", Np3Hwnd, "UInt")))

    ; Window size [w, h] and control position relative to the dialog's client area [x, y, w, h].
    DlgSize(dlg) {
        WinGetPos(, , &w, &h, "ahk_id " . dlg)
        return [w, h]
    }
    CtlRect(dlg, id) {
        ControlGetPos(&x, &y, &w, &h, DlgItem(dlg, id))
        return [x, y, w, h]
    }
    ; Drags the size grip (IDC_RESIZEGRIP) by dx, dy with the mouse, so the dialog's tracking limits apply.
    DragGrip(dlg, dx, dy) {
        grip := DlgItem(dlg, 18030)
        WinGetPos(&gx, &gy, &gw, &gh, "ahk_id " . grip)
        x := gx + gw // 2, y := gy + gh // 2
        WinActivate("ahk_id " . dlg)
        ; separate steps: with SendMode Input, MouseClickDrag jumps before the sizing loop starts
        SafeMouseMove(x, y, 0)
        Sleep(100)
        MouseGetPos(&mx, &my, , &under, 2)
        if (under != grip)
            Info("drag", Format("cursor {},{} is not over the grip {},{} {}x{}", mx, my, gx, gy, gw, gh))
        SafeClick("Down")
        Sleep(100)
        Loop 10 {
            SafeMouseMove(x + dx * A_Index // 10, y + dy * A_Index // 10, 0)
            Sleep(30)
        }
        Sleep(100)
        SafeClick("Up")
        Sleep(300)
    }

    ; movedIds follow the bottom-right corner, grownId grows with the dialog; onlyX: height is fixed.
    CheckResize(name, cmd, title, movedIds, grownId, onlyX := false) {
        Np3Cmd(cmd)
        dlg := WaitDlg(title)
        if !dlg {
            Fail(name . ": dialog opens", "no window titled '" . title . "'")
            return
        }
        if !DlgItem(dlg, 18030) {
            Fail(name . ": size grip present")
            DlgEnd(dlg, IDCANCEL)
            return
        }
        size0 := DlgSize(dlg)
        moved0 := []
        for id in movedIds
            moved0.Push(CtlRect(dlg, id))
        grown0 := CtlRect(dlg, grownId)

        DragGrip(dlg, 120, 90)
        size1 := DlgSize(dlg)
        dw := size1[1] - size0[1], dh := size1[2] - size0[2]
        if onlyX {
            ExpectTrue(name . ": grows horizontally only", dw >= 100 && dh = 0, Format("size change {}x{}", dw, dh))
        } else {
            ExpectTrue(name . ": grows in both directions", dw >= 100 && dh >= 70, Format("size change {}x{}", dw, dh))
        }
        for id in movedIds {
            r := CtlRect(dlg, id), r0 := moved0[A_Index]
            ExpectTrue(Format("{}: control {} follows the corner", name, id), r[1] - r0[1] = dw && r[2] - r0[2] = dh && r[3] = r0[3],
                Format("moved {},{} for a size change of {}x{}", r[1] - r0[1], r[2] - r0[2], dw, dh))
        }
        g := CtlRect(dlg, grownId)
        ExpectTrue(Format("{}: control {} grows with the dialog", name, grownId), g[3] - grown0[3] = dw && g[4] - grown0[4] = dh && g[1] = grown0[1],
            Format("grew {}x{} for a size change of {}x{}", g[3] - grown0[3], g[4] - grown0[4], dw, dh))

        DragGrip(dlg, -(dw + 200), -(dh + 200))
        size2 := DlgSize(dlg)
        Expect(name . ": shrinks back to its initial (minimum) size", size2[1] . "x" . size2[2], size0[1] . "x" . size0[2])
        DlgEnd(dlg, IDCANCEL)
    }

    ; ids: IDOK 1, IDCANCEL 2, IDC_ENCODINGLIST 18031, IDC_FILEMRU 18047, IDC_REMOVE 18050,
    ; IDC_FAVORITESDIR 18071, IDC_ADDFAV_FILES 18119, IDC_OPENWITHDIR 18027
    CheckResize("Encoding", 40105, "Set Encoding", [1, 2], 18031)              ; IDM_ENCODING_SELECT
    CheckResize("Recent Files", 40024, "Open Recent File", [1, 2, 18050], 18047) ; IDM_FILE_RECENT
    CheckResize("Favorites", 40021, "Favorites", [1, 2], 18071)                 ; IDM_FILE_OPENFAV
    CheckResize("Add to Favorites", 40022, "Add to Favorites", [1, 2], 18119, true) ; IDM_FILE_ADDTOFAV
    CheckResize("Open With", 40013, "Open with", [1, 2], 18027)                 ; IDM_FILE_OPENWITH

    Manual("two-pane dialogs", "no dialog in Dialogs.cpp calls ResizeDlg_InitY2; resize any dialog with two lists by hand and check both panes share the extra height")
    Manual("look", "resize each dialog by hand and check that no control overlaps or is clipped")
}
