; Encoding detection on load: UTF-16 LE and BE with and without BOM, a BOM-only file, invalid UTF-8 (ANSI
; fallback), a binary file and Windows-1251 prose (setup.ps1 writes them): encoding, text and message boxes.
Case_EncodingLoad() {
    ; The INI shows only the encoding section (STATUS_CODEPAGE = 7), whose prefix and postfix are empty:
    ; status bar part 1 is the label of the current encoding.
    ACP := DllCall("GetACP", "UInt")

    ; Loads a file into the running instance without waiting for the load: a message box may hold it.
    StartOn(file) => Np3OpenFile("files\encoding-load\" . file, -1, true)
    ; Text of the message boxes that appear within the time, each closed with OK.
    CloseDialogs(timeoutMs := 1500) {
        texts := "", start := A_TickCount
        while (A_TickCount - start < timeoutMs) {
            dlg := WinExist("ahk_class #32770 ahk_pid " . Np3Pid)
            if dlg {
                texts .= "[" . StrReplace(WinGetText("ahk_id " . dlg), "`r`n", " | ") . "]"
                PostMessage(WM_COMMAND, IDOK, 0, , "ahk_id " . dlg)
                WinWaitClose("ahk_id " . dlg, , 2)
                start := A_TickCount
            }
            Sleep(100)
        }
        return texts
    }
    EncodingLabel() {
        start := A_TickCount
        while ((label := StatusText(1)) = "" && A_TickCount - start < 2000)
            Sleep(100)
        return label
    }
    ; UTF-8 bytes of a byte buffer decoded with a code page, as ConvertToSciCPAndSetText converts them.
    AnsiToUtf8(buf, cp) {
        n := DllCall("MultiByteToWideChar", "UInt", cp, "UInt", 0, "Ptr", buf, "Int", buf.Size, "Ptr", 0, "Int", 0, "Int")
        wide := Buffer(n * 2)
        DllCall("MultiByteToWideChar", "UInt", cp, "UInt", 0, "Ptr", buf, "Int", buf.Size, "Ptr", wide, "Int", n, "Int")
        m := DllCall("WideCharToMultiByte", "UInt", 65001, "UInt", 0, "Ptr", wide, "Int", n, "Ptr", 0, "Int", 0, "Ptr", 0, "Ptr", 0, "Int")
        out := Buffer(m)
        DllCall("WideCharToMultiByte", "UInt", 65001, "UInt", 0, "Ptr", wide, "Int", n, "Ptr", out, "Int", m, "Ptr", 0, "Ptr", 0, "Int")
        return out
    }
    ExpectBytes(check, actual, expected) {
        Loop Min(actual.Size, expected.Size) {
            i := A_Index - 1
            if (NumGet(actual, i, "UChar") != NumGet(expected, i, "UChar")) {
                Fail(check, Format("first difference at byte {} (got 0x{:02X}, expected 0x{:02X})", i, NumGet(actual, i, "UChar"), NumGet(expected, i, "UChar")))
                return false
            }
        }
        if (actual.Size != expected.Size) {
            Fail(check, Format("size {} instead of {}", actual.Size, expected.Size))
            return false
        }
        Pass(check)
        return true
    }

    cyr := Chr(0x41F) . Chr(0x440) . Chr(0x438) . Chr(0x432) . Chr(0x435) . Chr(0x442) ; Privet
    withBom := "Hello, world! Gr" . Chr(0xFC) . Chr(0xDF) . "e, " . cyr . " " . Chr(0x1F600) . "`r`n"
    noBom := ""
    Loop 3
        noBom .= "Hello, world! Gr" . Chr(0xFC) . Chr(0xDF) . "e, " . cyr . "!`r`n"

    for c in [["utf16le-bom.txt", "UTF-16 LE BOM", "Unicode (UTF-16) LE BOM", withBom]
            , ["utf16be-bom.txt", "UTF-16 BE BOM", "Unicode (UTF-16) BE BOM", withBom]
            , ["utf16le.txt", "UTF-16 LE without BOM", "Unicode (UTF-16) LE", noBom]
            , ["utf16be.txt", "UTF-16 BE without BOM", "Unicode (UTF-16) BE", noBom]] {
        StartOn(c[1])
        Expect(c[2] . ": no message box", CloseDialogs(), "")
        Expect(c[2] . ": encoding", EncodingLabel(), c[3])
        Expect(c[2] . ": text", GetDocText(), c[4])
    }

    ; An empty UTF-16 conversion fails (WideCharToMultiByte with no input) and sets bUnicodeErr in _LoadFileText.
    StartOn("bom-only.txt")
    Expect("BOM-only file: no message box", CloseDialogs(), "")
    Expect("BOM-only file: encoding", EncodingLabel(), "Unicode (UTF-16) LE BOM")
    Expect("BOM-only file: empty document", Sci(2006), 0) ; SCI_GETLENGTH

    StartOn("invalid-utf8.txt")
    Expect("invalid UTF-8: no message box", CloseDialogs(), "")
    label := EncodingLabel()
    Info("invalid UTF-8: encoding", label)
    ExpectTrue("invalid UTF-8: not loaded as Unicode", label != "" && !InStr(label, "UTF"), "encoding: " . label)
    if (ACP = 1252) {
        line := "Caf" . Chr(0xC3) . Chr(0xA9) . " " . Chr(0xC3) . Chr(0xB6) . "l`r`n"
        Expect("invalid UTF-8: text decoded byte by byte", GetDocText(), line . line . line . Chr(0xFF) . "`r`n")
    } else
        Warn("invalid UTF-8: text", "system ANSI code page is " . ACP . ", not 1252")

    StartOn("binary.txt")
    Expect("binary file: no message box", CloseDialogs(), "")
    label := EncodingLabel()
    ExpectTrue("binary file: loaded as ANSI", RegExMatch(label, "^ANSI") || (ACP = 1252 && RegExMatch(label, "^Windows-1252")), "encoding: " . label)
    if (ACP = 1252)
        ExpectBytes("binary file: bytes decoded as Windows-1252", SciGetBytes(), AnsiToUtf8(FileRead(RunDir . "\files\encoding-load\binary.txt", "RAW"), 1252))
    else
        Warn("binary file: bytes", "system ANSI code page is " . ACP . ", not 1252")

    StartOn("detected-1251.txt")
    Expect("Windows-1251 prose: no message box", CloseDialogs(), "")
    label := EncodingLabel()
    ExpectTrue("Windows-1251 prose: detected encoding", RegExMatch(label, "^Windows-1251"), "encoding: " . label)
    prose := StrReplace(FileRead(RunDir . "\files\encoding-load\cyrillic-prose-utf8.txt", "UTF-8"), "`n", "`r`n")
    expected := ""
    Loop 20
        expected .= prose
    text := GetDocText()
    ExpectTrue("Windows-1251 prose: text", text == expected, "starts with [" . SubStr(text, 1, 40) . "]")
}
