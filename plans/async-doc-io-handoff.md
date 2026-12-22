# LAN freeze / asynchronous document I/O: handoff

The plan is [async-document-io.md](async-document-io.md); risks and evidence are in [impl-audit-concerns.md](impl-audit-concerns.md). `plans\async-document-io.prompt` is an old draft, not an instruction.

## State

- Committed in `f6be30368`: watcher observations and INI eligibility checks on workers. Document load, save, reload and every autosave are still synchronous.
- `src\DocumentSave*.h` and the snapshot and policy functions in `src\Notepad3.cpp` are unused prototypes of an earlier design. Do not build on them; step 2 of the plan removes them.
- The plan is rewritten to the leaner design; none of its steps is implemented.
- Next: the plan's two open decisions, then steps 1 and 2.

## Verified

- Debug x64 `save,documentsave,completionnotify,editnotify,writefilexl` pass on `41fd018d0`.
- The INI race of step 1 is reproduced: a save followed by `WM_CLOSE` before the worker's result shows the "Settings are unavailable" box although the INI was writable. The test was temporary; step 1 adds it permanently.
- `CancelSynchronousIo` ends a blocked local pipe read at once, has no effect before the read starts (`ERROR_NOT_FOUND`), and a process exits normally while a thread is blocked in such a read.
- A linked build and smoke test after the legacy code-page extraction in `f6be30368` are not confirmed.

## Traps

- `FileSave(FSF_Ask)` returns true also when the user chose not to save.
- `Path_QueryAttributesPath` reads `ERROR_PATH_NOT_FOUND` as a missing file; whether an offline share returns that error is unverified.
- `EditSaveFile` compares code-page numbers with the encoding indices `CPI_UTF7`/`CPI_UTF8`. Normal initialization makes this harmless; keep the behavior when moving the code.
- One earlier Debug x86 run reported an empty file after a successful binary UTF-8 save. The cause is unknown; investigate a recurrence.

## Documentation decisions

The user declined agent-trail entries on EOL failure-state clearing, invalid UTF-8 on UTF-16 save, `FileSave(FSF_Ask)`, elevation ordering, `WriteFileXL`, the empty file after a canceled conversion, Save Copy preprocessing and the UTF-7 test table. Do not propose them again unless they change.
