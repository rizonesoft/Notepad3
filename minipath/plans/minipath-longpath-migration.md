# MiniPath: Long Path Support

## Goal

MiniPath, Notepad3's companion file browser (`Ctrl+M`), handled paths only up to `MAX_PATH` (260 characters). Migrate its path storage and path operations to dynamic strings and long-path-aware calls, then enable `longPathAware` in `minipath\res\MiniPath.exe.manifest`.

## Current state

- **Storage:** paths, dialog fields, the MRU and the command-line arguments are `std::wstring`. `MAX_PATH` appears in `minipath.cpp` (7), `Helpers.cpp` (6), `Dialogs.cpp` (4), `Dlapi.cpp` (4) and `Config.cpp` (2): the start capacity of `ReadRequiredSizeText`, a bounded value (display text, a file name, the Windows and system directories) or a comment.
- **Path operations:** PathLib's `Path_*Text` functions build paths; the shlwapi queries left (`PathFileExists`, `PathIsDirectory`, `PathIsRelative`, `PathIsRoot`, `PathIsSameRoot`, `PathMatchSpec`, `PathFindFileName`, `PathFindExtension`) handle a 370-character path in a long-path-aware process (probe, decision 2).
- **Manifest:** `longPathAware` is on; the runtime check of phase 6 is open.

## Model in Notepad3

- Paths are `std::wstring`. [`src\PathLib.h`](../../src/PathLib.h) provides the text-based path API (`Path_*Text` and the `*Path` Win32 wrappers that add the long-path prefix through `_CallWithLongPath`); [PathLib](../../agent-trail/domain/pathlib.md) documents its contracts.
- Notepad3's `DLITEM` takes caller-owned `wchar_t*` buffers sized `PATHLONG_MAX_CCH` (`src\Dlapi.h`) instead of embedded arrays.
- Win32 calls that fill a buffer follow resize, call, and reconcile to the returned length, with insufficient-buffer retries; text parameters follow the [NULL/empty rule](../../agent-trail/architecture/codebase-and-conventions.md#coding-conventions).

## Decisions before implementation

1. **Share PathLib or not.** Linking `src\PathLib.cpp` into MiniPath gives the tested long-path layer. What it needs from Notepad3's headers, and the recommendation to share it, are in the [MiniPath C++ migration](../../plans/archive/cpp-migration-done.md#pathlib-sharing) plan record.
2. **Replacements for MAX_PATH-bound Shell calls:**
   - `SHGetPathFromIDListW` requires a `MAX_PATH` buffer; `SHGetPathFromIDListEx` takes a length.
   - `SHGetSpecialFolderLocation` becomes `SHGetKnownFolderIDList` or `SHGetKnownFolderPath`.
   - `SHFileOperation` against `IFileOperation`.
   - A probe with the `longPathAware` manifest and `LongPathsEnabled=1` on a 370-character directory: `SHFileOperation` (copy, move, rename, delete), `IFileOperation`, `IShellFolder::ParseDisplayName`, folder enumeration, `SHGetFileInfo`, `GetShortPathName`, `DragQueryFile` with a sized buffer and the shlwapi queries `PathFileExists`, `PathIsDirectory`, `PathIsSameRoot`, `PathMatchSpec` work, so `SHFileOperation` stays. `SHGetPathFromIDListW` fails; `SHGetPathFromIDListEx` works. `SHGetNewLinkInfo` with a directory over `MAX_PATH` succeeds but returns a bare name with an empty counter (`d.txt - Shortcut ().lnk`), also with `SHGNLI_NOUNIQUE`; a long target in a short directory is fine. Without the manifest none of them reaches the long directory.
3. **Setting values over `MAX_PATH`:** decided. INI reads into the `std::wstring` values take up to `PATHLONG_MAX_CCH - 1` characters; the dialogs' path and command fields take `PATHLONG_MAX_CCH - 1` characters and are read whole into `std::wstring`.

## Phases

Each phase builds both architectures and needs the user's linked build and manual check of the affected MiniPath features.

1. **Infrastructure:** carry out decision 1 and make PathLib (or the local helpers) available to MiniPath.
2. **Globals and settings:** done. The INI paths, the target application values and the `SETTINGS_T` path members are `std::wstring`; INI discovery, `LoadSettings`/`SaveSettings` and the launches use PathLib's `Path_AbsoluteFromAppText`/`Path_RelativeToAppText`, which replaced MiniPath's own pair.
3. **Directory list:** done. `DLITEM` owns `std::wstring` names (Notepad3's caller-owned buffers would need two `PATHLONG_MAX_CCH` buffers at each of its callers); `DirList_GetItem` reads the whole name and returns -1 when the file name fails, as in Notepad3. `DirList_GetLongPathName` and `DriveBox_GetSelDrive` return `std::wstring`.
4. **Local buffers and copies:** replace the fixed local buffers and the `lstrcpy`/`lstrcat` chains function by function, together with the shlwapi helpers they feed. `Helpers.cpp` is done: `PathGetLnkPath` (through PathLib's `Path_GetLnkPathText`, expanding variables), `PathIsLnkToDirectory` and `ExeNameFromWnd` return `std::wstring`, `SetWindowPathTitle` builds the title as one, `ExtractFirstArgument` has only its `std::wstring` form and PathLib's `Path_AppendQuotedSpaces` replaced `QuotateFilenameStr`. `minipath.cpp` is done: launches, Quick View, the save dialogs, the new window's command line, Go to Target, `DisplayPath`/`DisplayLnkFile`, the history buttons and the command-line path and filter (`lpPathArg`, `lpFilterArg`) use `std::wstring`; PathLib's `Path_ExpandEnvironment` replaced `ExpandEnvironmentStringsEx`, and `SearchPathEx` and `History_Back`/`History_Forward` return `std::wstring`. Its remaining `MAX_PATH` buffers hold a bounded value (a file name for the menu label, status text, the Windows directory). `Dialogs.cpp` is done: `GetDirectory` and `NewDirDlg` return `std::wstring`, the unused `GetDirectory2` is gone, dialog text is read whole, the `SHFileOperation` lists of Rename, Copy/Move and Open With are `std::wstring` with the second NUL, and `GetDefaultFavoritesDir` returns `std::wstring` through `SHGetKnownFolderPath`.
5. **Shell calls:** done. `DirList_GetLongPathName` reads through `SHGetPathFromIDListEx`, the drive box gets the Computer folder from `SHGetKnownFolderIDList`, `GetShortPathName` and `DragQueryFile` read sized buffers, the delete builds its `SHFileOperation` list with `FileOpList` and `DirList_Fill` parses the directory whole. `NewLinkFileName` (used by `PathCreateLnk`) takes `SHGetNewLinkInfo`'s full name, and for a long directory takes the name made for the Windows directory and numbers it ` (2)`, ` (3)` against the target directory. The unused `GetDefaultOpenWithDir` and the never-read `DLDATA::szPath` are gone.
6. **Manifest and runtime check:** `longPathAware` is on. Before it, the MRU (a 1024-character buffer), the DDE command (512 characters) and the open-with menu label (the target path copied into `MAX_PATH` before taking its file name) read whole strings; `MRU_Load` also wrote before its buffer for an entry that was a lone `"`. Open: the manual check of directories, the INI file, copy, move, rename, delete, Open With, Quick View, drag and drop and links with paths over 260 characters, and existing INI files.

## Tests

`test\test_harness\TestMiniPath.ps1` characterizes `Helpers.cpp` and `Config.cpp` (string helpers, history, MRU, INI access and discovery, settings round trip) with faked module and known-folder paths, also for PathLib; a phase that changes their results updates its checks. `TestPathLib` covers PathLib's application-relative functions. Code in `minipath.cpp`, `Dlapi.cpp` and `Dialogs.cpp` has no harness; `minipath\test\test_gui` drives the built MiniPath through INI discovery, settings, launches, navigation and file operations. Paths over 260 characters need the manual check in phase 6.
