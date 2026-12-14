; Encrypted files stay compatible across the IV source, with the file passphrase and with a master key:
; files the baseline editor encrypted open in the current editor and np3encrypt.exe, files the current
; editor and np3encrypt.exe encrypted open in the baseline editor, and the editor and the tool read
; each other's files.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

currentExe := RunDir . "\Notepad3.exe"
baselineExe := RunDir . "\baseline\Notepad3.exe"
toolExe := RunDir . "\np3encrypt.exe"
ini := RunDir . "\settings.ini" ; absolute: the baseline build runs from a subfolder
plain := "encryption compatibility marker`n"
hasBaseline := FileExist(baselineExe) != ""
hasTool := FileExist(toolExe) != ""
if !hasBaseline
    Warn("baseline editor", "test\test_gui\_baseline_exe\Notepad3.exe is missing; the old IVs are not checked")
if !hasTool
    Warn("np3encrypt", "no np3encrypt.exe next to the tested Notepad3.exe; the tool is not checked")

SetCheck(dlg, id) => SendMessage(0x00F1, 1, 0, DlgItem(dlg, id)) ; BM_SETCHECK, BST_CHECKED

; Encrypts plain into name in the editor with the file passphrase and, when given, a master key.
EditorEncrypt(exe, name, master := "") {
    path := RunDir . "\" . name
    WriteText(path, "")
    Np3Start('"' . path . '"', ini, exe)
    SetDocText(plain)
    Np3Cmd(43702) ; IDM_SETPASS
    dlg := WaitDlg("Encryption", 5)
    if !dlg {
        Fail(name . " encryption dialog", "Set Encryption Passphrase showed no dialog")
        Np3Close()
        return false
    }
    DlgSetText(dlg, 18074, "file-pass") ; IDC_PWD_EDIT1
    SetCheck(dlg, 18078) ; IDC_PWD_CHECK2, encrypt using passphrase
    if (master != "") {
        DlgSetText(dlg, 18075, master) ; IDC_PWD_EDIT2
        SetCheck(dlg, 18077) ; IDC_PWD_CHECK1, set new master key
    }
    DlgEnd(dlg, IDOK)
    Np3Save()
    Np3Close()
    return ExpectEncrypted(name)
}

; Opens name in the editor through File > Open, decrypts it with the file passphrase or the master key.
EditorDecrypt(exe, name, master := "") {
    check := name . " in the " . (exe = baselineExe ? "baseline" : "current") . " editor" . (master != "" ? " by master key" : "")
    Np3Start(, ini, exe)
    Np3Cmd(40001) ; IDM_FILE_OPEN
    open := WaitDlg("", 5)
    if !open {
        Fail(check, "File > Open showed no dialog")
        Np3Close()
        return
    }
    ControlSetText(RunDir . "\" . name, "Edit1", "ahk_id " . open)
    ControlSend("{Enter}", "Edit1", "ahk_id " . open)
    WinWaitClose("ahk_id " . open, , 5)
    dlg := WaitDlg("Decrypt File", 5)
    if !dlg {
        Fail(check, "no passphrase prompt for the encrypted file")
        Np3Close()
        return
    }
    if (master != "") {
        DlgSetText(dlg, 18076, master) ; IDC_PWD_EDIT3
        SetCheck(dlg, 18079) ; IDC_PWD_CHECK3, decrypt using the master key
    } else
        DlgSetText(dlg, 18076, "file-pass")
    DlgEnd(dlg, IDOK)
    Sleep(500)
    Expect(check, GetDocText(), plain)
    Np3Close()
}

; np3encrypt ef/em: plain into name with the file passphrase and, when given, a master key.
ToolEncrypt(name, master := "") {
    WriteText(RunDir . "\plain.txt", plain)
    args := (master != "") ? "em plain.txt " . name . " file-pass " . master : "ef plain.txt " . name . " file-pass"
    RunWait('"' . toolExe . '" ' . args, RunDir, "Hide")
    return ExpectEncrypted(name)
}

; np3encrypt df/dm: decrypts name with the file passphrase or the master key.
ToolDecrypt(name, master := "") {
    check := name . " in np3encrypt" . (master != "" ? " by master key" : "")
    out := RunDir . "\" . name . (master != "" ? ".dm" : ".df")
    try FileDelete(out)
    args := (master != "") ? "dm " . name . " " . out . " " . master : "df " . name . " " . out . " file-pass"
    RunWait('"' . toolExe . '" ' . args, RunDir, "Hide")
    if FileExist(out)
        Expect(check, ReadText(out), plain)
    else
        Fail(check, "no decrypted file")
}

ExpectEncrypted(name) {
    path := RunDir . "\" . name
    ok := FileExist(path) && !InStr(FileRead(path, "CP0"), "compatibility")
    ExpectTrue(name . " stored encrypted", ok, "missing, or the plain text is in the file")
    return ok
}

; Decrypts name with the file passphrase and, for a master-key file, with the master key in every reader
; that is not the writer.
DecryptEverywhere(name, writer, master := "") {
    readers := [currentExe, toolExe]
    if hasBaseline
        readers.Push(baselineExe)
    for reader in readers {
        if (reader = writer || (reader = toolExe && !hasTool))
            continue
        if (reader = toolExe) {
            ToolDecrypt(name)
            if (master != "")
                ToolDecrypt(name, master)
        } else {
            EditorDecrypt(reader, name)
            if (master != "")
                EditorDecrypt(reader, name, master)
        }
    }
}

if hasBaseline {
    if EditorEncrypt(baselineExe, "baseline-file.txt")
        DecryptEverywhere("baseline-file.txt", baselineExe)
    if EditorEncrypt(baselineExe, "baseline-master.txt", "master-pass")
        DecryptEverywhere("baseline-master.txt", baselineExe, "master-pass")
}
if EditorEncrypt(currentExe, "current-file.txt")
    DecryptEverywhere("current-file.txt", currentExe)
if EditorEncrypt(currentExe, "current-master.txt", "master-pass")
    DecryptEverywhere("current-master.txt", currentExe, "master-pass")
if hasTool {
    if ToolEncrypt("tool-file.txt")
        DecryptEverywhere("tool-file.txt", toolExe)
    if ToolEncrypt("tool-master.txt", "master-pass")
        DecryptEverywhere("tool-master.txt", toolExe, "master-pass")
}
Np3Finish()
