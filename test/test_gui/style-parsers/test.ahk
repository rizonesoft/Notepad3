; Style string parsers (Styles.cpp Style_StrGetSizeInt/-IntEx/-FloatEx, Style_StrGetWeightValue,
; Style_StrGetStretchValue, Style_StrGetCase, Style_StrGetCharSet) on values from the INI style sections:
; whitespace and caret size, relative font sizes, extra line spacing, a style's font attributes; size:abc.
#Include %A_ScriptDir%\..\lib\Np3Gui.ahk

; Font name of a style (SCI_STYLEGETFONT 2486).
StyleFont(style) {
    r := SciRemote(2486, style, , 64)
    return StrGet(r[2], "UTF-8")
}

; settings.ini: [Common Base] Default Style size:+2, Whitespace size:3, Caret size:4, Extra Line Spacing size:3;
; [C/C++ Source Code] Default size:-1, Keyword "font:Consolas; bold; condensed; case:U; charset:238".
Np3Start('"code.cpp"')
Expect("C/C++ scheme", Sci(4002), 3) ; SCI_GETLEXER, SCLEX_CPP
; At zoom level 0 (100 %) the whitespace size is the parsed value (Styles.cpp: MulDiv by the zoom percent).
Expect("zoom 100 %", Sci(2374), 0)   ; SCI_GETZOOM
Expect("whitespace size:3", Sci(2087), 3) ; SCI_GETWHITESPACESIZE
Expect("caret size:4", Sci(2189), 4)      ; SCI_GETCARETWIDTH
; Style_SetExtraLineSpace gives the odd pixel to the ascent.
Expect("extra line spacing size:3: ascent", Sci(2526), 2)  ; SCI_GETEXTRAASCENT
Expect("extra line spacing size:3: descent", Sci(2528), 1) ; SCI_GETEXTRADESCENT
; Sizes in points, independent of the screen DPI: base 11 (GLOBAL_INITIAL_FONTSIZE) + 2 - 1.
Expect("default style size:+2 and lexer default size:-1", Sci(2062, 32), 1200) ; SCI_STYLEGETSIZEFRACTIONAL, STYLE_DEFAULT
kw := 5 ; SCE_C_WORD
Expect("keyword: font", StyleFont(kw), "Consolas")
Expect("keyword: size from the lexer default", Sci(2062, kw), 1200)
Expect("keyword: bold", Sci(2064, kw), 700)          ; SCI_STYLEGETWEIGHT, SC_WEIGHT_BOLD
Expect("keyword: condensed", Sci(2259, kw), 3)       ; SCI_STYLEGETSTRETCH, SC_STRETCH_CONDENSED
Expect("keyword: case:U", Sci(2489, kw), 1)          ; SCI_STYLEGETCASE, SC_CASE_UPPER
Expect("keyword: charset:238", Sci(2490, kw), 238)   ; SCI_STYLEGETCHARACTERSET
Np3Close()

; settings-abc.ini: Whitespace and Caret size:abc fall back to the defaults, not to 0.
Np3Start('"code.cpp"', "settings-abc.ini")
Expect("size:abc: zoom 100 %", Sci(2374), 0)
Expect("size:abc: whitespace size 2", Sci(2087), 2)
Expect("size:abc: caret width 1", Sci(2189), 1)

Manual("style values on screen", "whitespace dots of size 3 and a 4-pixel caret; with size:abc dots of size 2 and a 1-pixel caret, both visible")
Manual("Customize Schemes font dialog", "Select Font on the C/C++ Keyword style shows Consolas, bold, condensed and the charset 238 script")
Manual("[Styles] keys", "change Auto Select and Use 2nd Default Style, resize the Select Scheme dialog, save settings: the [Styles] keys appear; reset them to the defaults and save: the keys are removed")
Np3Finish()
