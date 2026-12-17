---
status: agent-observed
verified-at: 3e0cad23462f6abdd88055632009f487ff35e003
owner: "@RaiKoHoff"
anchors:
  - path: src/PathLib.cpp
    symbol: _LongPathPrefix
  - path: src/PathLib.cpp
    symbol: _CallWithLongPath
  - path: src/PathLib.cpp
    symbol: _FilesystemPath
  - path: src/PathLib.cpp
    symbol: Path_ListFilesText
  - path: src/PathLib.cpp
    symbol: Path_QueryAttributesPath
  - path: src/PathLib.cpp
    symbol: Path_CreateDirectoryExPath
  - path: src/PathLib.cpp
    symbol: Path_ReplaceFilePath
  - path: src/PathLib.cpp
    symbol: Path_MoveFileExPath
  - path: src/Config/Config.cpp
    symbol: CreateIniFile
  - path: src/Notepad3.cpp
    symbol: Path_CreateDirectoryExPath
---

# Long Paths and Win32 Wrappers

When to read: Any Win32 or `<filesystem>` file/path call on path text

Evidence scope: code inspection of long-path prefix conditions and two-path wrapper limitations; the `Path_CreateDirectoryExPath` result contract is additionally exercised by `test\test_regression\TestCreateDirectory.ps1` (agent-run at the commit above, on the real file system; paths beyond 248 characters with a forced `\\?\` prefix). The wrapper table is navigation, not a separately tested API guarantee. The Shell-call bullet rests on the probe recorded in `minipath\plans\minipath-longpath-migration.md`, not repeated. Human review is pending.

Do not call Win32 file APIs directly with path text. Use the PathLib wrappers, which conditionally apply the `\\?\` prefix when long paths are not enabled and the path is at least 260 characters. They first resolve the path with `GetFullPathNameW` (`/`, `.`, `..`, relative paths), which the prefix would otherwise turn off; a failed resolution leaves the path unprefixed (`_LongPathPrefix`).

| Wrapper | Win32 API |
|---|---|
| `Path_CreateFilePath` | `CreateFileW` |
| `Path_DeleteFilePath` | `DeleteFileW` |
| `Path_GetFileAttributes[Ex]Path` | `GetFileAttributes[Ex]W` |
| `Path_QueryAttributesPath` | `GetFileAttributesExW`, telling a missing path from a failed query |
| `Path_SetFileAttributesPath` | `SetFileAttributesW` |
| `Path_ReplaceFilePath` | `ReplaceFileW` |
| `Path_MoveFileExPath` | `MoveFileExW` |
| `Path_CopyFilePath` | `CopyFileW` |
| `Path_ListFilesText` | `std::filesystem::directory_iterator`, file names only; a failure keeps the names listed before it |
| `Path_CreateDirectoryExPath` | `std::filesystem::create_directories` |
| `IsExistingFile` / `IsExistingDirectory` on `Path_GetFileAttributesPath` | `GetFileAttributesW` plus a type check |

- `Path_CreateFilePath()` preserves the `CreateFileW` last-error value across temporary-path cleanup, including the success status used by `CREATE_ALWAYS` and `OPEN_ALWAYS` to distinguish an existing file from a newly created one ([`CreateFileW`](https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew)). `Path_MoveFileExPath()` similarly preserves the `MoveFileExW` error on failure. Capture these values before subsequent operations; injected-cleanup cases in `test\test_regression\TestCreateDirectory.cpp` cover both boundaries.
- `Path_GetFileAttributesPath()` (`INVALID_FILE_ATTRIBUTES`) and `Path_GetFileAttributesExPath()` (`false`) report a missing file and a failed query alike; `_CallWithLongPath` preserves the API's last error. `IsExistingFile`/`IsExistingDirectory` cannot tell the cases apart; use `Path_QueryAttributesPath()` where a failed query must not read as absence.
- `Path_ReplaceFilePath()` prefixes only the replaced path; its replacement string is passed through. `Path_MoveFileExPath()` prefixes only the destination; its source string is passed through. These wrappers do not make both arguments long-path safe; `Path_CopyFilePath()` prefixes both.
- `Path_CreateDirectoryExPath(path)` in `src\PathLib.cpp` creates missing parents with `std::filesystem::create_directories` and returns a real `HRESULT`: `S_OK` when created; `HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)` only when the path is an existing directory; `HRESULT_FROM_WIN32(ERROR_FILE_EXISTS)` when a file occupies the path or one of its parents; otherwise `HRESULT_FROM_WIN32(error)`. `create_directories` reports `ERROR_ALREADY_EXISTS` (183) for a file at or above the path too, so the wrapper checks the path's attributes before reporting an existing directory. "Already exists" is still a failure code: accept it with an explicit `hr == HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS)` comparison next to `FAILED(hr)`, as `src\Config\Config.cpp:CreateIniFile`, `_BuildSnapshotPath` and the directory recreation in `src\Notepad3.cpp` do. `src\Styles.cpp:_EnsureThemesDirectory` deliberately ignores the result.
- `test\test_regression\TestCreateDirectory.ps1` compiles the production wrapper and those three callers against the real file system (created, existing directory, conflicting file, path failures) and injects raw statuses such as access denied; see [Windows build and test](../build-and-test/windows-build-and-test.md).
- MSVC's `<filesystem>` passes paths unprefixed and, with the long-path setting off, directory creation fails from 248 characters (`MAX_PATH` − 12): pass paths through `_FilesystemPath`, which prefixes from 248. `create_directories` returns `false` without an error for a path with a trailing separator, so `Path_CreateDirectoryExPath` drops it first (`TestCreateDirectory.cpp`).
- Shell calls in a `longPathAware` process with a directory over `MAX_PATH`: `SHGetPathFromIDListW` fails (it needs a `MAX_PATH` buffer) while `SHGetPathFromIDListEx` works; `SHGetNewLinkInfo` returns TRUE but only a bare name with an empty counter (`d.txt - Shortcut ().lnk`), also with `SHGNLI_NOUNIQUE`. MiniPath reads PIDLs through `SHGetPathFromIDListEx` (`DirList_GetLongPathName`, `minipath\src\Dlapi.cpp`) and numbers link names itself for a long directory (`NewLinkFileName`, `minipath\src\Helpers.cpp`); the probe is decision 2 in `minipath\plans\minipath-longpath-migration.md`.

Path text rules (comparison, canonicalization, normalization) are in [PathLib path text](pathlib.md).
