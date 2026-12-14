# Open Questions

When to read: Unverified findings / what would verify them

Holding area for findings that are **not yet verified enough** for a topic page. Nothing here is authoritative; do not act on an entry without checking the code. Promote verified entries into the relevant page and delete them here; delete entries that turn out to be wrong.

## Open findings

Add one bullet per finding: `- <area/file>: <observation> — <what would verify it> (<YYYY-MM-DD>)`.

- `src\Edit.cpp` `EditMarkAll` (whole-word check): replacing the delimiter loop with `SCI_ISRANGEWORD` looks stricter, because the range must also sit on word boundaries. A selection inside a longer word (for example `foo` in `foo_bar`) would stop marking whole-word `foo` occurrences elsewhere — read `Document::IsWordAt` and compare with `DelimChars` / `DelimCharsAccel` behaviour before changing (2026-10-29).
- `src\Edit.cpp` whole-range replacements (`EditCompressBlanks`, `EditTabsToSpaces`, `EditSpacesToTabs`, `EditJoinLinesEx`, `EditWrapToColumnEx`, case functions): using `SCI_REPLACETARGETMINIMAL` unconditionally would keep markers/indicators on the unchanged prefix and suffix; cost and behaviour change not measured. First check in `scintilla\src\Document.cxx` / `CellBuffer.cxx` whether it only trims a common prefix and suffix or does a real diff, since marker preservation in the middle of the range depends on it; then test on a document with bookmarks (2026-10-29).
- `src\Edit.cpp` `EditMarkAll(bMultiSel)`: one `AddSelection` per match, while `EditSelectionMultiSelectAll` uses `SCI_MULTIPLESELECTADDEACH`; converging needs `iSelectionMarkNumber` / `iMarkOccurrencesCount` derived afterwards (2026-10-29).
- `src\Edit.cpp` `EditWrapToColumnEx`: only caller is in `src\Notepad3.cpp`; whether `SCI_LINESSPLIT` (used by `EditWrapToColumn`) can replace it depends on its delimiter and tab handling — compare behaviour first (2026-10-29).
- `src\Edit.cpp` `EditHasTrailingBlanks`: three messages per line; a `SCI_SEARCHINTARGET` regex for `[ \t]$` might be faster — benchmark on a large file before changing (2026-10-29).
- `src\FindReplace.cpp` `_FindInTarget`: the pattern conversion is cached, while `SciCall_SetSearchFlags` and the target save/restore run on every call; the gain from splitting those into a prepare and an iterate step was not measured (2026-10-30).
- `src\Edit.cpp` Scintilla-API audit, second pass (2026-10-30): read the find/replace functions, `EditSortLines`, clipboard, `EditConvertText`, URL, Base64 and hex tools and `EditModifyNumber`. No further Scintilla message replaces home-grown code there (there is no Scintilla replace-all, recode, locale sort or wildcard search). Not read: the dialog procedures (`EditFindReplaceDlgProc` and the later `*DlgProc` functions).
- `src\Dialogs.cpp` `SetBitmapControl`: for a bitmap with alpha pixels the static control displays a copy ([`STM_SETIMAGE`](https://learn.microsoft.com/en-us/windows/win32/controls/stm-setimage)); the function assumes `STM_GETIMAGE` then returns the copy and deletes the original. If it returns the original, the original leaks. A GUI probe that sets a 32-bit bitmap with alpha pixels and compares the returned handle would settle it (2026-12-06).
- `src\Config\Config.cpp` `SaveAllSettings`: the default theme's styles and the file extensions were written to the INI on every exit, also with `SaveSettings=0`, while theme files are written only when settings are saved (`Style_SaveSettings` in `src\Styles.cpp`). That write is gated on `SaveSettings` (or a forced save) on the assumption that ignoring the setting was unintended; no commit states a reason. The maintainer's intent, or the commit that added the style write to `SaveAllSettings`, would verify it (2026-12-10).
