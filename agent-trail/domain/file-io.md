# File I/O

When to read: `Edit.cpp` load/save, atomic save, file watching, Open/MRU dialogs

## Scintilla read-only state

Route persistent main-editor read-only changes through `UpdateDocumentReadOnlyState()` in `Notepad3.cpp`, including buffer preparation in `_PrepareDocBuffer()` (`Edit.cpp`). Directly setting Scintilla's read-only flag there can drop another active cause, such as file-attribute or saved View-only mode. Temporary programmatic unlocks must restore the prior read-only state.

## Saving

- Atomic save uses a temporary file and `ReplaceFileW`, controlled by `Settings2.AtomicFileSave`.
- `FSF_EndSession` means the save ends the editing session on the file (it sets the save point); `FileSave()` passes it for every Save and Save As.
- If temp-file setup fails, saving falls back to writing the target directly. After a successful temp-file write, replacement tries `ReplaceFileW` for an existing target or a failed attribute query, then `MoveFileExW` with replace/write-through flags; a replacement failure makes the save fail.
- On the direct-write path, `SetEndOfFile` on the `OPEN_ALWAYS` handle truncates the target: `CommitFile()` in `src\FileJob.cpp` calls it with the bytes that `EditPrepareSave()` made beforehand, or a failed conversion or allocation would empty the file.
- `Globals.dwLastError` holds the Win32 error. In `FileSave()`, check `ERROR_ACCESS_DENIED` and `ERROR_PATH_NOT_FOUND` before the generic fallback.
- An automatic save (`FSF_AutoSave`; periodic, suspend and shutdown bits of `Settings.AutoSaveOptions`) overwrites the document's own file: there is no recovery or backup copy. The backup bits (`ASB_Backup`, `ASB_OnAutoSave`, `ASB_SideBySide` in `src\TypeDefs.h`) are stored by `AutoSaveBackupSettingsDlg` and read nowhere else, and the dialog's menu entry (`IDM_SET_AUTOSAVE_BACKUP`) is commented out in every `language\np3_*\menu_*.rc`, so the options are set only in the INI.

## Open-dialog initial directory

- `OpenFileDlg()` / `_ResolveOpenInitialDir()` in `src\Dialogs.cpp` prefer an explicit initial path, then the current file's directory, `Settings.DefaultDirectoryOverride`, and `Settings2.DefaultDirectory`.
- With none of those available and `Settings.SaveRecentFiles` enabled, Open uses the newest MRU entry's parent directory if it exists (the file itself need not exist). Otherwise it uses `Paths.WorkingDirectory`. It does not search older MRU entries.
- MRU text is read into an owned string, unquoted with `Path_UnQuoteSpacesView` and resolved with `Path_AbsoluteFromAppText(..., true)`, whose failure is ignored (best-effort); `_GetParentDirText()` preserves drive roots. Detected MRU read or string allocation failures abort Open with an error; a missing parent falls through to the shared resolver, which supplies the working directory. Save dialogs do not use history. The `dialogs` suite of [`test\test_unit`](../../test/test_unit/README.md) exercises the resolver with a faked file system and MRU list, and its error boundary (`dialogs\TestFileDialogs.cpp`).
- An invalid final directory falls back to Documents; Save also requires a writable directory.

## File watching

`InstallFileWatching()` starts a watch thread for every `FileWatchingMethod`; methods 0 and 2 register `FindFirstChangeNotificationW` on the parent directory, method 1 only polls. Stop watching with `InstallFileWatching(false)` before saving, then reinstall it with `InstallFileWatching(true)` afterward.

`FileWatchRun` owns its file and directory until the last UI/worker reference is released; cancellation does not join the worker. At most four workers may remain outstanding across restarts. Failed notification registration or rearming, and a wait that fails while the notification is registered, fall back to worker polling; a failed start or a failed wait without the notification marks monitoring unavailable and reports it modelessly, without UI polling. See `src\Notepad3.cpp` (`StartFileWatch`, `StopFileWatch`, `FileChangeObserver`, `HandleFileWatchFailure`) and `test\test_unit\notepad3\TestFileWatcher.cpp`.

`s_fileWatch.changed` stays set until reload, save or new file; `notified` limits posting to once per change and survives a watcher restart, so a kept change is not reported again. Only a further write (`seen` in `ProbeFileWatch`) or a dropped stale message (`RepostStaleFileWatchChange`) re-arms it. A handler exit that leaves the change unhandled must call `RearmFileWatchNotification()`, or the change is never posted again; it takes effect at the next successful probe (`rearm`), so a change is not posted again while the file does not answer. It wakes the observer for that probe, because a push-only watcher does not probe by itself, and only after 500 ms: waking it at once would spin during a wait dialog, which drops the message again. See `src\Notepad3.cpp` (`PostFileWatchChange`, `ProbeFileWatch`, `RearmFileWatchNotification`, `MsgFileChangeNotify`).

A watcher-generated change message uses the latest successful observation from its generation and baseline version; a failed probe invalidates that observation. Untagged messages are discarded. The atomic-save and log-rotation timers request worker observations; the log-rotation deadline does not wait for a blocked query. `test\test_unit\notepad3\TestFileWatcher.cpp` exercises these boundaries.

A query of the current file on the window's thread blocks while an offline share does not answer, so nothing that runs per edit or menu open queries it: the title bar and `MsgInitMenu` read the last known read-only state (`IsKnownFileReadOnly()`), which `SetKnownFileReadOnly()` or a watch probe sets; without a running watch only load, save, the exclusive lock and the read-only command refresh it. `s_fileWatch.lock` is never held across a file query or another blocking call, because the window's thread takes it on every title update (`ProbeFileWatch` queries between its shared and exclusive sections). Cases in `test\test_unit\notepad3\TestEditMenu.cpp`, `TestFileCommands.cpp` and `TestFileWatcher.cpp`.

## Recent files dialog (`FileMRUDlgProc`, `Dialogs.cpp`)

- OK on a missing entry only offers removal (`IDS_MUI_ERR_MRUDLG`); a failed attribute query is reported, not read as missing. Recovery actions live in the list's context menu (right-click / Shift+F10, `_FileMRU_ContextMenu()`): open containing folder, browse for renamed/moved file, copy full path / directory / file name (`IDC_MRU_*`, `IDS_MUI_MRU_*`).
- Folder actions walk up to the nearest existing parent with `_FindExistingParentDir()` in `src\Dialogs.cpp`. "Browse" opens `OpenFileDlg()` there, publishes the selected path to the output string, then deletes the old MRU entry unless it is the current file. The per-dialog `DWLP_USER` state carries the output and refresh generation; after `EndDialog(IDOK)`, `IDM_FILE_RECENT` loads that path.
- MRU refreshes use UI-thread string snapshots. Icon jobs receive independent owned path copies; `FileMRULookupIcon()` does not borrow the snapshots.
- A `ListIconTask` (`src\Dlapi.cpp`) applies its results by row index: code that reorders or removes rows of a list with a running task restarts it, as `DirList_Sort` does (test "Rows sorted while their icons load get their own icons" in `test\test_unit\dlapi\TestDlapi.cpp`).
- Shell APIs need the `\\?\` prefix stripped: use `ShellRevealInExplorer()` / `_PathForShell()` in `Dialogs.cpp`.
