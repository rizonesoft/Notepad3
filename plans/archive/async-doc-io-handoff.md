# LAN freeze / asynchronous document I/O: handoff

The plan is [async-document-io.md](async-document-io.md); open risks are in [impl-audit-concerns.md](../impl-audit-concerns.md), the follow-up is [ini-file-io.md](../ini-file-io.md). `plans\archive\async-document-io.prompt` is an old draft, not an instruction.

## State

- Steps 1 to 4 are implemented: the INI check on close, `src\FileJob.h/.cpp`, background periodic autosave and automatic reload, and jobs with a cancelable wait for open, reload, Save, Save As, Save Copy and the exclusive lock, and a bounded wait at shutdown and suspend.
- The prototypes `src\DocumentSave*.h`, their tests and the snapshot functions are removed.
- Step 5, the check on a real offline share, is deferred by the user until an SMB share is available that can be taken offline: "LAN file freeze: offline share, in this order" in [gui-tests-pending.md](../gui-tests-pending.md).
- Deferred with it: measuring the Win32 calls on that share (error codes, blocking time, cancel latency, process exit). It shows whether `Path_QueryAttributesPath` reads an offline share as a deletion.

## Where things are

- `RunFileJob` starts and waits, `StartFileJob` only starts; a job owns its data through a `shared_ptr`, because a given-up job keeps running.
- `CommitFile` (`src\FileJob.cpp`) is the only document write; `EditPrepareSave` (`src\Edit.cpp`) makes its bytes.
- `_ReadDocumentFile` (`src\Edit.cpp`) reads for `EditLoadFile`; `_ResolveLoadTarget` (`src\Notepad3.cpp`) makes the path queries before it.
- `StartBackgroundReload` and `CompleteBackgroundReload` are the automatic reload; the watch generation and baseline version tell whether its result is still valid.
- `StartBackgroundSave` and `CompleteBackgroundSave` (`src\Notepad3.cpp`) are the autosave; `InstallFileWatchingImpl` starts no watch while one is pending.
- The app suite fakes jobs in `AppFaults.h`/`AppFakes.cpp`: a started job is held until `RunHeldFileJob`.

## Traps

- A job must not send messages to this process' windows: their thread waits for it. `FindOtherInstance` therefore asks the windows first.
- The read runs before `BeginWaitCursor`: an edit made during the wait must send its notifications.
- `FileSave(FSF_Ask)` returns true also when the user chose not to save.
- Messages are dispatched while the wait dialog is open: anything that loads, saves or closes checks `IsWaitingForFileJob` first.
- `Path_QueryAttributesPath` reads `ERROR_PATH_NOT_FOUND` as a missing file; whether an offline share returns that error is unverified.

## Documentation decisions

The user declined agent-trail entries on EOL failure-state clearing, invalid UTF-8 on UTF-16 save, `FileSave(FSF_Ask)`, elevation ordering, `WriteFileXL`, the empty file after a canceled conversion, Save Copy preprocessing and the UTF-7 test table. Do not propose them again unless they change.
