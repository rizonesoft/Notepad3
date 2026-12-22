# Asynchronous document I/O: plan

Status: design agreed; implementation not started. The prototypes of `f6be30368` (`src\DocumentSave*.h`) are not part of this design and are removed in step 2. Risks and evidence: [impl-audit-concerns.md](impl-audit-concerns.md).

## Goal and boundaries

The window stays responsive, or shows a wait dialog that can be canceled, while a document's file does not answer (offline share, [#5050](https://github.com/rizonesoft/Notepad3/issues/5050)). Covered: open, save, Save As, Save Copy, reload, automatic reload, autosave, and closing.

Not covered: Shell dialogs, external tools, INI reads and writes, and the exclusive lock. Encoding and installing a large document still take time on the window's thread; only file access moves off it.

## User decisions

- Autosave and automatic reload run in the background while the user edits. Edits made after a snapshot stay unsaved; a reload result is discarded if the document changed meanwhile.
- An explicit save, open or close waits for its file. If that is slow, a dialog with Cancel appears; the document cannot be edited in the main window until it ends.
- One file operation at a time. "Started" is never reported as "saved".
- If a write does not end after Cancel, the user may close the window without saving, after a warning that the file may be incomplete.
- A save that finds the file changed by another program asks before overwriting. If the file's state cannot be read, nothing is written and the error is reported.
- Shutdown and suspend are best effort.

## Design

One module, `src\FileJob.h` and `src\FileJob.cpp`:

- **File job.** One worker thread runs one closure that owns all its inputs and results. A second job cannot start until the first thread has ended, also after Cancel.
- **Wait.** `RunFileJob(path, work)` starts a job and waits: a short time without UI, then in a modal dialog that polls the thread. It returns false only if the user canceled and the thread did not end within a grace period. If no thread can be started, the work runs on the window's thread.
- **Cancel.** Sets a flag that the work checks before each step, and calls `CancelSynchronousIo` on every poll until the thread ends: a cancel that arrives between two I/O calls is lost (measured on a local pipe).
- **Commit.** `CommitFile` takes a path, the final bytes and options, and contains the file part of `EditSaveFile`: compare with the expected state, temporary file or direct write, flush, time stamp, replace, final state. It uses no editor, settings or key data, and captures each error where it occurs (`WriteFileXLWithResult`). After Cancel it does not fall back from the temporary file to a direct write.

The window's thread does the rest:

- **Prepare.** `EditPrepareSave` repairs line endings, encodes, asks about lossy conversion and encrypts into one owned buffer before any file is opened. A canceled conversion therefore creates no file, and the worker never sees plain text of an encrypted document or a key. `EncryptAndWriteFile` becomes encryption into a buffer.
- **Explicit save.** `EditSaveFile` = prepare, `RunFileJob(CommitFile)`, set the save point. Callers of `FileSave` keep their final boolean result, so close, open, tool launch and elevation need no continuations. The read-only query before the save is a job too.
- **Autosave.** Prepare, stop the file watch, start the job, return. A window timer polls for its end and then restarts the watch with the state the job read after writing. A tick while a job runs is skipped. `FileSave` and `_FileLoad` first wait for a running autosave.
- **Save point.** Set only if `Globals.documentRevision` equals the value captured with the bytes. Loading or creating a document drops the pending autosave result.
- **External change.** The expected state is the watch baseline, unless the change was already shown to the user. A missing file is not a conflict.
- **Re-entry.** While a wait dialog is open, `FileSave`, `_FileLoad` and the autosave tick return at once, and `WM_QUERYENDSESSION` answers no. Timers, sent messages and the modeless Find/Replace dialog still run then; an edit made there is caught by the revision.

The write stays on the window's thread for an open target handle (the elevated relaunch's local snapshot), at shutdown and suspend until step 4, and when memory for the copy is not available. The fatal recovery copy (`_WriteRecoveryCopy`) stays outside the job: it writes a new local file while the process ends.

## Steps

Each step is one reviewable batch with its tests.

1. **INI check on close** (bug in `f6be30368`). `RequestIniAccessCheck` discards a known writable state on every call, and each save calls it. Closing before the new result arrives asks "Settings are unavailable. Close without saving settings?" and skips the settings save. Keep the last result for the same path and policy until the new one arrives.
2. **Autosave and explicit saves.** `FileJob`, `CommitFile`, `EditPrepareSave`; background periodic autosave; Save, Save As, Save Copy, close and the stuck-write warning. Remove the prototypes, their tests, the snapshot and policy functions in `src\Notepad3.cpp` and `Globals.documentIdentity`. Keep the revision counter, `WriteFileXLWithResult`, `EditPrepareFileSave` and the two encoders.
3. **Open and reload.** Split `_LoadFileText` into reading and installing; run the existence, instance and read-only queries as jobs; background automatic reload. Reset encryption only once the new file is read, not before the Open dialog.
4. **Shutdown, suspend and remaining queries.** Bounded waits instead of unbounded writes; path normalization, recent documents and the exclusive lock after a save.
5. **Real network check** on isolated infrastructure, then close the TODO item.

The file watcher stays as it is. Its request/answer handshake for atomic saves and log rotation (`FileWatchCheck`, `WM_FILEWATCHCHECKED`) could be replaced by an observation counter, but it is covered by unit and GUI tests, so that is optional cleanup and not part of this plan.

## Known weaknesses

- **A stuck write blocks every later save**, also to a healthy local disk. See open decision 1.
- **Cancel is a request.** A write can still finish after the user was told it failed. The document then stays marked as unsaved, and the watcher may report the late write as an external change.
- **A direct write** (`AtomicFileSave=0`, or no temporary file possible) can leave a truncated file when canceled, as a failed write does today.
- **Memory:** a save needs one more copy of the document.
- **False "changed" revisions:** every region that suppresses notifications raises the revision, so an autosave can leave an unedited document marked as unsaved. The timer then stays active and the next autosave settles it.
- **Cost per autosave:** one worker, one watcher restart and one INI check. With a short `AutoSaveInterval` the INI check runs constantly, which is a further reason for step 1.
- **Time stamps on network shares** may be reported late, which could look like an external change. The watcher has the same exposure. Unverified.
- **Each autosave of text that its encoding cannot represent asks again** (existing behavior, although an autosave should ask nothing).

## Open decisions

1. **Saving elsewhere while a write is stuck.** Recommended: after Cancel, allow one further job if its target is on another volume or share than the stuck one. This lets the user rescue the document to a local disk; two writes to one file remain impossible.
2. **Overwrite question with file watching off** (`FileWatchingMode=0`). Recommended: ask as well, because the save would otherwise destroy the other change unseen. It is a new question for users who turned watching off.

## Verification

- **`FileJob` suite** with real threads: a blocked read on a local pipe for Cancel, repeated cancel and a thread that does not end; busy slot; failed thread start; wait dialog through a fake.
- **`CommitFile`** on isolated local files: direct and atomic writes, changed, missing, read-only and unreadable targets, cancel before each step, error attribution, final state.
- **`edit` suite:** the existing real-save cases stay as the regression baseline. The case "A canceled direct conversion can leave a newly created empty target" changes: no file is created.
- **App suite:** jobs run at once or are held by a fake. Autosave with an edit, a new document, a close, an explicit save and a second tick during the write; conflict yes/no; stuck write on close; re-entry.
- **Crypto:** encrypted output can be read back by `ReadAndDecryptFile`; GUI fixture `encryption-iv-compat`.
- **GUI**, on an approved desktop: `suite-load`, `encoding-save`, `suite-file-watch`, `log-monitor`, `encryption-iv-compat`. The user does the linked build.
- **Not provable locally:** Win32 errors, cancel latency and process exit on a dead SMB share. A process with a thread blocked on a local pipe exits normally.
