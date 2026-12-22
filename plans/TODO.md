# Notepad3 TODO

Open work comes first, by priority and area; finished and declined items are in [Done](#done), followed by the implementation plans the items link as appendices.

Legend: `[ ]` open · `[/]` partly done · ✅ done · ❌ won't change · ⚠ needs validation

## Ideas / New Features (deliberated)

- [ ] Merge/Cleanup all old documentation (Build/Docs/*.txt, etc.) files

## Epics (high effort)

- [/] **(Q3) Autosave / Backup**
  - ✅ Settings dialog (`AutoSaveBackupSettingsDlg`) with full UI
  - ✅ Timer-based periodic autosave (`AutoSaveStart/Stop/DoWork`)
  - ✅ Options: Periodic save, Save on Suspend, Save on Shutdown
  - ✅ Backup options: Enable backup, On AutoSave, Side-by-side
  - ✅ Configurable interval (minimum 2 seconds)
  - [ ] Recovery folder (`%APPDATA%\Notepad3\recovery\`)
  - [ ] Versioned backups (`.bak_1`, `.bak_2`)
  - Issues: [#1665](https://github.com/rizonesoft/Notepad3/issues/1665), [#370](https://github.com/rizonesoft/Notepad3/issues/370), [#512](https://github.com/rizonesoft/Notepad3/issues/512), [#4331](https://github.com/rizonesoft/Notepad3/issues/4331), [#3652](https://github.com/rizonesoft/Notepad3/issues/3652), [#5399](https://github.com/rizonesoft/Notepad3/issues/5399)
  - See [research/autosave-backup.md](research/autosave-backup.md)

- [ ] **(Q3) EditorConfig Integration** - Apply `.editorconfig` settings on file open
  - Use [editorconfig-core-c](https://github.com/editorconfig/editorconfig-core-c) library
  - Support: indent_style, indent_size, tab_width, end_of_line, charset
  - See [research/editorconfig-integration.md](research/editorconfig-integration.md)

- [ ] **(Q3) Scrollbar Marks** - Highlights in scrollbar (search matches, bookmarks)

- [ ] **(Q3) Plugin System** - Customizable / loadable plugin support
  - Issue: [#5071](https://github.com/rizonesoft/Notepad3/issues/5071)
  - Architectural: extension API surface, lifetime, sandboxing

- [ ] **(Q3) Code Compress/Pretty** - Minify/beautify code
  - ❌ [#5515](https://github.com/rizonesoft/Notepad3/issues/5515) - JSON format, compress, escape/unescape
  - [ ] [#1790](https://github.com/rizonesoft/Notepad3/issues/1790) - Call external formatter per scheme
  - [ ] [#2839](https://github.com/rizonesoft/Notepad3/issues/2839) - Tidy HTML/XML
  - (Maybe) Run Scripts: [#4045](https://github.com/rizonesoft/Notepad3/issues/4045) - Execute Python/Perl
  - [ ] [#4126](https://github.com/rizonesoft/Notepad3/issues/4126) - Custom Execute Document command

## High Priority

- [ ] ⚠ **Validate the IFileOpenDialog file dialogs on Windows Server 2022 and higher** (the replacement itself is done)
  - Issues: [#5066](https://github.com/rizonesoft/Notepad3/issues/5066), [#5080](https://github.com/rizonesoft/Notepad3/issues/5080)
- [ ] **BUG: A UTF-8 document of about 2 GB or more is saved unencrypted although encryption is on** - `_EncodeSaveData` (`src\Edit.cpp`) drops the encryption above `INT32_MAX` bytes without a message
- [/] **BUG: LAN file freeze** - Freezes when network host offline ([#5050](https://github.com/rizonesoft/Notepad3/issues/5050))
  - Done: no query of the current file runs on the window's thread per edit, caret move, resize or menu open. `FileWatchingMethod=1` (poll only) polls on the watch thread, without a directory notification; a failed query is read as unknown, not as a deletion; stopping the watch does not wait for a blocked query. The title bar and `MsgInitMenu` show the read-only attribute as last known (`s_fileWatch.readOnly`, set by each successful query) (cases in `TestFileWatcher.cpp`, `TestEditMenu.cpp` and `TestFileCommands.cpp`)
  - Done: watcher notifications and atomic-save/log-rotation decisions use worker observations; failed probes invalidate the observation, and the log-rotation deadline does not wait for a blocked query. Failed watcher starts or waits report unavailable without UI polling; outstanding workers are bounded (`TestFileWatcher.cpp`)
  - Done: INI eligibility checks run on a bounded worker, and pending or failed checks prevent automatic settings saves. Normal close offers to cancel or close without settings; session end skips an unavailable save (`TestEditMenu.cpp`)
  - Open: without a watch (`FileWatchingMode=0`, the exclusive lock, the settings file) an external change of the read-only attribute shows only at the next load or save
  - Done: the periodic auto-save writes on a worker while the user edits; Save, Save As and Save Copy wait for a worker and show a dialog with Cancel if the file is slow. A save asks before it overwrites an external change (`TestFileJob.cpp`, `TestBackgroundSave.cpp`)
  - Done: open and reload wait for a worker in the same way; the automatic reload reads in the background (`TestLoadFile.cpp`, `TestBackgroundReload.cpp`)
  - Open: the Read-Only command, the web-template launch, the recent-files and Favorites dialogs, dropped files and the startup path query files or normalize paths on the window's thread
  - Open: a file handed over by a second instance is dropped if the request arrives during a wait's first half second, before the dialog disables the window; its line jump and search then run on the current document
  - Open: `EditToggleView`, `Style_SetLexer`, `Style_SetNonPrintCharRepresentations`, `_SetWrapIndentMode` and `SaveAllSettings` change no text but raise `Globals.documentRevision` through `LimitNotifyEvents()`. One of them during a wait (a theme, color or DPI change restyles; the Find/Replace dialog toggles the focused view) counts as an edit: the save leaves the document marked as changed, a save that precedes a close or a load fails, and a load or an automatic reload of a changed document is refused. Only the two mark-occurrences regions use `LimitNotifyEventsKeepText()`
  - Open: an automatic save without memory for a copy of the text falls back to `FileSave(FSF_AutoSave)`, which does not get the caller's `report`: at shutdown its failure shows the warning that the save question replaces. No unit test reaches the fallback
  - Deferred until an SMB share is available that can be taken offline: the check on a real offline share (step 6 below)
  - [ ] **INI reads and writes off the window's thread** - plan: [ini-file-io.md](ini-file-io.md); the finished document part: [async-document-io.md](archive/async-document-io.md)
    - [ ] Step 1: suppressed messages from memory
    - [ ] Step 2: worker-safe read and write, bounded lock, own job slot
    - [ ] Step 3: single-key writes in the background
    - [ ] Step 4: full saves and theme files
    - [ ] Step 5: startup
    - [ ] Step 6: check on a real offline share, with the deferred document check
  - Unverified: which Win32 error a query of an offline share or a disconnected mapped drive returns; `ERROR_PATH_NOT_FOUND` is read as a deletion (`Path_QueryAttributesPath`, `src\PathLib.cpp`). The pending manual check in `plans\gui-tests-pending.md` shows it

## Medium Priority

- [ ] **Review the GUI tests from the user's point of view** - a passing check shows what Notepad3 does, not that a user would expect it
  - For each fixture and suite case in `test\test_gui`, read the `.ahk` code as a workflow and its result. A result a user would not expect may be a bug, also when the baseline build does the same: `-Baseline` reports only differences between the builds
  - A human decides each finding: bug (own item here, the test then checks the corrected behavior) or intended (reason in a comment of the test)
  - Order: data loss, encryption and overwritten files first, then unexpected or missing questions and message boxes, then display
  - First candidate: declining the raw data of an encrypted file is followed by an "Error loading" box, although the user canceled (`suite-load/encrypted-load`; `_HandleFailedLoad`, `src\Notepad3.cpp`)
- [ ] **Resolve the open questions of the agent trail** - [open-questions.md](../agent-trail/open-questions.md): move a verified entry to its topic page, delete a disproven one. In this order:
  - [ ] `SaveAllSettings` writes the default theme's styles only when settings are saved: a change of behavior made on an assumption; it needs only the maintainer's decision
  - [ ] Recent-files dialog cases crash at exit under parallel ASan runs: the fixture's wait for the icon thread (see [Bugs](#bugs)) may have closed it; rerun the entry's command, also for "Open folder reveals a recent file in Explorer", then delete the entry
  - [ ] `SetBitmapControl` may leak the original bitmap: the only possible defect in the product; the GUI probe named in the entry settles it
  - [ ] `ExhaustedHeap` never exhausts the heap in `notepad3_app_tests` under x86 ASan: no test depends on it there, so it is a trap for the next one
  - Nothing to do until their trigger: the `EditMarkAll` whole-word entry (before `SCI_ISRANGEWORD` replaces the delimiter loop) and the empty file after a UTF-8 save (on a recurrence)
- [ ] (Q2) Installer testing on various Windows versions
- [ ] **(Q1) Move Beta Page to rizonesoft.com** - Host beta downloads on main site
  - Issue: [#1129](https://github.com/rizonesoft/Notepad3/issues/1129)
- [ ] **(Q2) BUG: Korean IME composition box obscures the line of text being edited**
  - Issue: [#2982](https://github.com/rizonesoft/Notepad3/issues/2982)
- [ ] **(Q2) BUG: AutoCompleteWordCharSet setting has no effect**
  - Issue: [#4029](https://github.com/rizonesoft/Notepad3/issues/4029)
- [ ] **(Q2) BUG: Column Wrap doesn't work on Chinese / CJK text**
  - Issue: [#4940](https://github.com/rizonesoft/Notepad3/issues/4940)
- [ ] **(Q2) BUG: Accented vowels typed lowercase with Caps Lock on**
  - Issue: [#5097](https://github.com/rizonesoft/Notepad3/issues/5097)

## Found during the C++ migration

- [ ] **MiniPath: quick view through [QuickLook](https://github.com/QL-Win/QuickLook)** (requested)
  - The default viewer `%SystemRoot%\System32\Viewers\Quikview.exe` (`SystemQuickviewPath`, `minipath\src\Helpers.cpp`) does not exist on Windows 11, so `IDM_FILE_QUICKVIEW` stays disabled unless `Quikview.exe`/`QuikviewParams` (`minipath\src\Config.cpp`) are set
  - Decide: QuickLook as the default when installed (found through the setting only, or by probing its install location), or only documented as a value of the setting; bundling or downloading it is a new dependency
  - Check QuickLook's command-line contract (`QuickLook.exe <path>`, behavior when not running) in its README or source first; also look at the two flags `bHasQuickview` (`minipath.cpp`) and `Settings.bHasQuickview` (`Config.cpp`)

## Found during the async document I/O

**Handoff.** Documents are loaded and saved off the window's thread; the five GUI suites for it (`suite-load`, `suite-file-watch`, `encoding-save`, `open-lnk`, `autosave-background`) and all unit tests pass on `5aed364cb`. Two checks need a person: a real suspend and a real sign-out with a changed file (`autosave-background`, marked manual). Next: the unencrypted save above 2 GB (High Priority), then step 1 of [ini-file-io.md](ini-file-io.md). Before changing this code:

- Deliberate, not to be simplified: the 500 ms delay in `RearmFileWatchNotification`; the separate edit checks in `_FileLoad` and `_ReadDocumentFile` (they cover different waits); `FinishBackgroundSave` without default arguments (a lone `bool` becomes the timeout); `FileCommit::succeeded` (without it, a commit that never ran reads as success)
- `FileJobThread` destroys the job's work on the worker: its closure must not own anything bound to the window's thread (windows, apartment-bound COM objects)

Found while the load and save paths were read for [#5050](https://github.com/rizonesoft/Notepad3/issues/5050); not part of the freeze.

- [ ] **BUG: Invalid UTF-8 becomes U+FFFD in a UTF-16 save, which reports success** (`EditEncodeSaveUtf16`, `src\Edit.cpp`)
- [ ] **BUG: An autosave of text that its encoding cannot represent asks again on every interval** - the canceled conversion question (`bCancelDataLoss`) does not stop the timer (`StartBackgroundSave`, `src\Notepad3.cpp`)
- [ ] **BUG: `EditEnsureConsistentLineEndings` clears `Globals.bDocHasInconsistentEOLs` even if Scintilla fails to convert** (`src\Edit.cpp`)
- [ ] **The legacy conversion compares a code-page number with the encoding indices `CPI_UTF7`/`CPI_UTF8`** (`isUTF_7_or_8` in `_EncodeSaveData`, `src\Edit.cpp`); normal initialization makes this harmless
- [ ] **Remove unused code**, found by reading: the `bSaveAsDialog && bAutoSave` branch in `FileSave` (its only automatic caller has a file name), `WriteFileXL` (`src\Helpers.cpp`, called only by its unit test), `SciCallEx` and `Scintilla_DirectStatusFunction` (`src\SciCall.h`)

## Testing and GitHub Actions

- [ ] **Check that a change of behavior comes with a test** - `Build\scripts\Test-TestTouch.ps1`, next to `Test-SettingsDrift.ps1`
  - Fails when first-party sources (`src\`, `minipath\`; not `scintilla\`, `lexilla\`, `language\`, `res\`) changed against the merge base but nothing under `test\test_unit` or `test\test_gui` did
  - Exception: a `No-Test: <reason>` trailer in a commit message (the `No test:` reason that AGENTS.md asks agents to report)
  - List it under the focused checks in AGENTS.md and run it on pull requests next to the docs check (`.github/workflows/docs.yml`)
  - Limit: it sees that tests changed, not that they test anything; spot-check by breaking the product code in review
- [ ] **Deferred GUI checks of the C++ migration** (user decision: not needed to close the migration) - the open sections of [gui-tests-pending.md](gui-tests-pending.md); a full `test\test_gui\RunGuiTests.ps1 -Tests '*' -Baseline` run over every fixture (only the suites ran, 2026-12-17); stage 9's GUI smoke list on x86 and AVX2 (`plans\archive\cpp-migration.md`, gate checklist item 6)
  - Older and not in that file: the recovery copy's terminate path (no command provokes a fatal error); find/replace history, the recent-files dialog, MiniPath history and Copy/Move list; the `src\Edit.cpp` text commands (URL encode/decode, char/hex, tabs/spaces, align, pad, merge duplicates, wrap, join, find-dialog excerpt); load/save in UTF-32 and 8-bit, encoding conversion, Base64, clipboard append, TinyExpr; Copy as RTF; the autocomplete list order
  - Report a failure by section title; it becomes a fix of its own
- [ ] **Automate the `[AHK todo]` items of `plans\gui-tests-pending.md`** - each item so marked, or its open part, can become an AutoHotkey GUI test; where the marker names a fixture, extend it, else add one in `test\test_gui` or `minipath\test\test_gui`
  - Simulated input only, as the existing fixtures do: posted messages (`WM_QUERYENDSESSION`/`WM_ENDSESSION` and `WM_POWERBROADCAST` for sign-out and sleep, `MK_CONTROL` clicks), files locked or denied by `setup.ps1`, launch targets as recorder scripts
  - Once a fixture passes, tick the item (or change the marker to `[AHK: <fixture>]` when a manual part stays)
  - "Deleted most-recent file at start: absent volume": plan in [Appendix: absent-volume fixture](#appendix-absent-volume-fixture)
- [ ] ⚠ **Verify the GUI test runner's untested paths** - the timeout and AutoHotkey-dialog kill through `taskkill`, and the first GitHub Actions run of `ci-smoke` (desktop guards on the hosted runner, `de-DE` language pack in the CI build)
- [ ] **(Q1) Clang-cl Build** - Alternative compiler for better warnings
- [ ] **(Q1) Debug Build** - Catch debug-only assertions
- [ ] **(Q1) PR Labeler** - Auto-label PRs based on files changed
- [ ] **(Q1) Dependency Review** - Checks for vulnerable dependencies in PRs
- [ ] **(Q2) Automatic Releases** - Create GitHub releases on tags with built artifacts
- [ ] **(Q2) Changelog Generator** - Auto-generate release notes from commits/PRs
- [ ] **(Q2) CodeQL Analysis** - Scans C++ code for security vulnerabilities
- [ ] **(Q2) MSVC Code Analysis** - Microsoft's static analyzer (/analyze)
- [ ] **(Q3) Nightly Releases** - Automated nightly builds via GitHub Actions
  - Issue: [#5412](https://github.com/rizonesoft/Notepad3/issues/5412)
  - Schedule: Daily at 2 AM UTC
  - Package: Portable ZIP with exe, lng, docs, themes, ini files
  - See [research/nightly_releases.md](research/nightly_releases.md)

## Low Priority

- [ ] (Q1) Documentation updates
- [ ] **(Q3) Additional Syntax Highlighting** - New language lexers
  - [ ] Haskell: [#3035](https://github.com/rizonesoft/Notepad3/issues/3035) - Lexilla `LexHaskell.cxx`
  - [ ] Racket: [#3035](https://github.com/rizonesoft/Notepad3/issues/3035) - Could use Lisp/Scheme lexer
  - [ ] OpenCL: [#5374](https://github.com/rizonesoft/Notepad3/issues/5374) - C-like with extra keywords
  - [ ] Verilog HDL: [#4108](https://github.com/rizonesoft/Notepad3/issues/4108) - Lexilla `LexVerilog.cxx`
  - [ ] SourcePawn: [#5430](https://github.com/rizonesoft/Notepad3/issues/5430) - SourceMod scripting
  - [ ] Groovy: [#5093](https://github.com/rizonesoft/Notepad3/issues/5093)
  - [ ] Swift, Zig, Scala, F#, WASM, Vim, OCaml, Smali, GraphViz, Rebol
  - (Maybe) CSS in `<style>` tags: [#2061](https://github.com/rizonesoft/Notepad3/issues/2061) - Embedded language complexity
  - [ ] BUG: CSS keywords: [#4214](https://github.com/rizonesoft/Notepad3/issues/4214) - Update CSS property list
  - [ ] BUG: CSS syntax highlighting incorrect: [#3572](https://github.com/rizonesoft/Notepad3/issues/3572)
  - [ ] HTML: [#3470](https://github.com/rizonesoft/Notepad3/issues/3470) - Expand HTML lexer coverage / "full HTML support"
- [ ] **(Q3) BATCH Code Folding** - Fold `if`/`for` blocks with parentheses
  - Issue: [#4484](https://github.com/rizonesoft/Notepad3/issues/4484)
  - ❌ BUG: [#4959](https://github.com/rizonesoft/Notepad3/issues/4959) - Complex for loops highlighting (Scintilla issue)
- [ ] **(Q1) Markdown: Highlight Trailing Double Spaces** - Show line break indicators
  - Issue: [#5312](https://github.com/rizonesoft/Notepad3/issues/5312)
- [ ] **(Q2) Custom Hyperlink Schemes** - User-defined URL protocol recognition
  - ed2k:// links: [#5405](https://github.com/rizonesoft/Notepad3/issues/5405)
  - Customizable via INI settings
- [ ] ⚠ **Validate Display Hidden Characters** (the feature itself is done)
  - Issue: [#5496](https://github.com/rizonesoft/Notepad3/issues/5496)
- [ ] **(Q2) Trailing Whitespace Highlighting** - Distinct style for trailing blanks
  - Issue: [#1913](https://github.com/rizonesoft/Notepad3/issues/1913)
- [ ] **(Q3) Enhanced Auto-Complete** - Language-aware auto-complete triggers
- [ ] **(Q3) Smart auto-dedent on closing bracket** - out of scope unless the lexers support it
  - Issue: [#5285](https://github.com/rizonesoft/Notepad3/issues/5285)
- [ ] **(Q3) Custom Keyboard Shortcuts** - User-configurable shortcut keys
  - Issue: [#595](https://github.com/rizonesoft/Notepad3/issues/595)
  - ✅ Workaround: Use Microsoft PowerToys's Keyboard-Manager to redirect

## Feature Requests by Area

### Text Processing
- [ ] **(Q1) Strip Leading Blanks** - Trim leading whitespace (NP3 only has trailing)
- [ ] **(Q2) LaTeX Input Method** - LaTeX character insertion (`\alpha` → α)
- [ ] **(Q2) Character Map Conversions** - Fullwidth↔Halfwidth, CJK transforms (`LCMapStringEx`)
- [ ] **(Q1) Insert Shebang** - Insert interpreter line
- [ ] **(Q2) Time/Date Expressions in TinyExpr** - Support `time()` / date arithmetic in expression evaluator
  - Issue: [#4760](https://github.com/rizonesoft/Notepad3/issues/4760)
- [ ] **(Q1) Clarify "Remove Duplicate Lines" naming** - Two submenu entries have different meanings, confusing UX
  - Issue: [#5154](https://github.com/rizonesoft/Notepad3/issues/5154)

### Navigation
- [ ] **(Q3) Navigate Backward/Forward** - VS Code-like history navigation
  - Remark: maybe description of change-history navigation is a start.
- [/] **(Q2) Go to Block Start/End** - Jump to enclosing block
  - ✅ Fixed by Bracket navigation, incl. Selection
  - [ ] No solution for Python-like "Block by Indent" navigation
- [ ] **(Q2) Go to Sibling Block** - Navigate between sibling code blocks
- [ ] **(Q2) Touchpad Horizontal Scroll** - Direct touchpad left/right scrolling
  - Issue: [#3468](https://github.com/rizonesoft/Notepad3/issues/3468)
- [ ] **(Q1) Toggle Focus Find/Main** - Shortcut to switch focus
  - Issue: [#5395](https://github.com/rizonesoft/Notepad3/issues/5395)

### View Options
- [ ] **(Q3) Split View** - View two parts of same document
  - Issue: [#2577](https://github.com/rizonesoft/Notepad3/issues/2577)
- [/] **(Q1) Show Unicode Control Characters** - Toggle visibility
  - ✅ Show non printing chars
  - [ ] Show other Unicode Control Characters ???
- [ ] **(Q2) Line Selection Modes** - VS style, Normal, Old VS
- [ ] **(Q1) Alphabetical Common Base Settings** - Sort scheme settings alphabetically
  - Issue: [#4627](https://github.com/rizonesoft/Notepad3/issues/4627)
- [ ] **(Q2) Configurable Font Priority/Fallback List** - User-editable preferred Code/Text font chain
  - Issue: [#4611](https://github.com/rizonesoft/Notepad3/issues/4611)
  - Related: https://github.com/zufuliu/notepad4/issues/690
- [ ] **(Q2) Improve Selection & Convert Panel layout**
  - Issue: [#5074](https://github.com/rizonesoft/Notepad3/issues/5074)
- [ ] **(Q2) Separate Recent Files Menu** - Split MRU out of File menu
  - Issue: [#5177](https://github.com/rizonesoft/Notepad3/issues/5177)
- [ ] **(Q2) MiniPath: "Minimize on Close" option**
  - Issue: [#4946](https://github.com/rizonesoft/Notepad3/issues/4946)

### Copy/Clipboard
- [ ] **(Q2) Copy/Cut/Paste Binary** - Binary data handling

### Additional Micro Features
- [/] **(Q1) CSV Options Dialog** - Configure CSV delimiter/qualifier
  - ✅ CSV Rainbow Lexer (home-brew) has an auto-detect-delimiter
- [ ] **(Q3) Large File Mode** - Optimized mode for files >2GB
  - Issue: [#4699](https://github.com/rizonesoft/Notepad3/issues/4699) - Disable mark occurrences for large files
  - Issue: [#4954](https://github.com/rizonesoft/Notepad3/issues/4954) - Can't open files >4GB
  - **Reference**: [Notepad4](https://github.com/zufuliu/notepad4) implements this via `SC_DOCUMENTOPTION_TEXT_LARGE` and `bLargeFileMode` flag - disables expensive features, enables reload-in-large-mode option
- [ ] **Online Search: open bugs** (the feature itself is done)
  - BUG: [#4056](https://github.com/rizonesoft/Notepad3/issues/4056) - Caption not in File menu
  - BUG: [#4952](https://github.com/rizonesoft/Notepad3/issues/4952) - Template vs Action naming inconsistency
- [ ] **(Q2) Open Path or Link** - Open file path or URL under cursor
  - Issue: [#3926](https://github.com/rizonesoft/Notepad3/issues/3926) - Support relative file:// paths

### Windows Integration
- [ ] **(Q3) Explorer Preview Handler** - Preview text files in Explorer pane
  - Issue: [#5510](https://github.com/rizonesoft/Notepad3/issues/5510)
  - COM DLL implementing `IPreviewHandler` interface
  - Optional installer component

## Done

### Epics and features

- ✅ **(Q3) SVG Toolbar Icons** - Resolution-independent toolbar with dark/light mode
  - Auto-adapts to any DPI (100%-300%)
  - Dark/light mode color switching
  - Keep classic bitmap as fallback (ToolBarTheme 0/1)
  - Issues: [#5471](https://github.com/rizonesoft/Notepad3/issues/5471), [#5090](https://github.com/rizonesoft/Notepad3/issues/5090), [#4631](https://github.com/rizonesoft/Notepad3/issues/4631) (DPI scaling), ✅ [#5316](https://github.com/rizonesoft/Notepad3/issues/5316) (dark mode readability), ✅ [#5390](https://github.com/rizonesoft/Notepad3/issues/5390) (encrypted dialog)
  - See [research/svg-toolbar.md](research/svg-toolbar.md)
- ✅ **Scintilla/Lexilla Update** - Upgraded to 5.5.8/5.4.6 parity
  - Applied incrementally to preserve NP3 patches (DPI, Oniguruma, DirectWrite)
  - See [scintilla/np3_patches/upstream_558/](../scintilla/np3_patches/upstream_558/)
- ✅ **(Q3) Replace GetOpenFileNameW with IFileOpenDialog** - Modern file dialog API (validation open under [High Priority](#high-priority))
  - Issues: [#5066](https://github.com/rizonesoft/Notepad3/issues/5066), [#5080](https://github.com/rizonesoft/Notepad3/issues/5080)
  - Fixes crash on Windows Server 2022 (STATUS_STACK_BUFFER_OVERRUN in ntdll.dll)
  - Research note `server2022-file-dialog-crash.md` was never committed; no copy is left
- ✅ **PCRE2 backward search speed** - Find Previous stops at the first match from the range end (423106b54); Find Previous no longer skips a match ending at the selection start (ccf2996fb)
- ✅ **DirectWrite Font Variant Bug** - Fixed with ResolveFontFace() patch
  - Uses IDWriteGdiInterop to resolve font face → family + weight/style/stretch
  - See [scintilla/np3_patches/001_directwrite_font_resolution.md](../scintilla/np3_patches/001_directwrite_font_resolution.md)
- ✅ **(Q2) Language file updates**
- ✅ **(Q2) Improve Temp File Handling** - Better UX for files from archives
  - Issue: [#5343](https://github.com/rizonesoft/Notepad3/issues/5343)
- ✅ **(Q1) Force Save Option**
  - Issue: [#5444](https://github.com/rizonesoft/Notepad3/issues/5444)
  - Fix: Added `Settings.FixTrailingBlanks` check to early return in `FileSave()`
- ✅ **(Q2) Long Path Support** - Support paths >260 characters (Win10+)
  - Issue: [#3580](https://github.com/rizonesoft/Notepad3/issues/3580)
- ✅ **JSON5 lexer**: [#5411](https://github.com/rizonesoft/Notepad3/issues/5411)
- ✅ **(Q2) Smarter URL Recognition** - Improve URL boundary detection
  - Issue: [#5464](https://github.com/rizonesoft/Notepad3/issues/5464)
  - Don't include trailing `'` when URL is quoted
- ✅ **(Q3) Display Hidden Characters** - Show invisible/control characters (validation open under [Low Priority](#low-priority))
  - Issue: [#5035](https://github.com/rizonesoft/Notepad3/issues/5035) - Non-printing chars like Notepad++
  - Issue: [#5496](https://github.com/rizonesoft/Notepad3/issues/5496)
  - Scintilla `SCI_SETREPRESENTATION` for custom char display
- ✅ **(Q3) Auto-Pair Brackets** - Auto-close `()`, `[]`, `{}`, `""`, `''`
  - Issue: [#4149](https://github.com/rizonesoft/Notepad3/issues/4149)
- ✅ **(Q1) Right-Click Convert Case** - Add case conversion to context menu
  - Issue: [#5403](https://github.com/rizonesoft/Notepad3/issues/5403)
- ✅ **(Q2) Base64 Encode/Decode** - via `IDM_EDIT_BASE64ENCODE/DECODE`
- ✅ **(Q1) Insert Unicode Control Characters** - LRM, RLM, ZWJ, ZWNJ, etc.
- ✅ **(Q2) Number Base Conversion** - Binary/Decimal/Octal/Hex
  - Issue: [#5059](https://github.com/rizonesoft/Notepad3/issues/5059) - TinyExpr output in hex/binary
- ✅ **(Q1) Insert GUID** - via `IDM_EDIT_INSERT_GUID` (Ctrl+Shift+.)
- ✅ **(Q1) Insert Timestamps** - via `IDM_EDIT_INSERT_SHORTDATE/LONGDATE` (Ctrl+F5, Shift+F5) and `CMD_INSERT_TIMESTAMP`
- ✅ **(Q2) Brace Find Enhancement** - Search backward for nearest brace when not at one
  - Issue: [#4863](https://github.com/rizonesoft/Notepad3/issues/4863)
- ✅ **(Q2) Toggle Fullscreen** - via `SCR_FULL_SCREEN` mode
- ✅ **(Q1) Disable Multiple Cursors Option** - via `IDM_SET_MULTIPLE_SELECTION` toggle
  - Issue: [#4033](https://github.com/rizonesoft/Notepad3/issues/4033)
- ✅ **(Q1) Scroll Past Last Line Options** - via `Settings.ScrollPastEOF` (simple on/off, not multiple options)
- ✅ **(Q2) Find Dialog Position Persistence** - via `FindReplaceDlgPosX/Y` saved to INI
  - Issue: [#3905](https://github.com/rizonesoft/Notepad3/issues/3905)
- ✅ **(Q3) Discussion: Gray out menu items when no selection**
  - Issue: [#4938](https://github.com/rizonesoft/Notepad3/issues/4938)
- ✅ **(Q3) Keep current line visible after Word-Wrap toggle**
  - Issue: [#4944](https://github.com/rizonesoft/Notepad3/issues/4944)
- ✅ **(Q2) Copy as RTF** - Rich text copy with syntax highlighting
  - Issue: [#5052](https://github.com/rizonesoft/Notepad3/issues/5052)
  - **Reference**: [Notepad4](https://github.com/zufuliu/notepad4) implements via `IDM_EDIT_COPYRTF`
- ✅ **(Q1) Copy All** - via `IDM_EDIT_COPYALL` (Alt+C)
- ✅ **(Q1) Copy Add** - via `IDM_EDIT_COPYADD` (Ctrl+E)
- ✅ **(Q1) Copy Filename Options**
  - `IDM_EDIT_INSERT_FILENAME` - Copy filename (Ctrl+F9)
  - `IDM_EDIT_INSERT_DIRNAME` - Copy directory
  - `IDM_EDIT_INSERT_PATHNAME` - Copy full path
- ✅ **(Q1) Increment/Decrement Number** - Modify number at cursor (Ctrl+Alt++/-), via TinyExpr enhancement
- ✅ **(Q2) Show Hex View** - Display hex representation of selection, via TinyExpr output format switch
- ✅ **(Q2) Online Search** - via `WebTemplate1/2` (Google, Wikipedia) (open bugs under [Additional Micro Features](#additional-micro-features))
  - Issue: [#5096](https://github.com/rizonesoft/Notepad3/issues/5096) - Custom templates via INI, via PR #6103
- ✅ **(Q1) Open Containing Folder** - Open the folder containing the current file in Explorer
  - **Reference**: [Notepad4](https://github.com/zufuliu/notepad4) implements via `CMD_OPEN_CONTAINING_FOLDER` and `EditOpenSelection(OpenSelectionType_ContainingFolder)`

### Bugs

- ✅ **PathLib and relaunch quirks** - both were already fixed when checked: `Path_IsValidUNCPath` accepts a bare `\\server\share` (`7da3b7312`, case in `test\test_unit\pathlib\TestPathText.cpp`), and `RelaunchMultiInst` reports the first failed `CreateProcessW` and starts the remaining files (case in `test\test_unit\notepad3\TestStartupPaths.cpp`)
- ✅ **BUG: Swap with an empty selection did nothing** - Edit > Swap is disabled without a selection, as its handler needs one (user decision)
- ✅ **BUG: No error box when the INI folder could not be created** - `CreateIniFile` reports the folder with `ReportIniFileError` and the Win32 code; at start the redirect stops after the one box, Save Settings Now adds its generic box as for a file that cannot be created
- ✅ **Flaky recent-files dialog unit cases** - crashed after all assertions passed under parallel load: the dialog's detached icon thread outlived the test and wrote to fakes that the next reset or process exit destroyed; the fixture waits for the thread
- ✅ **BUG: A deleted most-recent file asked to be created at every start** - with `AutoLoadMRUFile`, answering No left it first in the recent files; `ForgetMissingMostRecent` removes it when the autoload failed and the file is still missing on a present volume (user decision: keep the question, No removes the entry; a file on an absent volume keeps its entry)
- ✅ **MiniPath shares the directory-list code with Notepad3** - MiniPath compiles `src\Dlapi.cpp`; its own `minipath\src\MpDlapi.cpp` keeps drag and drop and the drive box. User decisions: Notepad3's icon worker (`ListIconTask`; MiniPath's thread wrote list items from the worker and showed overlay 3 for a link on a share), `DLITEM` names as `std::wstring` (not cut to a buffer), a MiniPath `DiagLog`, Notepad3's `DirList_Init`/`DirList_Fill`/`DirList_DeleteItem`, MiniPath's always-zeroed `DirList_CreateFilter` with a 256-character buffer
- ✅ **Not a bug: find/replace box text set by code beyond `FNDRPL_BUFFER`** - `CB_LIMITTEXT` does not limit `WM_SETTEXT`; checked by hand with a selected line of 10,000 characters: Ctrl+F3 finds its next occurrence, and the Find dialog stays usable with the whole text, so it is not cut. With line wrap on, Home and Shift+End select one wrapped row (`SCI_VCHOMEWRAP`/`SCI_LINEENDWRAPEXTEND`, by design)
- ✅ **Not a bug: system dark mode through uxtheme ordinal 132** - suspected to report dark whatever the Windows setting (win32-darkmode, Notepad4); checked by hand on Windows 11 build 26200 with `WinThemeDarkMode` auto: the main window and dialogs follow the Windows app mode, light and dark, so the `AppsUseLightTheme` registry read is not needed
- ✅ **BUG: FileSave() nested call** - Fixed in commit 658fb2f19
  - Issue: [#5445](https://github.com/rizonesoft/Notepad3/issues/5445)
  - Code: `Notepad3.c:4788` - nested `FileSave()` returns bool, passed as FileSaveFlags
  - Fix: `FileSave((FileWatching.FileWatchingMode <= FWM_DONT_CARE) ? FSF_SaveAlways : FSF_None);`
- ✅ **(Q2) BUG: Wrong working directory for new files**
  - Issue: [#5306](https://github.com/rizonesoft/Notepad3/issues/5306)
  - Fix: Added else block in `Path_NormalizeEx()` to use canonicalized path for non-existent files
- ✅ **(Q2) BUG: Encoding detection issue** - UTF-8 files detected as DOS-852
  - Issue: [#5310](https://github.com/rizonesoft/Notepad3/issues/5310)
  - Affects German Windows 11, possibly other locales
  - Improve UTF-8 detection for files without BOM
- ✅ **(Q1) BUG: Print status message persistent**
  - Issue: [#5313](https://github.com/rizonesoft/Notepad3/issues/5313)
  - Fix: Added `StatusSetText()` call to clear status bar after `EditPrint()` completes
- ✅ **(Q1) BUG: /m command line uses last search mode**
  - Issue: [#5060](https://github.com/rizonesoft/Notepad3/issues/5060)
  - Fix: When `/m` is used without 'R' flag, explicitly clear SCFIND_REGEXP to force text mode
- ✅ **(Q1) BUG: Cannot save settings without folder**
  - Issue: [#5075](https://github.com/rizonesoft/Notepad3/issues/5075)
  - Fix: Changed `CreateDirectoryW` to `SHCreateDirectoryExW` to create all intermediate directories
- ✅ **(Q2) BUG: Replace dialog full-width caching** - Second replace uses wrong character
  - Issue: [#4268](https://github.com/rizonesoft/Notepad3/issues/4268)
  - CJK full-width replacement cached incorrectly
- ✅ **(Q2) BUG: Initial window position not working** - Position settings ignored
  - Issue: [#4725](https://github.com/rizonesoft/Notepad3/issues/4725)
  - Analyzed whether it works as designed; fixed
- ✅ **(Q1) BUG: Monitoring log not saved**
  - Issue: [#5037](https://github.com/rizonesoft/Notepad3/issues/5037)
  - Fix: Added `MonitoringLog` to Settings struct with INI load/save in Config.cpp
- ✅ **(Q1) BUG: Find/Replace patterns not updating** - Dropdown not refreshed immediately
  - Issue: [#5134](https://github.com/rizonesoft/Notepad3/issues/5134)
- ✅ **(Q3) BUG: Multiple file positions not saved** - Only last file's bookmarks/caret preserved
  - Issue: [#5151](https://github.com/rizonesoft/Notepad3/issues/5151) - delegated (using grepWin orig)
- ✅ **(Q3) BUG: grepWinNP3 crash** - Right-click search results crashes
  - Issue: [#5158](https://github.com/rizonesoft/Notepad3/issues/5158)
- ✅ **(Q2) BUG: PHP comment toggle** - Ctrl+Q not working in Web Source Code
  - Issue: [#5163](https://github.com/rizonesoft/Notepad3/issues/5163)
- ✅ **(Q1) BUG: Mouse scroll settings not updated**
  - Issue: [#5223](https://github.com/rizonesoft/Notepad3/issues/5223)
  - Fix: Forward `WM_SETTINGCHANGE` to Scintilla to refresh cached scroll parameters
- ✅ **(Q2) BUG: File lock held too long on save** - Blocks FileSystemWatcher
  - Issue: [#5301](https://github.com/rizonesoft/Notepad3/issues/5301)
- ✅ **(Q2) BUG: Folder handle leak** - Can't rename/delete folders with opened files
  - Issue: [#5342](https://github.com/rizonesoft/Notepad3/issues/5342)
- ✅ **(Q1) BUG: Black line in Language menu**
  - Issue: [#5361](https://github.com/rizonesoft/Notepad3/issues/5361)
  - Fix: Removed `WM_UAHNCPAINTMENUPOPUP` from message interception - was using wrong window handle
- ✅ **(Q1) BUG: Typing causes cursor to flash, disappear and reappear** - Regression
  - Issue: [#4942](https://github.com/rizonesoft/Notepad3/issues/4942)
- ✅ **(Q1) BUG: Holding Ctrl+S inserts DC3 characters** - Save shortcut leaks into buffer when repeated
  - Issue: [#5178](https://github.com/rizonesoft/Notepad3/issues/5178)
- ✅ **(Q1) BUG: Redo button stays active after redo stack exhausted**
  - Issue: [#5149](https://github.com/rizonesoft/Notepad3/issues/5149)
- ✅ **(Q1) BUG: Ctrl+Shift+D redo deletes penultimate line and merges with next**
  - Issue: [#5150](https://github.com/rizonesoft/Notepad3/issues/5150)
- ✅ **(Q1) BUG: "Only One Instance per File" doesn't always work**
  - Issues: [#5122](https://github.com/rizonesoft/Notepad3/issues/5122), [#4636](https://github.com/rizonesoft/Notepad3/issues/4636)
- ✅ **(Q1) BUG: New Empty Window prompts to save when nothing to save**
  - Issue: [#5164](https://github.com/rizonesoft/Notepad3/issues/5164)
- ✅ **(Q1) BUG: New Empty Window button broken when AutoLoadMRUFile=true**
  - Issue: [#5174](https://github.com/rizonesoft/Notepad3/issues/5174)
- ✅ **(Q1) BUG: Close-with-unsaved system dialog disappears on second instance close**
  - Issue: [#4945](https://github.com/rizonesoft/Notepad3/issues/4945)
- ✅ **(Q1) BUG: Screen needs manual refresh after opening file with /g switch**
  - Issue: [#5103](https://github.com/rizonesoft/Notepad3/issues/5103)
- ✅ **(Q2) BUG: Filename starting with "- " opens blank file from CLI**
  - Issue: [#5160](https://github.com/rizonesoft/Notepad3/issues/5160)
- ✅ **(Q2) BUG: Selection (Sel) and Occurrences (Occ) status counts incorrect**
  - Issue: [#5176](https://github.com/rizonesoft/Notepad3/issues/5176)
- ✅ **(Q2) BUG: Mixed tiny menu / huge dialog icons across screens with different DPI**
  - Issue: [#3150](https://github.com/rizonesoft/Notepad3/issues/3150)
- ✅ **(Q2) BUG: Scrollbar can't reach bottom when processing very large files**
  - Issue: [#5092](https://github.com/rizonesoft/Notepad3/issues/5092)
- ✅ **(Q2) BUG: Ctrl+Drag&Drop disabled while multi-cursor active**
  - Issue: [#5153](https://github.com/rizonesoft/Notepad3/issues/5153)
- ✅ **(Q2) BUG: Taskbar window order changes after minimize**
  - Issue: [#5159](https://github.com/rizonesoft/Notepad3/issues/5159)
- ✅ **(Q2) BUG: Menu Bar accelerator keys unreliable in non-English locales**
  - Issue: [#5169](https://github.com/rizonesoft/Notepad3/issues/5169)
- ✅ **(Q2) BUG: Taskbar icon refuses to combine/group**
  - Issue: [#5175](https://github.com/rizonesoft/Notepad3/issues/5175)
- ✅ **(Q2) BUG: Regex `{min,max}` quantifier not supported by current grammar**
  - Issue: [#5180](https://github.com/rizonesoft/Notepad3/issues/5180)
- ✅ **(Q2) BUG: Color dialog RGB fields accept only 2 of 3 digits when typed**
  - Issue: [#5185](https://github.com/rizonesoft/Notepad3/issues/5185)
- ✅ **(Q3) QUE: Regex replace issue** - Was no bug but bad regex pattern design (expectation vs. what regex really does)
  - Issue: [#3531](https://github.com/rizonesoft/Notepad3/issues/3531)

### Build and CI

- ✅ **Import-table check in CI** - every Build job runs `Build\scripts\Test-Imports.ps1` on its platform's `Notepad3.exe`, `minipath.exe` and `np3encrypt.exe` after the build: no CRT DLL, no delay-loaded DLL, only the allowlisted direct imports (DLLs only, not functions)
- ✅ **Catch2 unit tests in CI** - the x64 job of `.github/workflows/build.yml` runs `RunUnitTests.ps1 -Architecture x64 -Configuration Release` (Release x64 only, user decision); confirmed on the runner image in rizonesoft/Notepad3 run 50803433627 (432 tests passed)
- ✅ **Code review (high) of `Build\scripts\`** - 10 of 11 findings fixed in `1ba67e3d3` (`Clean.ps1`, `Build.ps1`, `BuildAll.ps1`, `FixARM64OutDir.ps1`, `rc_to_utf8.ps1`, `Test-CppIdioms.ps1`); `AVX2.props` removed and the Docs workflow without a paths filter (user decisions); the `Test-*.ps1` checks and their tests require PowerShell 7. The last finding fixed after it: `Test-CppIdioms.ps1`, `Test-Imports.ps1` and `tests\Test-Imports.Tests.ps1` call vswhere with `-products *`, as `Build.ps1` does, so Build Tools next to Visual Studio are found too
- ✅ **CI Workflow** - MSVC builds (Win32/x64 Release); runs on push/PR to master
- ✅ **ARM64 Build** - Added to CI matrix (Win32/x64/ARM64)
- ✅ **AVX2 Build** - Added x64_AVX2 to CI matrix
  - Issue: [#4240](https://github.com/rizonesoft/Notepad3/issues/4240)

### Won't change

- ❌ **BUG: Minipath options don't save** ([#4116](https://github.com/rizonesoft/Notepad3/issues/4116)) - not reproducible: with `TrackSelect=false` and `FullRowSelect=false` the list view starts without `LVS_EX_TRACKSELECT`, `LVS_EX_ONECLICKACTIVATE` and `LVS_EX_FULLROWSELECT` and shows no hover highlight, with both `true` it has them (Release x64, dark mode, window-message probe); the code is unchanged since the report. A value equal to its default is deleted from the INI on save, and without `SaveSettings` MiniPath still writes that flag and the MRU directory at exit (unit case in `test\test_unit\minipath\TestSettings.cpp`)
- ❌ **Dark scroll bars by theme name instead of patching comctl32** - `FixDarkScrollBar` (`src\DarkMode\DarkMode.cpp`) stays (user decision): its process-wide `OpenNcThemeData` redirect darkens every scroll bar, and does nothing when comctl32 has no such delay-load entry. A per-window `SetWindowTheme(hwnd, L"DarkMode_Explorer", nullptr)` (Notepad4) cannot reach Scintilla's autocomplete list (created on demand in vendored `scintilla\win32\ListBox.cxx`) or the file dialogs, needs the common dialogs' children themed in their hooks, and would move the list views from `ItemsView` to `DarkMode_Explorer`, which changes their selection look
- ❌ **Elevated relaunch strips an unquoted `/u` or `-u`** - `RelaunchElevated` removes `/u` and `-u` and the INI option (`f`, `f0`, `fo`, `fx` after any run of `/` and `-`) as unquoted whole arguments (`_StripElevationArgument`), so `notes -u draft.txt` loses its `-u`; quoting the name avoids it
  - Also accepted: `ExtractFirstArgument` and `_StripElevationArgument` read a backslash before a quote as an escaped quote, as `CommandLineToArgvW` does; producers quote through `Path_AppendQuotedSpaces`, which emits no backslash before a closing quote
  - A fix would filter only before the parser's file list or mirror the switch rules of `ParseCmdLnOption`

- ❌ **(Q3) Windows Spell Checker** - Spellcheck via Windows API
  - Issue: [#5157](https://github.com/rizonesoft/Notepad3/issues/5157)
- ❌ **(Q2) CHR: Ctrl+LAlt+V is used by NP3 - AltGr+V works** - Can't type `}` `@` on non-US keyboards
  - Issue: [#5220](https://github.com/rizonesoft/Notepad3/issues/5220)
- ❌ **(Q2) BUG: Highlight current line broken** - Settings not respected (regression)
  - Issue: [#5270](https://github.com/rizonesoft/Notepad3/issues/5270)
  - A discussion about the limited line-highlight rule language in schema definitions
- ❌ **(Q2) Optimize Syntax Scheme Dialog** - Show detected scheme at top of list
  - Issue: [#5302](https://github.com/rizonesoft/Notepad3/issues/5302)

## Appendix: absent-volume fixture

Implementation plan for the `[AHK todo]` item "Deleted most-recent file at start: absent volume" in [gui-tests-pending.md](gui-tests-pending.md). A `subst` drive stands in for a USB stick: `subst X: /d` makes the drive and its root disappear as unplugging does, without admin rights. Template: `test\test_gui\mru-long-path` (`settings.ini`, `setup.ps1`, `teardown.ps1`, Recent Files read with `IniRead`).

- **Fixture** `test\test_gui\mru-absent-volume`; `settings.ini` with `AutoLoadMRUFile=1`
- **`setup.ps1`:** pick a free drive letter, `subst <X>: <RunDir>\volume`, write `<X>:\recent.txt` and the letter to a file the test reads
- **`test.ahk`:**
  1. Start Notepad3 with `<X>:\recent.txt`, exit: Recent Files entry `01` is that file
  2. `RunWait('subst <X>: /d')`; start without arguments: the create question names `<X>:\recent.txt`; answer No: Untitled; exit: entry `01` is still the file
  3. Control: map the drive again, delete the file, start without arguments, answer No, exit: entry `01` is gone (the present-volume case of `ForgetMissingMostRecent`)
- **`teardown.ps1`:** `subst <X>: /d` when the mapping still exists; the runner calls it after a failed run too, so no drive letter stays behind
- **Traps:**
  - The mapping belongs to the logon session: an elevated process does not see a mapping made non-elevated, so the runner and Notepad3 run at the same level (CI runs only `ci-smoke`)
  - The case needs an absent root, not a missing folder: unmap the drive, never delete `volume`
  - A real card reader without a card fails with `ERROR_NOT_READY` instead; a VHD (`Mount-DiskImage`/`Dismount-DiskImage`) would cover that but needs admin rights, so that part stays a manual check
- **Afterwards:** change the item's marker to `[AHK: mru-absent-volume]`, keep the card-reader remainder as its manual part
