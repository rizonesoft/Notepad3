# INI reads and writes off the window's thread: plan

Status: not started. The document side of [#5050](https://github.com/rizonesoft/Notepad3/issues/5050) is done ([archived plan](archive/async-document-io.md)); its open points are in the LAN file freeze item of [TODO.md](TODO.md).

## Goal and boundaries

Notepad3 stays responsive, or shows a wait that can be canceled, while its INI or a theme file does not answer. That happens when the INI lies on a network path: a portable copy on a share, a redirected `%APPDATA%`, or an administrator's redirect (`Notepad3.ini=<path>`). With a local INI only the lock waits below matter.

Not covered: MiniPath's own calls (it shares `src\Config\IniFile.cpp`, so its behavior must stay the same), `grepwin.ini`, and the directories the settings name.

## What blocks today

| Where | Access on the window's thread |
|---|---|
| `InfoBoxLng` (`src\Dialogs.cpp`) | Reads and parses the whole INI for every message box with a "don't show again" key (29 call sites), before it appears |
| Single-key calls (`IniFileSet*`, `IniFileDelete`, `IniFileGet*`) | 26 in `Notepad3.cpp`, `Dialogs.cpp` and `MuiLanguage.cpp`; a write loads, changes and saves the whole file |
| `SaveAllSettings` (`src\Config\Config.cpp`) | Waits up to 10 seconds for the mutex shared with other instances, then loads and saves. Each nested `OpenSettingsFile` (up to three recent-list merges) repeats `CreateIniFile`: directory, attributes, size, access check |
| `CmdSaveSettingsNow` | The same, plus creating the target and changing the read-only attribute |
| Theme files (`Style_ImportFromFile`, `Style_ExportToFile`) | Load and save through the same cache |
| Startup (`wWinMain`) | `FindIniFile`, `TestIniFile`, `CreateIniFile`, `LoadSettings`, then lexer extensions, theme, language and toolbar, all before the window is usable |

Two properties make a plain move to a worker wrong:

- **Shared state.** The cache `s_INI`, its loaded flag and the nesting depth are static and unguarded. A failed access shows its error box from inside the lock function (`ReportIniFileError`), which a worker must not do.
- **Unbounded lock.** `_AcquireIniFileLock` calls `LockFileEx` without `LOCKFILE_FAIL_IMMEDIATELY`, so a process that holds the lock blocks Notepad3 without limit, on a local disk too.

Already off the window's thread: the check whether the INI is writable (`RequestIniAccessCheck`), which gates automatic saves and the close.

## User decisions

1. **Suppressed messages come from memory** (step 1). `[Suppressed Messages]` is read once with the settings and updated on every change. An answer stored by another running instance applies after a restart.
2. **An INI that does not answer at startup** (step 5) shows a wait dialog. Cancel starts with the default settings and without saving for this session, so that defaults never overwrite the user's INI.
3. **An INI that does not answer at close** (step 4) leads to the present question "Settings are unavailable. Close without saving settings?", also when the save itself was given up.

## Design

- **Bytes on the worker, meaning on the window's thread.** A job only reads the file into memory or writes finished bytes. Parsing, changing and serializing stay on the window's thread (`CSimpleIni::LoadData` and `Save` to a string exist), so the cache needs no lock and settings, styles and window data are never read by a worker.
- **Two functions for the job**, `ReadIniBytes` and `CommitIniBytes`, in `IniFile.cpp`: they own path, data and result, show nothing, and return the failed operation with its error. The caller reports it. `CommitIniBytes` contains the content part of `_SaveIniFile`, so a failed write still restores the previous bytes.
- **Its own job slot.** `FileJob` runs one job at a time, and a given-up one blocks later jobs except on another local drive. An INI job in that slot would block saving the document, so the slot becomes an object with one instance for documents and one for the INI. Wait dialog, cancel and grace period stay shared.
- **Bounded lock.** The job tries `LOCKFILE_FAIL_IMMEDIATELY` repeatedly until a deadline or Cancel and then reports the lock error. MiniPath gets the same bound.
- **Single-key writes in the background.** The change (section, key, value or delete) goes into a queue; one job loads, applies all queued changes and saves under one lock. That job uses its own `CSimpleIni`. The setting applies at once; a failure is reported once per session, as today.
- **Order.** `SaveAllSettings`, `CmdSaveSettingsNow` and the close first wait for the queue. Otherwise the full save could write a value that a queued change then replaces with an older one.
- **Full save.** Read job, merge and serialize, write job. The mutex belongs to a thread, so the window's thread takes it, polling with a dialog instead of a 10 second wait, and holds it over both jobs. `CreateIniFile` runs once per save, not once per nested open.
- **Re-entry.** Messages are dispatched during a wait. Anything that opens the settings, changes the theme or closes must check for a running INI wait first, as `IsWaitingForFileJob` does for documents. `OpenSettingsFile` asserts it.
- **Startup.** The wait dialog has no language resource yet (`LoadSettings` runs before `LoadLanguageResources`) and no main window: it uses the built-in English one. Discovery and redirects (`FindIniFile`) run as one job, because they only make path queries and read one key.

## Steps

Each step is one reviewable batch with its tests and useful without the next one.

1. **Suppressed messages from memory.** No thread, smallest change, removes the read before every such box.
2. **Worker-safe core.** `ReadIniBytes`, `CommitIniBytes`, bounded lock, errors returned to the caller; the existing functions become wrappers with unchanged results. The job slot becomes an object.
3. **Single-key writes in the background**, with the queue and its order against the full save.
4. **Full saves and theme files**: `SaveAllSettings`, `CmdSaveSettingsNow`, theme import and export, the save at close. Also here: a close waits its full second (`WaitForIniAccessCheck`) and then asks about the settings if the INI path, soft lock or watching mode changed while an access check was running. Its stale result starts no other check during the close (`HandleIniAccessChecked`, `UpdateSaveSettingsCmds`). Found by reading the code, not reproduced.
5. **Startup**: discovery and load as jobs, wait dialog without a language, start with defaults.
6. **Check on a real offline share**, together with the deferred document check in [gui-tests-pending.md](gui-tests-pending.md) ("LAN file freeze: offline share, in this order"); then close the TODO item.

Steps 1 and 2 also help users with a local INI. If effort has to be cut, stop after step 4: a start with an unreachable INI is rare and visible, a freeze while editing is not.

## Risks

- **Lost settings.** Any path that saves after an incomplete read would write defaults over the user's INI. Rule: no save without a completed read of the same file in this session; the present guards (`s_bIFCDiscard`, `bCanSaveIniFile`) stay.
- **A given-up write may still finish**, after another instance has saved. The mutex must then stay taken until the job ends, or a check of the file's time stamp must precede the write. To be decided in step 4.
- **A process that ends during a write** can leave a cut INI: the content is written over the file, not through a temporary file. The close therefore waits for the write job or asks.
- **Session end** has little time: the save there is bounded like the automatic document save (two seconds) and skipped if the INI is not known to be writable.

## Verification

- **`inifile` suite:** bytes round trip, failed write restores the content, lock held by another handle until the deadline, cancel, errors returned and not shown. The MiniPath INI tests must pass unchanged.
- **`filejob` suite:** a stuck INI job does not block a document job, and the reverse.
- **App suite** with held jobs: a single-key change followed by a full save, by a close and by a second change; a wait during which a command opens the settings; session end.
- **`config` suite:** no save after an incomplete read; discovery and redirect cases of `TestIniLookup.cpp` unchanged.
- **GUI**, on an approved desktop: `ini-readonly-save`, `ini-redirect-uncreatable`, `ini-discovery`, `mru-bookmarks`, `mru-long-path`, `suite-dialogs`, `ci-smoke`, and a new case with the INI locked by another process (an `[AHK todo]` item).
- **Unverified until step 6:**
  - Whether `CancelSynchronousIo` ends a waiting `LockFileEx` or a query on a dead share.
  - Win32 errors, cancel latency and process exit on a dead SMB share. Only a blocked local pipe is tested (`test\test_unit\filejob\TestFileJob.cpp`).
  - Whether time stamps that a share reports late look like an external change and cause a needless overwrite question.
