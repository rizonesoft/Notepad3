# Codebase and Conventions

When to read: Menus, commands, source layout, coding conventions, buffers

For the source map, command dispatch, and bundled tools, see [Source layout and external tools](source-layout.md).

Heap buffers, Win32 text results, handle and GDI ownership, C linkage and exception boundaries: [Buffers, ownership and boundaries](buffers-and-boundaries.md).

## Coding conventions

- Follow `.clang-format` in `src\`: four-space indent, Stroustrup braces, left-aligned pointers, no column limit, no include sorting. `.editorconfig` requires UTF-8/CRLF; preserve tabs in upstream Lexilla code.
- `StrCmpW`, `StrCmpNW`, `StrCmpIW` and `lstrcmp(i)` compare linguistically; `wcscmp` and `std::wstring` comparisons are ordinal. `_wcsicmp`, `_stricmp`, `wcscoll` and `towupper` follow the C runtime locale, which `SetMuiLocaleAll` (`src\MuiLanguage.cpp`) sets to the UI language. Linguistic and ordinal differ for ignorable code points (soft hyphen, noncharacters, unassigned) and for composed versus decomposed forms (`StrCmpW(L"ab", L"a­b")` is 0), so switching between the two changes behavior. One form per intent, all in `src\Helpers.h`: identifiers (class names, INI keys and values, extensions, command-line keywords, locale names) with `wcscmp`, `StrEqualsOrdinalI` or `StrStartsWithOrdinalI`; ASCII keywords in document bytes with `StrEqualsAsciiI`; order shown to the user (Sort Lines, the lexer and encoding lists) with `StrCompareLinguistic`, which passes the selected Notepad3 language's locale to `CompareStringEx`. `src\PathLib.cpp` does not include `Helpers.h` and uses its own `_ComparePathTextOrdinal`/`_PathTextEqualOrdinal`. The linguistic forms accept NULL, but `wcscmp` and `StrStartsWithOrdinalI` dereference it, so a converted call needs both arguments proven non-NULL or guarded (an empty MRU slot crashed `_MRU_IsSame` in `src\Config\Config.cpp`; `test\test_harness\TestPathPersistence.cpp` covers it).
- Use `DocPos` / `DocPosU` / `DocLn` for document positions/lines and `cpi_enc_t` for encodings. Use `std::min<T>` / `std::max<T>` with the type named, which also keeps a Windows `min`/`max` macro from expanding. Clamp with `std::clamp<T>` only when both bounds are compile-time constants; a computed bound uses `ClampAnyBounds<T>` (`src\Helpers.h`), because `std::clamp` is undefined for inverted bounds, which a window larger than the work area or an empty list produces.
- New and touched code initializes a Win32 structure whose members are known at the definition with designated initializers in declaration order: `T x = { .cbSize = sizeof(T), .hwnd = hwnd };`.
- A C++ text parameter (`LPCWSTR`) is non-null and zero-terminated; `L""` is the empty value, and NULL never carries a meaning of its own (no NULL sentinels; use a separate function, as `FileReload` beside `FileLoad`). Assert the precondition in the callee and convert NULL to `L""` once at the boundary where text can be NULL, such as a C caller or a Win32 result. Never construct `std::wstring` / `std::wstring_view` from a pointer that may be NULL: that is undefined behavior. Never report a NULL or empty value as an allocation failure. Keep NULL distinct from `L""` only where the called Win32 API documents different behavior for them. Existing NULL-tolerant PathLib text functions stay tolerant.
- A source file that uses the Windows SDK includes [`TargetVersion.h`](../../src/TargetVersion.h) first (`"../TargetVersion.h"` from a subfolder): its RS5 target and lean macros take effect only before the first SDK header, and without it the file compiles at the SDK's newest `NTDDI_VERSION` with the full `windows.h`.
- Use existing global state structs (`Globals`, `Settings`, `Settings2`, `Flags`, `Paths`); do not add globals.
- A variadic macro cannot use `__VA_OPT__`: MSVC accepts it only with `/Zc:preprocessor`, which the projects do not set (C5109, an error under `/WX`). Put the optional arguments last so that `__VA_ARGS__` is never empty, as `LOAD_SETTING` does (`src\Config\Config.cpp`).
- Use `DiagLog` for best-effort Release diagnostics; `DbgLog` is compiled out unless `_DEBUG` or `DEBUG` is defined and `NDEBUG` is not. Both preserve Win32 last-error ([declarations](../../src/Helpers.h#L149-L155), [implementation](../../src/Helpers.cpp#L51-L77)).
- Always use `SciCall.h` wrappers for Scintilla calls; add a missing wrapper there rather than using `SendMessage`. The wrapper list mirrors the Scintilla API on purpose: keep wrappers that nothing calls.
- Group undoable edits with `UndoTransActionBegin()` / `EndUndoTransAction()` (`Notepad3.h`); they suppress document-change notifications only at the outermost undo level. A transaction must not span `SciCall_SetDocPointer`: its end runs `EndUndoAction` on the new document (depth -1, Scintilla's assert is compiled out in Release), so `EndUndoActionSelection` never re-enables the notifications. `EditSetNewText` therefore swaps documents for changed document options (`EditSetDocumentOptions`) before it prepares the document and opens the transaction; per-document state set outside the load (word characters, EOL mode, change history) must move along. For bulk edits that must also suppress redraw, nest `LimitNotifyEvents()` / `RestoreNotifyEvents()`. They open and close a block scope, so a variable declared between them is out of scope after `RestoreNotifyEvents()`.
- Each begin macro opens a block holding an RAII guard (`NotifyEventsGuard`, `UndoTransactionGuard`) that its end macro closes, so a guarded function may own C++ objects and leave the block with `return`. See the [guard macros](../../src/Notepad3.h#L184-L221).
- `InfoBoxLng()` returns `MAKELONG(button, mode)`. When a suppression key is non-NULL, a saved-answer replay sets the high word; do not compare the raw result with `IDNO`. Use `IsYesOkay()`, `IsRetryContinue()`, `IsNoCancelClose()`, or extract `INFOBOX_ANSW(r)` / `INFOBOX_MODE(r)`.

### Local patch guidance

Before an approved vendored-library change, consult the [Lexilla patch registry](../../lexilla/np3_patches/README.md) and relevant Scintilla records: [DirectWrite font resolution](../../scintilla/np3_patches/001_directwrite_font_resolution.md), [font weight/style enums](../../scintilla/np3_patches/002_fontweight_fontstyle_enums.md), and [mouse-pointer scope](../../scintilla/np3_patches/003_mousevanish_cursor_scope.md). Verify each against current sources; these records are preservation guidance, not a complete or freshly certified patch inventory.

A patch made only in a generated Scintilla header, not in `Scintilla.iface`, is lost when the generator scripts run; [`RegenerateFromIface.cmd`](../../scintilla/scripts/RegenerateFromIface.cmd) lists the affected patches and why `LexGen.cmd` is not usable in this tree.

### Find/Replace dialog text limits

- `CB_LIMITTEXT` (`FNDRPL_BUFFER`) does not apply to `WM_SETTEXT`; bound text before calling `ComboBox_SetText*`, or an oversized value freezes the single-line combo edit (see the `bFindReplCopySelOrClip` block in `EditFindReplaceDlgProc`, `src\FindReplace.cpp`).
- `ComboBox_SetText*` fires `CBN_EDITCHANGE` synchronously; reset one-shot flags before calling it.
- `_FindInTarget` has an 8192-byte `chFind` buffer; a longer pattern makes `WideCharToMultiByte` fail (`len` = -1) and Scintilla reports "not found".

### Find/Replace dialog placement

- For live recreation, capture the old screen rectangle and restore against its monitor. [`SetDlgPos`](../../src/Dialogs.cpp#L6166) is for owner-relative settings and clamps to the owner's monitor; [`_RestoreFindReplaceDlgPosition`](../../src/FindReplace.cpp#L830) uses the old rectangle's monitor and fits the dialog again after any DPI resize.
