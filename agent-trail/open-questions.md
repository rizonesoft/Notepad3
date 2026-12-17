# Open Questions

When to read: Unverified findings / what would verify them

Holding area for findings that are **not yet verified enough** for a topic page. Nothing here is authoritative; do not act on an entry without checking the code. Promote verified entries into the relevant page and delete them here; delete entries that turn out to be wrong.

## Open findings

Add one bullet per finding: `- <area/file>: <observation> — <what would verify it> (<YYYY-MM-DD>)`.

- `src\Edit.cpp` `EditMarkAll` (whole-word check): replacing the delimiter loop with `SCI_ISRANGEWORD` looks stricter, because the range must also sit on word boundaries. A selection inside a longer word (for example `foo` in `foo_bar`) would stop marking whole-word `foo` occurrences elsewhere — read `Document::IsWordAt` and compare with `DelimChars` / `DelimCharsAccel` behaviour before changing (2026-10-29).
- `src\Dialogs.cpp` `SetBitmapControl`: for a bitmap with alpha pixels the static control displays a copy ([`STM_SETIMAGE`](https://learn.microsoft.com/en-us/windows/win32/controls/stm-setimage)); the function assumes `STM_GETIMAGE` then returns the copy and deletes the original. If it returns the original, the original leaks. A GUI probe that sets a 32-bit bitmap with alpha pixels and compares the returned handle would settle it (2026-12-06).
- `src\Config\Config.cpp` `SaveAllSettings`: the default theme's styles and the file extensions were written to the INI on every exit, also with `SaveSettings=0`, while theme files are written only when settings are saved (`Style_SaveSettings` in `src\Styles.cpp`). That write is gated on `SaveSettings` (or a forced save) on the assumption that ignoring the setting was unintended; no commit states a reason. The maintainer's intent, or the commit that added the style write to `SaveAllSettings`, would verify it (2026-12-10).
