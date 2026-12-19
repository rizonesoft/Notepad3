---
status: agent-observed
verified-at: 3e0cad23462f6abdd88055632009f487ff35e003
owner: "@RaiKoHoff"
anchors:
  - path: src/PathLib.cpp
    symbol: Path_StrgComparePathText
  - path: src/PathLib.cpp
    symbol: Path_NormalizeText
---

# PathLib Path Text

When to read: Comparing, canonicalizing, normalizing or appending path text, or the cached directories

Evidence scope: code inspection of comparison normalization and empty inputs. Human review is pending.

Win32 and `<filesystem>` calls on path text follow [Long paths and Win32 wrappers](long-paths.md).

`src\PathLib.h` and `src\PathLib.cpp` include no Notepad3 header, because `minipath\minipath.vcxproj` compiles `PathLib.cpp` as well. Code that uses `TypeDefs.h` names (`SETTINGS_T`, `MAX_PATH_EXPLICIT`) or `<strsafe.h>` includes them itself, test harnesses too.

Shell's [`StrRetToBufW`](https://learn.microsoft.com/en-us/windows/win32/api/shlwapi/nf-shlwapi-strrettobufw) truncates names that do not fit; a successful conversion does not by itself establish a complete path. `src\Dlapi.cpp:IL_GetDisplayName` uses this API for selected filenames.

- Compare nonempty paths with `Path_StrgComparePathText()` (`src\PathLib.cpp`): it normalizes only when `normalize` is true, then uses locale-independent, case-insensitive `CompareStringOrdinal`. Empty inputs are special: an empty first path returns `-1`, otherwise an empty second path returns `+1`; two empty paths do not compare equal. With `normalize`, both copies are normalized first, best-effort as below, and two names of one existing file (hard link, short name, mapped drive and its UNC path) compare equal through `Path_IsSameFileText` (`std::filesystem::equivalent`); a missing path falls back to the text result. For raw wide strings, prefer `CompareStringOrdinal(s1, -1, s2, -1, TRUE)` to retain ordinal rather than locale-dependent comparison. Never compare paths with `StrCmpIW` (`StringCchCompareXI`): it is linguistic and ignores characters such as the soft hyphen, so it can equate two different file names; `Path_IsPrefixText`, `Path_RelativePathToText` and the MRU lookup use the ordinal rule.
- Canonicalization (`Path_CanonicalizeText`, `Path_NormalizeText`, `Path_IsPrefixText`) stops `..` at the drive or share root, as `GetFullPathNameW` does; `Path_IsPrefixText` matches whole path components only (`C:\folder` is not a prefix of `C:\folder2`). See the `canonicalCases` and `prefixCases` tables in `test\test_unit\pathlib\TestPathText.cpp`.
- `Path_RelativeToAppText` leaves a relative path unchanged: its folder and application-directory conversions apply only to absolute paths. Resolve an application-relative path with `Path_AbsoluteFromAppText` (relative INI rows in `test\test_unit\config\TestIniLookup.cpp`). Its relative form, from `Path_RelativePathToText`, has no leading `.\` (`fav`, not shlwapi's `.\fav`) and ends a target passed as a directory with `\`, so a file path passed with `sourceIsFile` false gains a trailing separator (Quick View round trip in `test\test_unit\minipath\TestSettings.cpp`).
- `Path_IsRelativePath` is true for drive-relative (`C:x`) and root-relative (`\x`) paths, and `Path_AppendText` joins like `std::filesystem::path`'s slash operator: a fully qualified `more` (drive root, UNC, `\\?\`) replaces the base, a root-relative `more` takes the base's root, and a drive-relative `more` replaces the base unless it names the base's drive (append rows in `test\test_unit\pathlib\TestPathText.cpp`).
- `Path_GetCurrentDirectoryText` returns the launch directory, not the process's: its cache is filled before `wWinMain` changes the current directory to the application directory (`src\Notepad3.cpp:_InitializeStartupDirectories`). The `%CSIDL:*%` folder fallbacks read the cached current and application directories; a test that injects `GetCurrentDirectoryW` or `GetModuleFileNameW` faults must call `Path_ReleaseCaches()` first, or the faults are never reached.
- `Path_NormalizeText` is best-effort and returns nothing: a failed expansion, canonicalization, long-path, shortcut or final-path step logs and continues with the path so far ([declaration](../../src/PathLib.h#L34-L38)). Only with `resolveUNC` (`ResolveToUNCPaths`, off by default) does the final-path step resolve a mapped drive letter, to the namespace UNC path of `FILE_NAME_OPENED`. Do not replace that step with `std::filesystem::canonical` or `weakly_canonical`: on a DFS-mapped drive they return the physical file server, and `weakly_canonical` leaves a missing file on a mapped drive unresolved.
- `Path_ResolveShortcutText` checks the `.lnk` extension and validates the link with `Path_GetLnkPathText(link, nullptr)`; a failed validation leaves the path unchanged and cannot distinguish an invalid link from a Shell failure. A successful validation does not guarantee that the following target extraction succeeds ([`Path_GetLnkPathText`](../../src/PathLib.cpp), with mocked Shell cases in `test\test_unit\pathlib\TestPathShell.cpp`).
