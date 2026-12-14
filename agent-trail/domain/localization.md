# Localization

When to read: UI strings, locale resources

There are 26 locales under `language\np3_<LANG>_<COUNTRY>\`; language packs build as separate DLLs.

## Resource invariants

- File-dialog filters require a double-NUL terminator and storage that remains valid throughout the dialog call; `_ConvertFilterStrToSpec` retains pointers into that storage ([source](../../src/Dialogs.cpp#L7534-L7582), [boundary test](../../test/test_harness/TestThemeDialogs.cpp)).
- Set the thread UI language before caching strings from `LoadMUILibrary`. Loading the module alone can leave `LoadStringW` resolving the previous language. Keep `SetMuiLanguage` before the status label loads in [`LoadLanguageResources`](../../src/MuiLanguage.cpp#L474-L493).
- Pass `LoadMUILibrary` and any other DLL load an absolute path: Notepad3's default DLL search covers System32 only ([`wWinMain`](../../src/Notepad3.cpp#L1379-L1380)), so a relative path such as `lng/np3lng.dll` does not resolve against the application directory. [`LoadLanguageResources`](../../src/MuiLanguage.cpp#L452-L455) builds it with `Path_AbsoluteFromAppText`, as `_CheckLanguageDLL` does. Unverified: a runtime switch to a DLL language in a linked build.
- Every `IDS_MUI_*` in `language\common_res.h` must exist in all locale `strings_*.rc` files. A missing entry does not fail the build: `LoadLngStringW()` silently falls back to the built-in English string.
- Every `IDS_LEX_*` must exist in the corresponding locale `lexer_*.rc` files. See [Lexer development](lexer-development.md) for style-label localization.
- `.rc` files must be UTF-8 without BOM and use CRLF. Use `Build\rc_to_utf8.cmd` to strip accidental BOMs. In PowerShell use `[System.Text.UTF8Encoding]::new($false)`; in Python write `\r\n` explicitly.
- `Build\Notepad3.ini` and `Build\minipath.ini` are UTF-8 with BOM (`EF BB BF`); preserve it.
- For bulk locale edits, use the Python in the git-ignored `.venv` when available; `sed`/`perl` newline escaping is unreliable in Cygwin.

## Lazy language discovery

- Keep the full language-pack scan off the startup path: [`LoadLanguageResources`](../../src/MuiLanguage.cpp#L386-L403) probes only the preferred locale until the inventory is known. The first Settings popup or first use of preferred-locale date formatting calls [`EnsureLanguageDLLsChecked`](../../src/MuiLanguage.cpp#L328-L346), which caches the inventory and disables that date-format option if no additional pack exists. Keep the date-format call independent of the menu so shortcuts work before Settings opens ([date formatting](../../src/Edit.cpp#L2960-L2964)).
- Keep `IDM_SET_TABSASSPACES` first in every localized Settings menu. [`InitLanguageMenu`](../../src/MuiLanguage.cpp#L519-L557) uses it to recognize an unpopulated popup; insertion moves it down, preventing duplicates on later opens. Set the active-language and date-format checkmarks during insertion: [`WM_INITMENUPOPUP`](../../src/Notepad3.cpp#L2707-L2712) runs after the usual `WM_INITMENU` update. See the [English menu resource](../../language/np3_en_us/menu_en_us.rc#L477-L479).

## Adding a UI string

1. Define `IDS_MUI_XXX` in `language\common_res.h` with a free ID next to related entries; the IDs are grouped by feature, not by message kind.
2. Add the English string to `language\np3_en_us\strings_en_us.rc`.
3. Add the same English text as a placeholder to the other 25 locale string files.
4. Display it with `InfoBoxLng()` and check results with `IsYesOkay()` or the appropriate dialog-result helper. Beep through `SimpleBeep()` / `AttentionBeep()`, which honour `Settings.MuteMessageBeep`; a direct `MessageBeep()` ignores it.
