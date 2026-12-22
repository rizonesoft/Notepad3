# LAN freeze / asynchronous document I/O: handoff

The plan is [async-document-io.md](async-document-io.md); open risks are in [impl-audit-concerns.md](impl-audit-concerns.md). `plans\async-document-io.prompt` is an old draft, not an instruction.

## State

- Steps 1 and 2 are implemented: the INI check on close, `src\FileJob.h/.cpp`, background periodic autosave, and jobs with a cancelable wait for Save, Save As and Save Copy.
- The prototypes `src\DocumentSave*.h`, their tests and the snapshot functions are removed.
- Next: step 3, open and reload.

## Where things are

- `RunFileJob` starts and waits, `StartFileJob` only starts; a job owns its data through a `shared_ptr`, because a given-up job keeps running.
- `CommitFile` (`src\FileJob.cpp`) is the only document write; `EditPrepareSave` (`src\Edit.cpp`) makes its bytes.
- `StartBackgroundSave` and `CompleteBackgroundSave` (`src\Notepad3.cpp`) are the autosave; `InstallFileWatchingImpl` starts no watch while one is pending.
- The app suite fakes jobs in `AppFaults.h`/`AppFakes.cpp`: a started job is held until `RunHeldFileJob`.

## Traps

- `FileSave(FSF_Ask)` returns true also when the user chose not to save.
- Messages are dispatched while the wait dialog is open: anything that loads, saves or closes checks `IsWaitingForFileJob` first.
- `Path_QueryAttributesPath` reads `ERROR_PATH_NOT_FOUND` as a missing file; whether an offline share returns that error is unverified.

## Documentation decisions

The user declined agent-trail entries on EOL failure-state clearing, invalid UTF-8 on UTF-16 save, `FileSave(FSF_Ask)`, elevation ordering, `WriteFileXL`, the empty file after a canceled conversion, Save Copy preprocessing and the UTF-7 test table. Do not propose them again unless they change.
