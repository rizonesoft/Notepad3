# Regular Expressions

When to read: Search/replace, PCRE2, URL hotspots

## PCRE2 integration

`scintilla\pcre2\scintilla\PCRE2RegExEngine.cxx`, compiled with `SCI_OWNREGEX`, replaces Scintilla's built-in regex engine. Scintilla search and replacement use `FindText()` and `SubstituteByPosition()`.

- When updating the vendored PCRE2 sources, keep `scintilla\pcre2\src\pcre2.h` synchronized with `scintilla\pcre2\src\pcre2.h.generic`: the Scintilla project lists the active header ([project entry](../../scintilla/Scintilla.vcxproj#L607)), and `pcre2_internal.h` includes it directly ([include](../../scintilla/pcre2/src/pcre2_internal.h#L171)). Updating only the generic header leaves new API declarations and error constants unavailable to the MSVC build.
- Use the existing Scintilla/PCRE2 integration for Notepad3 regex work rather than introducing `std::regex`. Scintilla is built with `NO_CXX11_REGEX` ([project](../../scintilla/Scintilla.vcxproj#L217)), so `SCFIND_CXX11REGEX` has no effect; its `std::regex` path matches [line by line and treats only LF as a line end](../../scintilla/src/Document.cxx#L3389-L3424), and its `std::wregex` [sees non-BMP characters as surrogate halves](../../scintilla/src/Document.cxx#L3228-L3229), which rules out multi-line and full-Unicode searches.
- A `pcre2_match` error other than no-match, such as the configured [match or depth limit](../../scintilla/pcre2/scintilla/PCRE2RegExEngine.cxx#L89-L90), throws `RegexError` like a compile error ([forward search](../../scintilla/pcre2/scintilla/PCRE2RegExEngine.cxx#L390-L396)), so `SC_STATUS_WARN_REGEX` cannot tell a valid pattern that hit a limit from an invalid one; the Find dialog shows `IDS_MUI_REGEX_INVALID` for both.
- Passing `PCRE2_ANCHORED` to `pcre2_match` rules out the JIT path: the option is not among the [JIT match options](../../scintilla/pcre2/src/pcre2_internal.h#L525-L527) that [`pcre2_match` checks](../../scintilla/pcre2/src/pcre2_match.c#L7965-L7967), so the call runs in the interpreter. The [backward search](../../scintilla/pcre2/scintilla/PCRE2RegExEngine.cxx#L414-L447) makes one anchored attempt per character, downward from the range end, and stops at the first match; Find Previous passes the document start as the other end of the range (`EditFindPrev` in `src\FindReplace.cpp`), so a loop without that stop costs the caret's distance from the document start on every call.
- `FindText()` returns only a match that lies entirely inside the range, in both directions ([range limit](../../scintilla/pcre2/scintilla/PCRE2RegExEngine.cxx#L369-L371)): Scintilla's `std::regex` path cuts the subject off at the range end ([match flags](../../scintilla/src/Document.cxx#L3364-L3384)), and `EditReplaceAllInRange` in `src\FindReplace.cpp` takes the returned target end unclamped, so a match crossing the end would be replaced beyond the selection.
- `translateRegExpr()` maps Notepad3 regex syntax to PCRE2 syntax. It translates `\<` and `\>` word-boundary markers to lookarounds and `\uHHHH` to `\x{HHHH}`. With whole word or word start, `DotToWordChar()` turns each unescaped `.` outside a character class into `\w` so the match stays inside the word; this is intended behavior (commit 789c87e17), not a bug.
- `convertReplExpr()` normalizes `\1`-`\9` capture references to `$1`-`$9` and processes `\n`, `\t`, `\xHH`, and `\uHHHH`.
- Supported replacement backreferences include `$0`-`$99`, `\0`-`\9`, `${name}`, and `${+name}`.
- The standalone `RegExFind()` entry point is used by `EditURLDecode()` in `src\Edit.cpp`.

## Find dialog

- A message box shown during a find or replace step goes through `_FindInfoBox` (`src\FindReplace.cpp`), not `InfoBoxLng`: when the box closes, the find dialog is reactivated and its incremental search sets `Globals.FindReplaceMatchFoundState`, replacing the state of the step. The GUI fixture `find-statusbar` covers Find Next and Find Previous.

## URL hotspots

`HYPLNK_REGEX_FULL` in `src\Edit.cpp` recognizes `https?://`, `ftp://`, `file:///`, `file://`, `mailto:`, `www.`, and `ftp.` forms. The pattern permits selected punctuation inside parenthesized URL segments and requires a non-punctuation final character to avoid consuming sentence punctuation. `HYPLNK_REGEX_FILEREF` separately recognizes bare file paths (drive, UNC or `.`/`..` relative) followed by `:line`, `:line:col` or `(line)`.
