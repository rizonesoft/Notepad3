# Scintilla API Usage Notes

When to read: Scintilla message replacements, zoom call-tip positioning, or Scintilla upgrades

Constraints for first-party Scintilla calls and native zoom call-tip positioning. Wrapper rules are in [Codebase and conventions](codebase-and-conventions.md).

## Direct-call alternatives

- `SciCall` never throws: [`ScintillaWin::WndProc`](../../scintilla/win32/ScintillaWin.cxx#L2582-L2587) catches every exception, including `std::bad_alloc`, and records it in the sticky status (`Sci_IsStatusFailure` in `src\SciCall.h`); a `try` around a `SciCall` catches nothing. The main message loop reports a failure status once and clears it (`_ReportEditFailure` in `src\Notepad3.cpp`, called after `GetMessage` in `wWinMain`); `EditLoadFile` reports and clears its own. A command that checks and reports the status itself reports the failure twice. `g_hndlScintilla` (set once in `src\SciCall.h`) is never reset: after the edit window's `WM_NCDESTROY` deletes the Scintilla object, a direct `SciCall_*` uses freed memory, so code that can run after the main window is destroyed checks `IsWindow(Globals.hwndEdit)` first (the main loop's status report does).
- `ScintillaCall` is not a drop-in replacement for `SciCall`: its [implementation](../../scintilla/call/ScintillaCall.cxx#L35-L43) throws `Scintilla::Failure` for error statuses, while the application's [search handling](../../src/FindReplace.cpp#L764-L778) explicitly clears and checks sticky regex warnings. Warnings are not thrown by `ScintillaCall`. Its implementation is not a compile item in the current [Scintilla](../../scintilla/Scintilla.vcxproj) or [Notepad3](../../src/Notepad3.vcxproj) project.
- Adopting it means catching `Scintilla::Failure` at every window and dialog procedure that reaches a call: C++ exceptions must not propagate through Win32 callback frames, and [`MainWndProc`](../../src/Notepad3.cpp#L2597-L2599) has no handler.
- On x86, do not cast the locally exported `Scintilla_DirectStatusFunction` to `Scintilla::FunctionDirect`: the [export](../../scintilla/win32/ScintillaWin.cxx#L4188-L4193) uses `SCI_METHOD` (`__stdcall`), whereas the [class pointer type](../../scintilla/include/ScintillaCall.h#L25) uses the default calling convention. If evaluating the class, obtain the matching function through [`SCI_GETDIRECTSTATUSFUNCTION`](../../scintilla/win32/ScintillaWin.cxx#L2272-L2279) instead, and respect its [window-thread requirement](../../scintilla/win32/ScintillaWin.cxx#L4158-L4165).

## Wrapper consistency

- After changing `scintilla\include\Scintilla.iface` or a `DeclareSciCall*` line in `src\SciCall.h`, run [`check_scicall.py`](../../Build/scripts/check_scicall.py) (also step 3 of [`RegenerateFromIface.cmd`](../../scintilla/scripts/RegenerateFromIface.cmd)). It exits 1 when a wrapper's wParam/lParam slots or void return differ from the iface, or when a wrapper's message is not in the iface; the compiler catches neither, because the macros cast every argument.

## Reading document text

- Prefer one `SciCall_GetRangePointer(start, len)` per line or range over a `SciCall_GetCharAt` loop (one message per byte). The pointer is valid only until the next document modification; reacquire it after any edit.
- Byte-wise scanning for ASCII characters is safe in UTF-8 (`SciCall_GetCodePage() == SC_CP_UTF8`), because multi-byte sequences consist of bytes >= 0x80. For other code pages (DBCS trail bytes can equal `[`, `]`, `{`, `}`), step with `SciCall_PositionBefore/After`.

## Pitfalls of specific messages

| Message | Behaviour to respect |
|---|---|
| `SCI_GETTEXT` | For a non-null output buffer, `wParam` limits the bytes copied and Scintilla also writes a NUL terminator. Allocate space for the copied bytes plus one ([`Editor.cxx`](../../scintilla/src/Editor.cxx#L6293-L6300)). |
| `SCI_POSITIONRELATIVE` | Clamped to `[0, Length]` in `scintilla\src\Editor.cxx`. An offset past the document end returns **0**, not the end. Compare the result with the start position before using it as a limit (see `EditGetExcerpt`). |
| `SCI_FINDCOLUMN` | Returns the position before a tab that spans the requested column ([`Document::FindColumn`](../../scintilla/src/Document.cxx#L1892-L1895)). `column - SciCall_GetColumn(pos)` is therefore positive inside a line too; it is virtual space only when `pos` is the line end (see the rectangle restore in `EditSortLines`). |
| `SCI_SETLINEINDENTATION` | Does nothing when the requested indentation width equals the current one (`Document::SetLineIndentation`, `scintilla\src\Document.cxx`). It cannot convert tabs to spaces (or back) at the same width. |
| `SCI_MARKERNEXT` / `SCI_MARKERPREVIOUS` | Do not see change-history markers (21-24); `_MarkerNext` / `_MarkerPrevious` in `src\Edit.cpp` scan linearly for them. |
| `SCI_AUTOCSETORDER` | Keep `SC_ORDER_PERFORMSORT` (`src\Notepad3.cpp`): `AutoComplete::Select` binary-searches the list with an ASCII-only upper-case fold on signed bytes, the comparison Scintilla's own sorter uses ([sorter](../../scintilla/src/AutoComplete.cxx#L157-L162), [search](../../scintilla/src/AutoComplete.cxx#L261)); a `SC_ORDER_PRESORTED` list must reproduce it, and a linguistic order does not. A root that differs from a word only in non-ASCII case gets no popup. |

## Native zoom call-tip discovery

- Preserve the combined discovery checks in `_FindZoomCallTip` / `_PositionZoomCallTip`: enumerate the current thread's windows, match the editor's top-level owner (`GA_ROOT`), require class `CallTip`, and compare window extra bytes at offset zero with the nonzero `SciCall_GetDirectPointer()`. Windows promotes the child editor's popup owner to its top-level window; owner matching alone cannot distinguish editors sharing that window (both in `src\Notepad3.cpp`).
- Never cache the popup HWND across cancellation. `CallTip::CallTipCancel` destroys the native window; rediscover it after showing the next tip ([lifetime](../../scintilla/src/CallTip.cxx#L312-L317)).
- Revalidate this contract when upgrading Scintilla: the class and instance-pointer storage are vendored Win32 internals, not a public popup-HWND API. `ScintillaWin::CTWndProc` stores the instance via `SetWindowPointer`, whose offset-zero storage must still agree with `SCI_GETDIRECTPOINTER` ([creation](../../scintilla/win32/ScintillaWin.cxx#L4134-L4147), [storage](../../scintilla/win32/PlatWin.cxx#L78-L84), [direct pointer](../../scintilla/win32/ScintillaWin.cxx#L2278-L2279)).

Ownership isolation and popup recreation are exercised by `test\test_unit\notepad3\TestZoomCallTip.cpp` using hidden Win32 windows. Those checks do not establish visible rendering or physical monitor-DPI behavior.

## Wrapped but unused

`SciCall_IsRangeWord` exists in `src\SciCall.h` but has no caller. See [open questions](../open-questions.md) before using it to replace delimiter scans.
