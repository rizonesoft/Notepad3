# Stage 8 assessment: RAII and the PathLib review

Plan item 8's last part ([plan](cpp-migration.md)), assessed read-only at `374c2e0f4`; nothing was built or run for it. Every finding cites the code. **Verified** means a reviewer re-read the code path; **traced** means a line-by-line model of the code produced it; anything else is reported and needs its own check before a fix. Each batch below needs the user's approval and focused tests.

## Conclusions

- **PathLib stays.** `std::filesystem` can replace none of its path-text functions without losing tested behavior: its `path::compare` and `hash_value` are case-sensitive (cppreference), its `lexically_normal` turns `a\..` into `.`, and nothing in it handles `%CSIDL:*%` tokens, quote trimming or environment expansion. MSVC's `<filesystem>` fails at 260 characters with the system long-path setting off unless given a `\\?\` path ([`std::filesystem` review](#stdfilesystem-review)). Modern Win32 is the better target for PathLib's internals: `GetFullPathNameW`, `PathAllocCanonicalize`/`PathAllocCombine` (Windows 8, so always available), and `CompareStringOrdinal`; `<filesystem>` takes directory creation and listing (S1, S2).
- **OS floor:** the headers target Windows 10 1809 (`NTDDI_VERSION=0x0A000006`, `src\Notepad3.vcxproj:249`), but the runtime gate admits any Windows 10 (`IsWindows10OrGreater`, `src\Notepad3.cpp:1398`). An API newer than 1507 needs `GetProcAddress`, as `HasOptInToRemoveMaxPathLimit` does (`src\PathLib.cpp:309-315`). `Readme.md:77` still lists Windows 8.1, which the code refuses.
- **RAII is narrowly justified only for function-local heap buffers with several exits.** The exception path is closed: all 18 functions that mix a `try` with a Win32 acquire/release pair keep the handle outside a narrow `try` (for example `src\PathLib.cpp:1753-1776`). The real defects are stale or double releases and allocation-failure leaks; most fixes are ownership corrections, not wrappers.
- **A path type is worth having later, narrowly:** a `NormalizedPath` value over `std::wstring` with one case-insensitive ordinal equality, for the keys whose comparison rules diverge today (current file, INI file, instance lookup, drop snapshots, MRU equality). Not `std::filesystem::path` storage, whose comparisons are case-sensitive.

## PathLib findings

| # | Severity | Finding | Status |
|---|---|---|---|
| P1 | High | `Path_RelativePathToText` (`src\PathLib.cpp:2250-2303`) syncs back to `from[i]` when that character is a separator even though `to[i]` is mid-component: from `C:\a\b` (a directory, so it gets a trailing `\`) to `C:\a\b2\f.txt` gives `f.txt`. `Path_RelativeToAppText` picks the folder with `Path_IsPrefixText`, which has no component boundary (`:1310-1311`; `C:\folder` vs `C:\folder2` is asserted true at `test\test_harness\TestPathLib.cpp:304`). With the defaults `RelativeFileMRU` and `PortableMyDocs` (`src\Notepad3.cpp:1064-1065`), `C:\Users\me\Documents-old\a.txt` is stored as `%CSIDL:MYDOCUMENTS%\old\a.txt` and reopens a different file; the same flow stores the toolbar bitmap and settings paths. | Fixed |
| P2 | High | `_PathCanonicalizeBuffer` (`src\PathLib.cpp:568-614`) has no root floor: `C:\a\..` → `C:` (the drive's current directory), `C:\..\x` → `x`, `\\server\share\..\x` → `\\server\x`, `\\?\C:\..\x` → `\\?\x`. Reachable from INI and command-line text through `Path_AbsoluteFromAppText`, `Path_CanonicalizeText`, `Path_AppendText` and `Path_NormalizeText`. Tests cover only in-root `..`. | Confirmed in C++ (also `C:\.` → `C:`); fixed |
| P3 | Medium | `_LongPathPrefix` (`:344-365`) checks only length, an existing prefix and `\\`, so with the opt-in off it prefixes relative, drive-relative and root-relative paths and keeps `/` and `.`/`..` segments, which `\\?\` does not process (Microsoft Learn, Maximum Path Length Limitation). `Path_NormalizeText` passes an unresolved relative search path to it (`:2103`). | Fixed |
| P4 | Medium | Comparison rules differ: `Path_StrgComparePathText` uses `CompareStringOrdinal` (`:835`); the MRU lookup uses `StrCmpIW` without normalization (`src\Config\Config.cpp:2980`); `Path_IsPrefixText` and `Path_RelativePathToText` use `_wcsnicmp`; `_PathCommonPrefixLength` uses `towupper` (`:1330`). One path can be found by one feature and missed by another. | Fixed |
| P5 | Medium | `Path_NormalizeText(realPath)` opens with `GENERIC_READ` without `FILE_FLAG_BACKUP_SEMANTICS` or `FILE_SHARE_DELETE` (`:2154-2160`), so directories never resolve to UNC and files held without read sharing are skipped; it also reads Notepad3's global `Settings.ResolveToUNCPaths` (`:2147`). | Fixed |
| P6 | Low | `Path_IsDirectoryWritablePath` probes with `GetTempFileNameW` on a prefixed directory and a `MAX_PATH` buffer (`:1806-1816`); `GetTempFileNameW` is not long-path aware, so long writable directories read as not writable, and atomic save falls back to a direct write there (`src\Edit.cpp:1557-1560`, `1676-1683`). | Fixed in PathLib; the atomic save keeps its own `GetTempFileNameW` (`src\Edit.cpp:1558`) |
| P7 | Low | `Path_CreateDirectoryExPath` uses `SHCreateDirectoryExW` (248-character limit, not covered by the opt-in) in both opt-in states (`:1561-1575`). | Fixed |
| P8 | Low | Edge cases: `Path_AppendText` appends an absolute `more` (`C:\base` + `D:\x` → `C:\base\D:\x`, `:440-444`; a decision, not necessarily a bug); `Path_FindFileNamePath(L"C:foo.txt")` is empty (`:776-781`); `Path_GetLongPathNameText` uppercases the character before the first `:` anywhere (`:1663-1667`); `_Path_GetDriveNumberText` returns negatives other than -1 (`:1416-1417`); `Path_UnExpandEnvStringsText` matches case-sensitively (`:488`). Stale comments at `src\PathLib.cpp:7`, `:66`, `:794` and a dead `pathcch` include (`src\PathLib.h:17-19`). | Fixed; the user chose that an absolute `more` replaces the base |

`Path_ExpandToolSetting`, `Path_ExpandEnvironment` and `Path_ReplaceFilePath` had no test that named them, and `Path_ExpandCommandLine` duplicated `_Path_ResolveCsidlTokensText` (`:1028-1109` vs `:945-992`) with a different quote rule; both are resolved in batch 9.

## RAII and resource findings

| # | Severity | Finding | Status |
|---|---|---|---|
| R1 | High | InfoBox: `static HBITMAP hIconBmp` (`src\Dialogs.cpp:138`) is deleted in `WM_DESTROY` but not reset (`:432-435`), so every later InfoBox passes the stale handle to `ResampleIconToBitmap`, which deletes it again (`:188` → `:7377`). A recycled GDI handle value can name an unrelated live object. On a DPI change (`:419`) the bitmap the control still holds is deleted, and `SetBitmapControl` may delete it again. | Fixed |
| R2 | High | Modify Lines dialog: `static HFONT hFontHover` (`src\Edit.cpp:6899`) is deleted in `WM_DESTROY` without a reset (`:6962-6963`) and deleted again at the next `WM_INITDIALOG` (`:6925-6927`). | Fixed |
| R3 | High | About dialog: `SetBitmapControlResample` → `ResampleImageBitmap` deletes the original bitmap when it resamples (`src\Dialogs.cpp:7515-7517`), and the caller deletes it again (`:1255`, `:1290`); without resampling the caller deletes the bitmap the control displays. `WM_DESTROY` never deletes the control's bitmap, so the copy leaks per open. | Fixed |
| R4 | Medium | The themes submenu is inserted into the menu bar (`src\Styles.cpp:617`), destroyed with it on a language switch (`src\MuiLanguage.cpp:590`), then destroyed again (`src\Styles.cpp:591-592`). | Fixed |
| R5 | Medium | The encoding list view (no `LVS_SHAREIMAGELISTS`, `language\np3_en_us\dialogs_en_us.rc:714`, `726`) destroys its image list, which the dialog also destroys (`src\Dialogs.cpp:4362`). | Fixed |
| R6 | Medium | Allocation-failure leaks of `AllocMem` buffers: `EditGetClipboardText` (`src\Edit.cpp:643-648`), `EditChar2Hex` (`:2513-2517`), the `EditSaveFile` MBCS branch (`:1805-1832`) and `_EvalTinyExpr` (`src\Notepad3.cpp:3299-3315`, also an early `return` at `:3313`). | Fixed |
| R7 | Low | Other leaks: `InfoBoxLastError` when the dialog fails before `WM_INITDIALOG` (`src\Dialogs.cpp:702-711`); the `SelectDefEncodingDlgProc` image list (`:4104-4110`); `MakeBitmapButton`'s previous image list on DPI change (`:6853-6873`); MiniPath's `pidlEntry` in `DirList_Fill` and `DriveBox_Fill` (`minipath\src\Dlapi.cpp`) and the `IDM_POP_COPYNAME` clipboard data (`minipath\src\minipath.cpp:2618-2629`). | Fixed |
| R8 | Low | `DestroyCursor`/`DestroyIcon` on shared `LoadCursor`/`LoadIcon` handles (`src\Styles.cpp:5580`, `5582`, `5638`, `5649`; `minipath\src\Helpers.cpp:60`, `70`; `minipath\src\Dialogs.cpp:2502-2504`). | Fixed |

Found while reading, outside RAII: `ReleaseFileLock` inverts its result (`src\Config\Config.cpp:245`; no caller reads it); unchecked allocations in `EditSortLines` (`src\Edit.cpp:5811`, `5871`, `5873`) and elsewhere; an unbounded `lstrcpy` into a `MAX_PATH + 2` buffer (`minipath\src\minipath.cpp:3372-3373`); `CloseClipboard` after a failed `OpenClipboard` (`src\Notepad3.cpp:5906-5908`). Unverified: whether SimpleIni's container inserts (`src\Config\SimpleIni.h:2159`, `2210`) can throw `std::bad_alloc` while `LoadIniFileCache` holds the file lock (`src\Config\Config.cpp:385-393`); an `operator new` fault injection around it would settle it.

**Keep without RAII:**
- clipboard data and its deliberate close point in `EditGetClipboardText`;
- GDI objects selected into a DC (`src\Print.cpp:437-442` deletes the DC first);
- bitmaps, image lists and menus handed to controls or the menu bar;
- the InfoBox message buffer handed to the dialog procedure;
- process- and window-lifetime handles;
- `lpData` in `EditLoadFile`, reallocated through pointer-to-pointer APIs;
- COM interfaces in `src`, where some releases deliberately precede a dialog (`src\Helpers.cpp:285-288`);
- MiniPath's `__try`/`__finally` cleanup.

The undo and notification scopes are already RAII (`src\Notepad3.h:185-221`).

**Mechanism:** for heap buffers, `std::unique_ptr<T, decltype(&FreeMem)>`, the form PathLib already uses with `CoTaskMemFree` (`src\PathLib.cpp:1050`). No COM smart pointer or scope guard: no defect calls for one.

## Recommended batches

Fixes first, ordered by value and risk; each fits one review.

1. **Stale and double GDI releases (R1, R2, R3, `MakeBitmapButton` from R7):** done. `SetBitmapControl` owns the bitmap it is given; `TestDialogResources.cpp` covers the helpers, not the dialog procedures.
2. **Relative-path storage (P1):** done; the sibling-prefix rows and the Documents-sibling round trip are in `TestPathLib.cpp` at the `Path_RelativeToAppText` level.
3. **Root floor in the canonicalizer (P2):** done; `..` and a trailing `.` stop at the root, as in `GetFullPathNameW`.
4. **Heap leaks (R6), plus the `InfoBoxLastError` leak:** done with explicit frees on the missing paths, matching the surrounding code; only `InfoBoxLastError` has a test. The four R6 functions need SciCall and clipboard fakes that no harness has.
5. **Safe long-path prefixing (P3):** done; `GetFullPathNameW` resolves the path before the prefix, and `TestLongPathPrefix` forces both opt-in states.
6. **One comparison rule (P4):** done.
7. **Ownership transfers and MiniPath (R4, R5, rest of R7, R8):** done; no harness covers these paths, so they need a GUI check.
8. **Real-path open and long directories (P5, P6, P7):** done; attribute access with backup semantics and full sharing, the UNC setting as a parameter, a self-deleting `CREATE_NEW` probe and a `CreateDirectoryW` walk. The atomic save's own `GetTempFileNameW` keeps the long-directory limit.
9. **Cleanup (P8):** done; the CSIDL expansion has one implementation, each expansion keeps its quote rule, and `Path_IsRootRelativePath` tests for one leading separator instead of a drive number.
10. **Optional `NormalizedPath`:** the `"*?"` marker in `Paths.IniFile` is replaced by `Globals.CmdLnFlag_NoIniFile`. The type itself waits for the plan's `std::filesystem` review; about eight writers would change, while the `.c_str()` and `.empty()` reads compile unchanged if the type keeps those members.

## `std::filesystem` review

Read-only review of each PathLib function against MSVC's `<filesystem>`, with disposable probes compiled by MSVC 19.52 (x64, no long-path opt-in in the probe; `RtlAreLongPathsEnabled` false). Notepad3's manifest declares `longPathAware` (`res\Notepad3.exe.manifest:21`), so with the system setting on, Win32 and `<filesystem>` both take long paths; the findings below concern the setting off.

### Probe results

- **Long paths:** unprefixed, `create_directories` fails at a 313-character path with error 206 after creating the first ten levels; `ofstream`, `copy_file` and `rename` fail below it. With a `\\?\` prefix, `create_directories`, `ofstream`, `directory_iterator`, `exists` and `remove_all` all work at 320 characters.
- **Comparison:** `path("C:\\A").compare("c:\\a")` is -1 and `==` is false; `/` and `\` compare equal. `lexically_relative("C:\\A\\x", "c:\\a")` is empty.
- **`lexically_normal`:** `a\..` gives `.`, `\\server\share\..\x` gives `\\server\x`, `\\?\C:\..\x` gives `\\?\x` (the P2 defects), `C:x\..\..` gives `C:..`; `C:\a\..` gives `C:\`.
- **Decomposition:** `root_name` of `\\?\C:\x` and `\\?\UNC\...` is `\\?`; of `\\server\share` it is `\\server`, with `share` as the file name. `extension(".hidden")` is empty (PathLib: `.hidden`). `C:foo.txt` and `C:/folder/file.txt` give `foo.txt` and `file.txt`. `is_absolute` is false for `C:x` and `\rooted`.
- **`operator/`:** `C:\base / D:\x` = `D:\x`, `/ \x` = `C:\x`, `/ D:x` = `D:x`, `/ C:x` = `C:\base\x`, `/ \\server\share\f` replaces.
- **`absolute`** matches `GetFullPathNameW` (`C:x` → `C:\x`, `\rooted` → current drive root).
- **`weakly_canonical`** resolves an existing prefix and a missing tail; for a `\\?\` input it returns the path unprefixed even beyond 260 characters.
- **`equivalent`** compares file identity: true for a hard link, a case variant, a file held without sharing and a mapped drive against its UNC path; false with `ERROR_FILE_NOT_FOUND` for a missing path.
- **`create_directories`** returns false without an error for an existing directory and error 183 both for an existing file and for a path below a file.

### Per function

| PathLib | `<filesystem>` candidate | Verdict |
|---|---|---|
| `Path_CanonicalizeText`, `_PathCanonicalizeBuffer` | `lexically_normal` | Keep: wrong root floor for UNC and `\\?\`, `a\..` → `.` |
| `Path_StrgComparePathText`, `Path_ComparePathText` | `path::compare` | Keep: case-sensitive. `equivalent` decides same-file questions (S3, done) |
| `Path_RelativePathToText`, `Path_IsPrefixText` | `lexically_relative`, iterator compare | Keep: case-sensitive |
| `Path_AppendText` | `operator/` | Same joins (S4, done), with PathLib's root parsing; still canonicalized by PathLib |
| `Path_IsRelativePath`, `Path_IsRootRelativePath` | `is_absolute`, `has_root_name` | Same model (S4, done) |
| `Path_FindFileNamePath`, `Path_FindExtensionPath`, `Path_DirectoryViewText`, `Path_RootViewText` | `filename`, `extension`, `parent_path`, `root_name` | Keep: return copies, not views into the input; `.hidden` extension and the UNC share differ, and the extension feeds lexer detection |
| `Path_CreateDirectoryExPath` | `create_directories` | Done (S1) |
| `Path_FindFirstFilePath` callers (theme scan, drop-snapshot pruning) | `directory_iterator` | Done (S2): `Path_ListFilesText` |
| `Path_NormalizeText` real-path step | `weakly_canonical` | Rejected (S5) |
| `Path_GetLongPathNameText` | `canonical` | Keep: `canonical` resolves links and junctions, `GetLongPathNameW` only short names |
| `Path_CreateFilePath`, `Path_DeleteFilePath`, `Path_MoveFileExPath`, `Path_CopyFilePath`, `Path_ReplaceFilePath`, attribute wrappers | `remove`, `rename`, `copy_file`, `status` | Keep: callers depend on the Win32 last-error contracts (`ERROR_ALREADY_EXISTS` on success, `MOVEFILE_*` flags); `ReplaceFileW` has no equivalent |
| `Path_GetCurrentDirectoryText` | `current_path` | Keep: cached by design |
| Known folders, module path, CSIDL tokens, environment expansion and unexpansion, app-relative storage, display names, quoting, shortcuts, writable probe, browse dialog | none | Keep |

A `NormalizedPath` built on `std::filesystem::path` is ruled out by the case-sensitive comparison and the `\\?\` root name; S3 covers most of its purpose for existing files.

### Suggested behavior changes

Each needs approval; S6 is the prerequisite of S1, S2 and S5. S6, S1, S2, S3 and S4 are done; S5 is rejected.

- **S6, `\\?\` for every `<filesystem>` call (done):** `_FilesystemPath` passes paths through `_LongPathPrefix` from 248 characters (`MAX_PATH - 12`, the directory limit), so `<filesystem>` works with the system setting off. No behavior change by itself.
- **S1, directory creation (done):** `Path_CreateDirectoryExPath` calls `create_directories` on the prefixed path instead of its walk. Change: a path below a file reports `HRESULT_FROM_WIN32(ERROR_FILE_EXISTS)` instead of the walk's path-not-found error; the other results stay. MSVC's `create_directories` creates a path with a trailing separator but returns `false` with no error, so the trailing separator is dropped first.
- **S2, enumeration (done):** the theme scan (`src\Styles.cpp`) and drop-snapshot pruning (`src\Notepad3.cpp`) use `directory_iterator` through `Path_ListFilesText`. Change: an enumeration failure is logged and keeps the entries listed before it instead of reading as the end of the list, and the theme scan matches the `.ini` extension exactly (the `*.ini` pattern also matched short-name aliases).
- **S3, same-file identity (done):** the reload check, single-instance lookup, drop-snapshot comparison and settings soft-lock decide "same file" with `equivalent` when both paths exist, falling back to `Path_ComparePathText` otherwise. Change: hard links, short names, case variants and junction or mapped-drive aliases are the same file whatever `ResolveToUNCPaths` says.
- **S4, the `<filesystem>` root model (done):** `Path_IsRelativePath` is true for drive-relative (`C:x`) and root-relative (`\x`) paths, and `Path_AppendText` joins like `operator/` (a root-relative fragment takes the base's root; a drive-relative fragment on another drive replaces the base). Change: those rare forms resolve correctly instead of giving `C:\base\x` for `\x` or staying unresolved for `C:x`; the manual root join in `_PrepareStartupArgument` becomes the generic one.
- **S5, real path (rejected):** `Path_NormalizeText` resolves with `weakly_canonical` instead of opening the file for `GetFinalPathNameByHandleW`. Change: a file that does not exist yet resolves its existing directories (today it stays unresolved). The result must be re-prefixed beyond 260 characters, the `resolveUNC` skip stays, and whether a mapped drive resolves to UNC is unverified. Rejected because MSVC's `weakly_canonical` (`FILE_NAME_NORMALIZED`) resolves a DFS-mapped drive to the physical file server (`\\<server>-cifs...\<volume>\...`) instead of the namespace path `FILE_NAME_OPENED` gives, and does not resolve the drive root of a missing file, so `T:\x.txt` stays `T:\x.txt`.
