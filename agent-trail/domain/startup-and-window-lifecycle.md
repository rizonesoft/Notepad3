# Startup and Window Lifecycle

When to read: Startup, activation, AppID, new-window reuse

## Clipboard monitoring (Pasteboard Mode)

The runtime toggle is `IDM_EDIT_TOGGLE_PASTEBOARD`; `/B` enables Pasteboard Mode at startup. It is not persisted. `IsPasteBoardActive()` in `Notepad3.h` is the cross-translation-unit query.

- Pasteboard Mode and Tail (`FileWatching.MonitoringLog`) are mutually exclusive. Both must disable the other in `MsgInitMenu`, the tail toolbar button, and the "Monitoring Log" checkbox in `ChangeNotifyDlgProc`.
- If `/B` and persisted `MonitoringLog=true` are both present at startup, Pasteboard Mode wins for the session. The persisted INI setting is left unchanged.
- `/B` pastes the current clipboard once only on an empty untitled buffer: no file argument, no content from `/c`, and no auto-loaded MRU. Runtime toggling never auto-pastes; preserve this distinction.
- `Settings2.PasteBoardSeparator`: `\x01` means one document EOL, `\0` means none, otherwise the value is unescaped with `UnSlashW()` (`\n`, `\t`, `\xHH`). The separator is suppressed on the first paste after activation and when the caret is at line start.

## Taskbar Shift+Click and new windows

- `Helpers.cpp` sets the window's AppUserModel properties, including `PKEY_AppUserModel_RelaunchCommand`. Explorer creates an implicit shortcut from these properties and does not refresh an existing shortcut when they change.
- A Shift+Click launch can be identified from `STARTUPINFO` (`STARTF_TITLEISLINKNAME` and the shortcut path in `lpTitle`). `Start-Process <that .lnk>` emulates this launch for testing.
- The launched process reads the shortcut's AppID and finds the topmost enabled window in that AppID group. It exits only when the target accepts `WM_NEWWINDOWCONFIRM`, whose message ID differs from the old asynchronous request ([sender](../../src/Notepad3.cpp#L1535-L1542), [receiver](../../src/Notepad3.cpp#L2726-L2731)).
- With no target, no confirmation, or a failed launch, the launched process adopts the AppID and opens its own window. The target confirms with `ReplyMessage(TRUE)` before its settings save and launch, so slow work there cannot time the launcher out into a second window; a launch that then fails reports only its own Shell error.
- The handoff to `DialogNewWindow` passes `-n` (`-ns` when `SingleFileInstance` is set), so a taskbar new-window request bypasses `ReuseWindow`.
- Every AppUserModel property set through the window property store must be cleared in `ClearWindowAppUserModelID()` during `WM_DESTROY`.
- An elevated instance appends `U` to its window class name (`wWinMain` in `src\Notepad3.cpp`), so `ActivatePrevInst` and `FindOtherInstance` see only windows at the same elevation. The child of an elevated relaunch skips them: handing its file to another elevated window would leave the `/tmpfbuf=` snapshot unloaded while the original window closes.

## Startup with a directory argument

- A directory passed as the startup path opens the file dialog rooted in that directory (`_OpenFileInDirectory()` in `Notepad3.cpp`).
