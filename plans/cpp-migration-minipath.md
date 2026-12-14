# MiniPath C++ migration

Continuation item 15 ([continuation plan](cpp-migration-continuation.md#15-minipath)): a read-only inventory of MiniPath's first-party sources, and the plan built on it. Vendored code stays out, as in the [migration plan's scope](cpp-migration.md#goal-and-scope); MiniPath also compiles the shared `src\DarkMode\DarkMode.cpp` and includes `src\Config\SimpleIni.h`, which are not part of this plan. Long-path support has its own plan, [MiniPath: Long Path Support](../minipath/plans/minipath-longpath-migration.md); this plan schedules it and settles its first decision.

## Inventory

Taken at `662fc3e08` over the 15 files of `minipath\src` (13,212 lines) as regular-expression counts with comments and string literals stripped. Counts are approximate; recount by symbol before a batch.

### Build and tooling

- `minipath\minipath.vcxproj` compiles C++20 with `/W4 /WX`, `/EHs` and `STRICT_TYPED_ITEMIDS`, the same as Notepad3. It builds MiniPath's six `.cpp` files plus `src\DarkMode\DarkMode.cpp`.
- `minipath\.clang-tidy` enforces the same idiom checks as `src\.clang-tidy`; `Build\scripts\Test-CppIdioms.ps1` runs it. There are no `NULL` and no `lstrcpy`, `lstrcat` or `wsprintf` calls; 222 `StringCch*` calls bound the copies.
- No harness compiles or extracts MiniPath code. `test\test_harness\TestRunDialog.cpp` and `TestPathPersistence.cpp` mention `minipath.exe` only as a string Notepad3 handles. Every MiniPath batch depends on the user's linked build and GUI check.
- DLL loading is not hardened, unlike Notepad3: there is no `SetDefaultDllDirectories` and no `/DEPENDENTLOADFLAG`, and `LoadMUILibraryW(L"lng/mplng.dll", ...)` (`minipath.cpp`) passes a relative path.
- `minipath\res\MiniPath.exe.manifest` has `longPathAware` removed, with a comment that gives the reason.

### Function-like macros (31)

- `Helpers.h` (21): `UNUSED`, `COUNTOF`, `CSTRLEN`, `StrEnd`, `StatusSetSimple`, `DlgBtnChk`, `EnableCmd`, `CheckCmd`, `Has_UTF16_BOM`, `GetLngString`, `GetLngStringA`, `SendWMCommand(Ex)`, `PostWMCommand(Ex)`, `StrIsEmpty`/`StrIsNotEmpty` (a `UNICODE` and an ANSI pair), `StrEqual` and `ThemedDialogBox`.
- `Config.cpp` (4): the INI load and save macros `GET_BOOL_VALUE_FROM_INISECTION`, `GET_INT_VALUE_FROM_INISECTION`, `SAVE_VALUE_IF_NOT_EQ_DEFAULT` and `SAVE_STRING_IF_NOT_EQ_DEFAULT`. Notepad3's counterparts are macros as well, so these stay unless the user wants a different rule for MiniPath.
- `Dlapi.h`: `_IL_Next`; `Dialogs.h`: `SetExplorerTheme`.
- `version.h` (4): `_T`, `DO_STRINGIFY` and `STRINGIFY` (also used by the resource script). They stay.
- The only C-style casts left are inside macros or a macro argument (`_IL_Next`, `StatusSetSimple`, `GetLngString((UINT)pnmh->idFrom, ...)` in `minipath.cpp`). Converting the macros removes them.

### Other C idioms

- **Constants:** 88 object-like `#define`s. The candidates for item 3's rules are the closed sets in `Dlapi.h` (`DL_*`, `DS_*`, `DLE_*`, `DLI_*`, `DL_FILTER_BUFSIZE`, defined again in `minipath.h`) and `minipath.h`'s control and timer IDs. Resource IDs, version strings, `_WIN32_WINNT` and the `WS_*` style combinations stay.
- **Enumerations:** `UseTargetApp` and `TargetAppMode` (`minipath.h`) are unscoped.
- **`BOOL`:** 307 uses and 426 `TRUE`/`FALSE`. 140 of them are in MiniPath's own headers (`Helpers.h` 47, `Config.h` 30, `minipath.h` 30, `Dlapi.h` 24, `Dialogs.h` 9): function signatures and `SETTINGS_T` members, not Win32 boundaries. Notepad3's own interfaces use `bool`; only 55 `BOOL`s are left in `src`.
- **Cross-unit globals:** about 30 `extern` declarations repeated in `.cpp` files (`g_wchIniFile`, the `flag*` variables, `szTargetApplication*`, `szDDE*`, `hwndMain`) instead of one declaration in a header. A mismatch fails at link time, since C++ mangles the type into the name.
- **Allocation:** 41 `LocalAlloc`/`GlobalAlloc` calls. Clipboard, `HDROP` and Win32 contracts (`FormatMessage`, the property-sheet dialog templates) stay. `GlobalAlloc` is used as a plain heap for `lpPathArg`, `lpFilterArg` (command line) and `DLDATA` (`Dlapi.cpp`), and `LocalAlloc` for the command-line copies `lp1`/`lp2`, the language list, the file-dialog filter spec and the `WM_COPYDATA` copy. The [size-source rule](../agent-trail/architecture/codebase-and-conventions.md#coding-conventions) decides each: a size from a constant or `MAX_PATH` takes a container, while a size from the command line or `WM_COPYDATA` stays a checked allocation.
- **SEH:** eight `__try`/`__finally` blocks (`LoadFlags`, `LoadSettings`, `SaveSettings`, the INI dialog's save in `Dialogs.cpp`, `MRU_Load`, `MRU_Save`, the toolbar-label load and the startup INI read) release or save the INI cache. MSVC rejects `__try` in a function that has objects to unwind (C2712), so these functions cannot hold a `std::wstring` until a scope guard replaces the block. The guard runs on C++ unwinding only; a `__finally` also runs during an SEH exception.
- **Comparisons:** 15 `lstrcmp`, 15 `lstrcmpi`, one `StrCmpNI` and the `StrEqual` macro, all linguistic. Under [item 17's rule](../agent-trail/architecture/codebase-and-conventions.md#coding-conventions) the filter, class-name, `.lnk`, locale, `"*?"` and `"(none)"` comparisons are identifiers (ordinal). The path comparisons (favorites directory, short-path match in `DirList_SelectItem`, history and MRU de-duplication) need the PathLib decision below.
- **Already modern:** `noexcept` on the Win32 callbacks; `std::wstring` history and MRU entries (`Helpers.h`); `std::min` in three places (seven calls still use the SDK `min`/`max` macros, item 7); C++ COM with typed PIDLs. No `[[nodiscard]]` (item 8).

### String and path code

- 203 fixed `WCHAR` arrays, 170 of them sized with `MAX_PATH`; `std::wstring` exists only in the history and MRU entries.
- 75 shlwapi `Path*` calls (`Config.cpp` 26, `Helpers.cpp` 17 plus 2 in `Helpers.h`, `minipath.cpp` 17, `Dialogs.cpp` 11, `Dlapi.cpp` 2), most of them `MAX_PATH`-bound.
- Fixed-size Win32 calls: `ExpandEnvironmentStrings` 18, `Get/SetCurrentDirectory` 16, `ShellExecute` 10, `GetModuleFileName` 9, `GetFileAttributes` 7, `SearchPath` 6, `GetShortPathName` 5, `DragQueryFile` 2. Shell calls with path limits: `SHFileOperation` 4, `SHGetPathFromIDList` 3, the deprecated `SHGetSpecialFolderLocation` 3.
- Settings dialogs read 27 `GetDlgItemText` values into fixed buffers and set 10 `EM_LIMITTEXT` limits.
- `SETTINGS_T`, `DLITEM` and the globals hold the `MAX_PATH` storage listed in the long-path plan's "Current state".

### Code shared in name with Notepad3

MiniPath keeps its own copies of functions Notepad3 has in a newer form:

- `Config.cpp`: 35 of 43 functions have Notepad3 namesakes (the `IniSection*`/`IniFile*` layer, the file locks, `FindIniFile`, `CreateIniFile`, `TestIniFile`). MiniPath returns `BOOL`, Notepad3 `bool`; both fill caller buffers.
- `Dlapi.cpp`: 17 of 30 (`DirList_*`, `IL_*`). Notepad3's `DLITEM` takes caller-owned buffers; MiniPath's embeds `MAX_PATH` arrays.
- `Helpers.cpp`: 10 (`ExtractFirstArgument`, `PrepareFilterStr`, `TrimStringW`, `StrNextTokW`, the bitmap helpers and others); `Dialogs.cpp`: 5 (Run, Open With, About).

Unverified: how far each pair has diverged. A shared implementation would need a diff of each pair; the plan below does not depend on it.

### PathLib sharing

- `src\PathLib.cpp` reads no Notepad3 global: its x64 object has no undefined first-party symbol. The UNC setting is a `resolveUNC` parameter (`Path_StrgComparePathText`, `Path_NormalizeText`), not a read of `Settings`.
- PathLib uses two names from `src\TypeDefs.h`, `MAX_PATH_EXPLICIT` and `IS_VALID_HANDLE`, plus `src\Win32Buffer.h`, and nothing from `src\Dialogs.h`. A copy of `PathLib.cpp` without `#include "Dialogs.h"`, with `PathLib.h` including `<windows.h>`, `<shlobj.h>` and `<pathcch.h>` instead of `TypeDefs.h` and only those two names supplied, compiles for x64 with `/std:c++20 /EHs /W4 /WX`.
- `PathLib.h` included `TypeDefs.h`, which pulls in `Scintilla.h` and Notepad3's type layer; M4 removed that include.

### Known behavior

- `SaveSettings` stores the favorites, Open With and Quick View paths application-relative only when MiniPath lies on another drive than Program Files: `Path_RelativeToAppText` (PathLib, shared with Notepad3) keeps every path absolute when the application directory and Program Files share a prefix, the usual installation on `C:`. User decision: intended, relative paths serve a portable installation on another drive; changing the shared rule would change Notepad3's INI files too.

## Plan

The user approved all six decisions with their recommendations and the phases below. Each batch needs the user's linked MiniPath build (Win32 and x64) and a GUI check of the features it touches. The automated part is the Release `ClCompile`, `np3symcheck.ps1 -Project minipath\minipath.vcxproj -Name mpsym` and `Test-CppIdioms.ps1`.

### Decisions

1. **PathLib: share it.** Sharing needs two Notepad3-side edits: `PathLib.h` includes the Windows headers it needs instead of `TypeDefs.h`, and `PathLib.cpp` drops the unused `Dialogs.h` and defines or includes its two `TypeDefs.h` names. MiniPath then compiles `src\PathLib.cpp` and `src\Win32Buffer.h` like `DarkMode.cpp`. The tested long-path layer and its harness cover both programs. Local helpers would be a second implementation of the same rules.
2. **`BOOL` to `bool` in MiniPath's own interfaces:** done in M1. `BOOL` remains only at Win32 and COM contracts: the `EnumWindows` callbacks and their result, `QueryContinueDrag`, the hand-declared `EnumProcessModules`, and two locals Win32 writes through a pointer (`SHGetNewLinkInfo`'s `fMustCopy`, `EnumFontsProc`'s `fFound`).
3. **Comparison rule: apply item 17's rule.** Identifiers become ordinal; this changes results only for ignorable code points and composed versus decomposed forms. Path comparisons use PathLib's ordinal comparison once decision 1 is taken.
4. **The two short-name launches: fix in phase M2.** Quote the name instead of converting it to its short name, as `LaunchTarget` does. This is a behavior change: a name with blanks on a volume without 8.3 names opens instead of splitting.
5. **DLL hardening as in Notepad3 (outside the migration):** `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)` first in `wWinMain`, `/DEPENDENTLOADFLAG:0x800`, and an absolute path for `mplng.dll`. This needs the user's language-switch GUI test.
6. **Shared INI and directory-list code: not in this plan.** Merging MiniPath's `Config.cpp` and `Dlapi.cpp` with Notepad3's needs a divergence diff first; the final review can take it up.

### Phases

- **M1, idioms without behavior change:** done. The function-like macros are `inline` functions except `COUNTOF` and `CSTRLEN` (Notepad3 keeps `COUNTOF` and `CONSTSTRGLEN` as macros), the INI load and save macros and `version.h`'s; `UNUSED` gave way to `UNREFERENCED_PARAMETER`. `UseTargetApp` and `TargetAppMode` are `enum class : int`, cast at the INI and radio-button boundaries; `Dlapi.h`'s constants are `inline constexpr`, and `minipath.h` includes `Dlapi.h` instead of repeating `DL_FILTER_BUFSIZE`. The SDK `min`/`max` calls use `std::min`/`std::max`/`std::clamp` (`NOMINMAX` in `Config.cpp` and `minipath.cpp`); The `clampi` calls follow item 7's rule: constant bounds use `std::clamp`, the dialog placement's computed bounds `ClampAnyBounds`. The globals of `minipath.cpp` are declared once, in `minipath.h` (`g_mHistory` in `Helpers.h`, beside its type). `BOOL` became `bool` per decision 2.
- **M2, comparisons and the launch defects:** done for identifiers and the launches. Identifier comparisons keep their case sensitivity: `lstrcmp` became `wcscmp`, `lstrcmpi`/`StrCmpNI` became `StrEqualsOrdinalI`/`StrStartsWithOrdinalI` (copied from Notepad3's `Helpers.h`), and `StrEqual` is gone. The quick-view and Open With launches quote the resolved name instead of shortening it. The path comparisons followed with M4.
- **M3, SEH to scope guards:** done. `IniCacheResetGuard` and `IniCacheSaveGuard` (`Config.h`) replace the eight `__try`/`__finally` blocks, each in a block that ends where the `__finally` ran. They run on return and C++ unwinding, not during an SEH exception (user-approved).
- **M4, PathLib for MiniPath:** done. `PathLib.h` includes `<windows.h>` and `<shtypes.h>` instead of `TypeDefs.h`; `PathLib.cpp` drops `Dialogs.h` and uses `MAX_PATH` and a local `_IsValidHandle`. Two harnesses that got `<strsafe.h>`, `MAX_PATH_EXPLICIT` or `SETTINGS_T` through the old include name their headers. `minipath.vcxproj` compiles `src\PathLib.cpp`. The favorites directory, `History_Add` and the case-insensitive `MRU_Compare` use `Path_StrgComparePathText`; two empty paths no longer compare equal. `DirList_SelectItem` matches an item by file identity (`Path_IsSameFileText`: short name, hard link, mapped drive and UNC path) instead of comparing 8.3 forms.
- **M5, strings and long paths:** characterization done: `test\test_harness\TestMiniPath.ps1` compiles `Helpers.cpp` and `Config.cpp` and pins the string helpers, history, MRU, the INI cache and file functions, INI discovery and the settings load/save round trip. `minipath\test\test_gui` drives the built MiniPath (INI discovery, settings round trip, launches, navigation and file operations, languages). The long-path plan's phases 2 and 3 (globals, settings, `DLITEM`) and phases 4 to 6 are done (phase 6's manual long-path check is open); calls of `[[nodiscard]]` PathLib functions check the result or carry a `(void)` with its reason (item 8's rule). The heap buffers follow the size-source rule: those sized by a constant, a Win32 limit or a count are containers (user-approved); the `WM_COPYDATA` copy stays a checked allocation.
- **M6, hardening:** done in code: `wWinMain` calls `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)` first, every link configuration of `minipath\minipath.vcxproj` passes `/DEPENDENTLOADFLAG:0x800`, and `_LoadLanguageResources` passes `mplng.dll` as an absolute path from the application directory. Unverified until the linked build and the language GUI check.

M4 comes before M5.
