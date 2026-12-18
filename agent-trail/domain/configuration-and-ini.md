---
status: agent-observed
verified-at: 3e0cad23462f6abdd88055632009f487ff35e003
owner: "@RaiKoHoff"
anchors:
  - path: src/Config/Config.cpp
    symbol: _HandleIniFileRedirect
  - path: src/Config/Config.cpp
    symbol: FindIniFile
  - path: src/Config/Config.cpp
    symbol: bCurrentEncUTF8
  - path: src/Encoding.cpp
    symbol: Encoding_MapIniSetting
  - path: src/Notepad3.cpp
    symbol: wWinMain
  - path: src/Config/Config.cpp
    symbol: CmdSaveSettingsNow
  - path: src/Config/Config.cpp
    symbol: _IsLoadOnlyIniFile
  - path: src/Config/IniFile.cpp
    symbol: _SaveIniFile
  - path: src/Config/Config.cpp
    symbol: SaveAllSettings
  - path: src/MuiLanguage.cpp
    symbol: SetMuiLanguage
  - path: src/Styles.cpp
    symbol: Style_ToIniSection
---

# Configuration and INI

When to read: INI settings, persistence

Evidence scope: code inspection of redirect creation/depth/fallback, initialization, from-scratch state, conditional lexer ordering/pruning, encoding-setting mapping, and encoding-dependent save defaults at the commit above. Other entries are existing guidance to verify when used; this pilot does not certify the whole page. Human review is pending.

- `FindIniFile()` in `src\Config\Config.cpp` searches beside the executable when no explicit INI path is supplied. The application uses defaults if there is no INI; the user can create one with "Save Settings Now".
- Admin redirect: `Notepad3.ini=<path>` in `[Notepad3]` redirects to a per-user path (up to two levels). In `src\Config\Config.cpp`, `FindIniFile()` limits `_HandleIniFileRedirect()` to two levels and follows it only for the INI it discovers itself, never for one given with `/f`; a relative target (after environment expansion) resolves against the executable's folder, not the redirecting INI's; missing targets are created with `CreateIniFile()`. Before that, a target that does not exist is looked up by its file name in `%APPDATA%\Rizonesoft\Notepad3` and the user profile (`_CheckAndSetIniFile`), as discovery is, so a redirect target named `Notepad3.ini` can bind to an existing per-user INI: test fixtures use a unique target name. Each redirecting INI can supply `Settings2.DefaultDirectory`, with later values overriding earlier ones. If target creation fails, its path is retained in `Paths.IniFileDefault` and the redirecting INI is load-only: `_IsLoadOnlyIniFile()` makes `CanAccessPath(..., GENERIC_WRITE)` false for it, so `Globals.bCanSaveIniFile` is false and nothing is saved into it. That holds only for writers that check the flag: a direct `IniFileSet*` or `IniFileDelete` on `Paths.IniFile` must test `Globals.bCanSaveIniFile` first. An INI given with `/f` is never redirected and is writable, so `RelaunchElevated` (`src\Notepad3.cpp`) and `_PrepareNewWindowArguments` (`src\Dialogs.cpp`) pass no `/f` while `IsLoadOnlyIniFile()` holds: the child rediscovers the INI and follows the redirect. `CmdSaveSettingsNow()` creates the retained target whenever one is set (no INI or a load-only INI), asks before overwriting a target that has content (a No keeps the session load-only), and after the switch moves the save mutex (`InitIniFileSaveMutex()`) and the standard theme (`Style_UpdateStdThemeFile()`) to it. The redirect-failure sequence is characterized with stubbed persistence in `test\test_harness\TestIniFallback.cpp`.
- `Paths.IniFile` (`std::wstring`) identifies the active INI: empty means no settings file; `/f0` sets `Globals.CmdLnFlag_NoIniFile`, which makes `FindIniFile` and `TestIniFile` skip discovery. `Globals.bCanSaveIniFile` tracks save eligibility. `Paths.IniFileDefault` retains a fallback creation target.
- A relative `/f` argument resolves against `Paths.WorkingDirectory` (the launch directory), like a file argument; `/fx` resolves it against the module directory. See `_PrepareIniFileArgument` in `src\Notepad3.cpp` and `test\test_harness\TestStartupPaths.cpp`. MiniPath follows the same rule, and a path given with `/f` skips the executable / `%APPDATA%` / profile search that its discovery and redirects use (`FindIniFile` in `minipath\src\Config.cpp`, `ParseCommandLine` in `minipath\src\minipath.cpp`, `test\test_unit\minipath\TestIniDiscovery.cpp`).
- The INI-cache, `IniSection*` and `IniFile*` APIs are in `src\Config\IniFile.h`, shared with MiniPath; each program defines `ReportIniFileError`, which shows a failed INI access. The `IniSection*` setters only change the cache; the disk write happens in the outermost `CloseSettingsFile()`. Every INI write of both programs goes through `_SaveIniFile()` in `src\Config\IniFile.cpp` (`SaveIniFileCache`, `_UpdateIniFile`), which leaves the previous content after a failed write; `test\test_unit\minipath\TestIniFile.cpp` injects the failures. `CreateIniFile` and `CanAccessPath` take `LPCWSTR` with C++ linkage in `src\Config\Config.h`. `FindIniFile()` and `TestIniFile()` return whether the INI was found or is present; a missing INI is not an error. Redirect and fallback cases are characterized in `test\test_harness\TestIniFallback.cpp`.
- Initialization calls are in `src\Notepad3.cpp:wWinMain`: `FindIniFile()` → `TestIniFile()` → `CreateIniFile()` → `LoadSettings()`; the functions are defined in `src\Config\Config.cpp`.
- Missing `SettingsVersion` defaults to `CFG_VER_CURRENT`; a new or empty INI gets current defaults.
- `bIniFileFromScratch` is set from the INI size at startup and when `CmdSaveSettingsNow()` successfully creates/opens a fallback target; it is reset in `SaveAllSettings()`. While set, `src\MuiLanguage.cpp:SetMuiLanguage` suppresses writing `PreferredLanguageLocaleName`.
- Empty lexer sections are pruned in `src\Styles.cpp:Style_ToIniSection()` via `IniSectionGetKeyCount()`. Canonical ordering is rebuilt there only when `bForceAll` or `bIniFileFromScratch` is set; `SaveAllSettings()` also rebuilds it for a from-scratch INI. Forced saves can retain default styles, so persistence is not limited to non-default styles.
- Any new `Settings2` (or other INI) parameter must be documented in both places: a commented entry under `[Settings2]` in `Build\Notepad3.ini`, and a `#### \`Name=default\`` heading plus prose in the matching topical section of `readme\config\Configuration.md`.

## Save/load macros

- `Encoding_MapIniSetting` is asymmetric: CPI constants do not equal INI values. `Encoding_MapIniSetting(true, val)` maps INI→CPI for loading; `false` maps CPI→INI for saving. Passing CPI with `bLoad=true` produces incorrect results; see `MRU_Save()` for the save pattern.
- Defaults that depend on `DefaultEncoding` (for example, `SkipANSICodePageDetection` and `LoadASCIIasUTF8`) must be recalculated in `_SaveSettings()` before `SAVE_SETTING` runs. See the `bCurrentEncUTF8` block.
- `LoadSettings()` runs before the dark-mode probe in `wWinMain` (`src\Notepad3.cpp`, `SetDarkMode(true)`), so `IsSettingDarkMode()` is false while settings load. A default that depends on dark mode is applied after the probe, as `ApplyPrintColorModeDefault()` does for `PrintColorMode`.
- A `[Settings]` key is written once in `LoadSettings()` and once in `_SaveSettings()`. After adding or changing one, run `pwsh -NoProfile -File Build\scripts\Test-SettingsDrift.ps1` ([script](../../Build/scripts/Test-SettingsDrift.ps1)): it exits 1 when a key or a `SETTINGS_T` member appears in only one of the two functions, or when only one of them maps a key as an encoding. `LOAD_SETTING` and `SAVE_SETTING` store a value by its member type (`bool`, `int` or an enumeration), so changing a member's type changes its INI format. It does not cover `[Settings2]` or the style sections.
