; Base64 Decode of padded and unpadded input, and URL Encode and Decode of selections longer than the
; fixed work buffers they once used (Edit.cpp EditBase64Code, EditURLEncode, EditURLDecode).
Case_CodecCommands() {
    Repeat(s, n) {
        out := ""
        VarSetStrCapacity(&out, StrLen(s) * n)
        Loop n
            out .= s
        return out
    }
    ; Replaces the document, selects all of it, runs the command and returns the document.
    RunOnAll(text, cmd) {
        SetDocText(text)
        Sci(2013) ; SCI_SELECTALL
        Np3CmdSync(cmd)
        Sleep(200)
        return GetDocText()
    }
    ; Long texts compare by length and a hash-like sample, so a failure line stays readable.
    ExpectLong(check, actual, expected) {
        if (actual == expected)
            return Pass(check)
        Fail(check, Format("length {} (expected {}), starts [{}]", StrLen(actual), StrLen(expected), SubStr(actual, 1, 40)))
    }


    Expect("base64 decode QUI=", RunOnAll("QUI=", 40363), "AB") ; IDM_EDIT_BASE64DECODE
    Expect("base64 decode QUJDQ (no padding)", RunOnAll("QUJDQ", 40363), "ABC")

    ; UrlEscape drops blanks at both ends, so the blanks stand between two letters
    spaces := "a" . Repeat(" ", 1000) . "b"
    cjk := Repeat(Chr(0x4E2D), 700)
    ascii := Repeat("a", 5000)

    enc := RunOnAll(spaces, 40360) ; IDM_EDIT_URLENCODE
    ExpectLong("url encode 1000 spaces", enc, "a" . Repeat("%20", 1000) . "b")
    ExpectLong("url decode 1000 spaces", RunOnAll(enc, 40361), spaces) ; IDM_EDIT_URLDECODE

    enc := RunOnAll(cjk, 40360)
    ExpectLong("url encode 700 CJK characters", enc, Repeat("%E4%B8%AD", 700))
    ExpectLong("url decode 700 CJK characters", RunOnAll(enc, 40361), cjk)

    enc := RunOnAll(ascii, 40360)
    ExpectLong("url encode 5000 ASCII characters", enc, ascii)
    ExpectLong("url decode 5000 ASCII characters", RunOnAll(enc, 40361), ascii)
}
