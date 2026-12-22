# GUI tests

AutoHotkey v2 scripts that drive a built Notepad3 through its menu commands,
dialogs and Scintilla messages. CI runs only `ci-smoke`, through
[`TestAhkNotepad3.cmd`](../TestAhkNotepad3.cmd); a failure there fails the build.
The runner and the fixture scripts run on Windows PowerShell 5.1 (`powershell`,
which CI uses) and on PowerShell 7 (`pwsh`); keep them to constructs and ASCII
text both accept.

```powershell
# The fixtures selected in test-selection.md, against bin\Release_x64_v145\Notepad3.exe.
pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1

# Named fixtures, compared with the baseline build in _baseline_exe.
pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests 'suite-*',ci-smoke -Baseline
```

Without fixture names (no `-Tests`, or a bare `-Tests`) the runner reads
`test-selection.md` next to it, a gitignored checklist it creates with nothing
ticked. Every run (also with fixture names) rewrites an existing list to hold
exactly the fixture folders and keeps the ticks, `all fixtures` and the
pattern; a removed or renamed fixture loses its tick, which the runner reports. A ticked `all fixtures` runs every fixture;
otherwise a non-empty `pattern:` line (wildcards, comma-separated) selects;
otherwise the ticked fixtures run.

| Option | Meaning |
|---|---|
| `-Tests a,b,...` | Fixture folders to run in that order, wildcards allowed (`'*'` runs all); default from `test-selection.md`. |
| `-Binary path` | Notepad3.exe to test; its `lng\`, `Themes\` and `np3encrypt.exe` are copied along. |
| `-Case a,b*` | Cases of the one selected [suite](#suites) to run, wildcards allowed. |
| `-Baseline` | Rerun each failed fixture, of a suite its failed cases, on [`_baseline_exe\Notepad3.exe`](_baseline_exe/baseline.md) and classify the failures (see [Results](#results)). |
| `-BaselineAll` | Run every fixture on the baseline too; only this finds `IMPROVED` checks. |
| `-TimeoutSec n` | Per test and build; default 90. A `; timeout: n` line in `test.ahk` overrides it. |
| `-Ahk path` | AutoHotkey v2 executable; default from `%ProgramFiles%\AutoHotkey`. |

The tests take the focus. While a test runs, its script swallows physical key
presses (Pause aborts the test) and some fixtures move the mouse; leave the
desktop alone until the run ends. The runner stops when the desktop is locked,
and a test aborts when Notepad3 loses the foreground before it sends keys or
clicks. A test that changes the clipboard does not restore it.

## Results

Each test prints one line per check: `PASS`, `FAIL`, `WARN` (an environment
limit, the check was skipped), `MANUAL` (cyan: a part that needs a human look, not a failure) or
`INFO` (values for diagnosis). The check name runs up to the first `": "`.

A test is FAIL when a check failed, the script exited non-zero, timed out,
printed no PASS, or showed an AutoHotkey dialog (detected and killed at once);
WARN when it printed WARN lines; MANUAL when its only other lines are MANUAL. A Notepad3 still running from the
run folder after its test is killed and fails the test.

With `-Baseline` a failing check is a `REGRESSION` when the baseline passes it
and `PRE-EXISTING` (yellow, the test rates WARN) when the baseline fails it too.
With `-BaselineAll`, a check only the baseline fails is `IMPROVED` until it is listed in
[`_baseline_exe\baseline.md`](_baseline_exe/baseline.md); listed checks must
pass in the current build. Run a fixture with new or changed checks once with
`-BaselineAll`: `-Baseline` never reruns a passing fixture on the baseline.

Logs stay in `test\test_tmp\gui\<timestamp>\<fixture>[.baseline]\output.log`
next to the files the test produced. Exit codes: 0 all passed, warned or need a manual look, 1 a
test failed, 2 nothing selected, 3 argument or setup error.

## Fixtures

One folder per check. The runner copies the binary and the folder's files
(except `test.ahk`, `setup.ps1`, `teardown.ps1`) into a fresh run folder and starts
`test.ahk` with that folder as argument; Notepad3 never writes into `test_gui`.

| File | Role |
|---|---|
| `test.ahk` | The test; includes [`lib\Np3Gui.ahk`](lib/Np3Gui.ahk) and ends with `Np3Finish()`. |
| `settings.ini` | Passed with `/f`; English UI unless the test is about languages. Fixtures that start without `/f` (child instances, INI discovery and redirects) ship `Notepad3.ini` instead; a redirect must never target a tracked file, since Notepad3 may write its INI on exit. |
| other files | Documents to load and `expected.*` results, compared byte for byte (see [`.gitattributes`](.gitattributes)). |
| `setup.ps1` | Optional, `-RunDir`: generates data before the test (large files, long paths, links). If it throws, the fixture fails with `runner: setup.ps1 failed`, its teardown runs, and the run goes on. |
| `teardown.ps1` | Optional, `-RunDir`: runs after the test even when it timed out. |

`ini-discovery` renames an existing `%APPDATA%\Rizonesoft\Notepad3\Notepad3.ini`
to `Notepad3.ini.np3guitest-backup` during the test and restores it on exit or in
its teardown. Every other fixture changes nothing outside its run folder.

### Suites

A suite runs related checks as cases in one Notepad3 instance, which saves the
start of a fixture per case. Its `test.ahk` calls `Np3Start`, `RunSuite` with
the cases and `Np3Finish`; each case is a function in `cases\<case>.ahk` and
loads its documents from `files\<case>\` with `Np3OpenFile`. Check names start
with `<case> - `, also in `baseline.md`.

- Before each case `Np3Reset` closes the instance's dialogs and starts an empty
  document. A case restores every global setting it changes (the UI language,
  menu toggles); a check that needs a restart or its own INI stays a fixture.
  Dialog options outlive their dialog too: the Find and Replace check boxes
  open with the values the last search left, so a case that sets only some of
  them first sets the rest to a fresh instance's values (`FindDefaults` in
  `suite-find`). A settings dialog's OK stores every value it shows, not only
  the changed ones: Tab Settings also writes the current document's tab width
  and indent into the global settings, so a case changes or restores its
  settings on an empty document after `Np3Reset`.
- A thrown error fails its case (`<case> - exception`) and the next case runs.
  When the reset fails, the remaining cases print `SKIP`, which fails the suite.
- The runner lists the failed and skipped cases; rerun one with `-Case`.

### Index

Automated checks in short; the `MANUAL` lines of a run list what to look at by
hand, and [`manual-checklist.md`](manual-checklist.md) holds them as steps.
Known product failures are in [Known failures](#known-failures).

| Fixture | Automated | Manual remainder |
|---|---|---|
| `admin-tool` | `AdministrationTool.exe` in `[Settings2]`: a name on `PATH` and one in the program directory start without a website box; a name that exists nowhere offers the website. | – |
| `autocomplete-order` | Complete Word lists case variants and non-letter words in upper-case byte order, no duplicates; typing keeps the list. | The selection while typing. |
| `autosave-background` | Periodic autosave while typing, in each file-watching mode, polling only and with a direct write: typing is not held up, the file is saved, no dialog or leftover file; an external change is reported, not overwritten; the saves at suspend and at session end, sent as window messages, also for a read-only and an untitled document; Shift+Esc saves, closes without a question and keeps the window position. | A real suspend and sign-out. |
| `autosave-dialog-options` | Auto-Save and Backup Settings (no menu entry, opened by command): Backup on Auto-Save without Side-by-Side is kept after OK, saved as `AutoSaveOptions=24` and survives a restart. | – |
| `ci-smoke` | CI smoke test: `Notepad3.ini` next to the exe redirects to a copy of `test\config\Notepad3_distrib.ini`, whose toolbar loads; title, About box, language menu filled once; with `SaveSettings=0` the INI is unchanged after exit. | – |
| `cmdline-line-suffix` | `file.txt:99999999999` on the command line offers to create that file; Open at Caret keeps it a missing name (no window, no box), with and without Reuse Window; `file.txt:12:3` at caret opens line 12, column 3; on the command line it shows an error box. | The beep. |
| `cmdline-scheme-flags` | `/h` selects Web Source Code and `/x` XML Document for the file on the command line. | – |
| `colordef-hotspot` | Ctrl+click on `#RRGGBB`/`#AARRGGBB` per `ColorDefHotspot` mode opens the color dialog with the color; OK keeps the text. | The hover tip. |
| `context-menus` | Text, margin, menu bar, status bar and keyboard context menus open at the click point or caret. | The real right-click route; tray icon. |
| `csidl-relative-paths` | `%CSIDL:MYDOCUMENTS%` paths stay relative after a save. | Themes (no path key). |
| `dark-mode-print-default` | Dark Mode toggles and survives a restart; Page Setup's color default follows it. | Look. |
| `dark-mode-setting` | Auto, dark and light save to `WinThemeDarkMode` and survive a restart. | Look. |
| `dialog-placement` | Encoding, Find/Replace and Customize Schemes stay in the work area from off-screen positions. | Second monitor. |
| `encoding-save` | Change Encoding to ANSI and to Windows-1251 converts the text (missing characters become `?`) and saves the expected bytes; UTF-16 LE/BE BOM and Windows-1252 files round-trip after an edit with `AtomicFileSave` 0 and 1 and leave no temporary file; a hidden file is saved and stays hidden. | – |
| `encryption-iv-compat` | Files encrypted with the passphrase and with a master key by the baseline editor, the current editor and `np3encrypt.exe` decrypt in each of the others, by passphrase and by master key; a missing baseline or tool is a WARN. | – |
| `error-msgbox-no-checkbox` | A save error box and the "Save changes?" prompt have no "don't show again" check box; the prompt keeps no gap where it would be. | – |
| `favorites-names` | Add to Favorites with the prefilled, an edited and a non-ASCII name creates the `.lnk`. | Listing in the Favorites dialog. |
| `file-change-dialog-modes` | Each of the five file-watching modes is preselected, saves its `FileWatchingMode` number and survives a restart. | – |
SUITE_ROW
SUITE_ROW
SUITE_ROW
| `forced-encoding-open` | `/e cp1251`, UTF-8 with signature and `.nfo` as OEM load in the expected encoding. | – |
| `fullscreen-restore` | F11 on and off restores position, size, caption and menu; maximized stays maximized. | Second monitor. |
| `ini-discovery` | INI next to the exe beats `%APPDATA%`; without any, Save Settings creates one next to the exe. | – |
| `ini-old-version` | `SettingsVersion` below 5 loads zoom, long-line marker and file watching. | – |
| `ini-readonly-save` | Save Settings on a read-only INI asks, saves and restores read-only. | – |
| `ini-redirect-uncreatable` | A redirect to a name a folder occupies: one error box at start, the redirecting INI's settings apply, save commands except Save Settings Now disabled, Save Settings Now repeats the error, the INI unchanged after it and after exit. | – |
| `ini-values-clamped` | Zoom, long-line limit, opacity, `FileCheckInterval`, `IMEInteraction` in and out of range. | – |
| `ini-webtemplate-filters` | `WebTemplate1`, `FileDlgFilters` and `BitmapDefault` load. | Toolbar bitmap look. |
| `lexer-encoding-list-language` | Select Scheme and encoding lists order linguistically in en-US and de-DE. | Non-Latin languages. |
| `log-monitor` | `/l` starts Monitoring Log: read-only, the document follows single appends and a 100-line burst to the end; the menu turns it off (the INI's watching mode applies) and on; a deleted log re-created within the retry time is followed, one that stays deleted ends monitoring. | – |
| `long-and-short-path` | A path over 260 characters and an 8.3 name open with the long name in the title. | – |
SUITE_ROW
SUITE_ROW
| `menu-toolbar-states` | Checked and enabled states of Word Wrap, Pin on Top, zoom, Toggle View and the View submenus in menu and toolbar. | Look. |
| `mru-bookmarks` | 150 bookmarks on lines 10000 and beyond (an 899-character list) are saved as `BMRK01` and return on the same lines when the file is opened again. | – |
| `mru-long-path` | A path over 4100 characters is kept whole in Recent Files after a restart, in the INI and the Open Recent File dialog, and opens from there. | – |
| `msgbox-system-error` | Locked and read-only save errors show the system text and the layout. | DPI change across monitors. |
| `new-window-folder-line` | New Window with `file.txt:12` opens at line 12; with a folder, the Open dialog without a jump. | The dialog's start folder. |
| `open-at-caret-kinds` | Open at caret on a file, a folder and a missing name, with and without Reuse Window. | The beep; `file:///` Ctrl+click. |
| `open-at-caret-nonascii` | Open at caret, Alt+click and Ctrl+click on non-ASCII paths. | Link underline. |
| `open-lnk` | A `.lnk` opens its target, from the command line and the Open dialog; with `/ns`, opening a file another window shows offers that window. | – |
| `recent-favorites-icons` | Recent Files and Favorites with many entries close early without a crash; icons load. | Icon look. |
SUITE_ROW
SUITE_ROW
SUITE_ROW
| `style-parsers` | INI style values: whitespace and caret size, relative font sizes, extra line spacing, a style's font, weight, stretch, case and charset; `size:abc` falls back to whitespace 2 and caret 1. | Look on screen; font dialog; `[Styles]` keys on save. |
| `suite-dialogs` | Cases: `customize-schemes-clamp` (Alpha and stroke width beyond range are clamped; margin style edits apply); `customize-schemes-font` (Select Font for the global default, the lexer default and a style; foreground and background apply); `resizable-dialogs` (Encoding, Recent Files, Favorites, Add to Favorites and Open With grow and shrink); `run-dialog` (`%ENVVAR%` command runs; Browse starts at the expanded path; a long command arrives whole); `settings-dialog-limits` (Long Lines Settings shows a 40-column list again; Tab Settings clamps width 0 to 1 and indent 5000 to 1024); `theme-menu` (Each theme is selectable and the only checked one); `theme-readonly-switch` (Leaving a read-only theme: no box without a style change; with one, the export error names the file and the switch goes on). | customize-schemes-clamp: How clamped values look; customize-schemes-font: Rendering; resizable-dialogs: Two-pane dialogs; run-dialog: Browse elsewhere; theme-menu: Menu look. |
| `suite-editing` | Cases: `edit-commands` (Go To beyond the end, Align, Pad with Spaces, Split Lines, line comments); `column-wrap` (at 20 on the document and a selection); `line-comments` (add, remove, toggle on a selection; Ctrl+Q); `codec-commands` (Base64 Decode with and without padding; URL Encode and Decode of 1000 blanks, 700 CJK and 5000 ASCII characters); `sort-lines-options` (selection, whole document, rectangular column sort with duplicate, unique and blank-line options); `sort-lines-collation` (umlauts, `ß`, case and numbers in standard, case-insensitive and logical sort per language); `sort-lines-invalid-utf8` (invalid UTF-8 bytes stay; no line lost); `text-conversions` (Tabs to Spaces and Spaces to Tabs, Column Wrap without selection, Align left, right, center, justify: text, selection, Undo); `swap-autoclose` (Swap with forward, backward and empty selection; typed quote and brackets enclose a word and a 250-character selection); `bookmarks-changehistory` (bookmark toggle, next, previous, clear; change-history next and previous); `folding-commands` (Toggle All Folds, fold and expand at the caret, fold navigation keys); `comments-per-language` (line and stream comments in C++, VB, Python, Batch, XML and HTML with PHP and JavaScript). | Brace highlighting; fold margin clicks. |
| `suite-file-watch` | Cases: `file-watch-modes` (Message box, auto-reload and silent modes on quick external changes; a reload keeps the caret; no stale state after File > New); `file-watch-recreate` (Delete and re-create (atomic save) reloads); `file-watch-readonly` (The read-only attribute set elsewhere shows at the next edit, unwatched at the next save); `file-watch-overwrite` (With watching off, a save over an external change asks); `file-lock` (Lock File holds after Save, Reload and Save As; a file open elsewhere shows an error box); `file-size-question` (A file above `FileLoadWarningMB` asks once at the open and before an automatic reload). | – |
| `suite-find` | Cases: `find-box-patterns` (The find box keeps `*.txt` (wildcard) and `C:\\temp` (transform backslashes) over three reopens; Ctrl+F3 after a wildcard search finds the literal selection); `find-next-prev-close` (F3, Shift+F3, Ctrl+F3 in the dialog and editor; closing keeps selection and scroll; Replace wraps with one prompt); `find-nonascii-selection` (A non-ASCII selection fills the find box in UTF-8 and ANSI documents; Replace All uses the typed text); `find-statusbar` (Status bar found, wrapped and not-found symbols in both directions; invalid regex box); `mark-occurrences-large` (Mark Occurrences and Find Next on a 120 000-line file); `mark-occurrences-long-word` (Mark Occurrences of the current word: a 5000-letter word marks nothing and Notepad3 keeps running; a short word is marked); `regex-backward` (Regex Find Previous in reverse order, adjacent matches (also plain), zero-length `^`/`$` (also from position 0), `\K`, Replace with `$1` after a backward find, a 22 MB file under 5 s); `regex-replace` (Replace in Selection leaves a match crossing the selection end alone; `\xHH`, `\uHHHH` and `\b` next to `$1` keep the following character and give a backspace; `${a_b}`; whole word with `a\.b` and `a.b`); `replace-statusbar` (Replace dialog status line after a failed Replace, Replace All and Replace in Selection, each with its "No match found" box). | Scrolling; Find box coloring. |
| `suite-load` | Cases: `binary-extension-warnings` (A text file named `.iso` or `.pdb` gets no line-ending or indentation warning, `.txt` gets both; a space-indented `.obj` keeps Use Tabs off); `encoding-load` (UTF-16 LE and BE with and without BOM, invalid UTF-8, a binary file and detected Windows-1251 load with the expected encoding (status bar) and text and no message box; a BOM-only file loads empty as UTF-16 LE BOM); `modeline-fill-column` (Emacs `fill-column`: 72 sets one edge line; an unquoted 129-character `7 7 7 ...` sets column 7 and keeps running; a quoted 130-character list sets its first 10 columns); `modelines-encoding` (Vim and Emacs modelines set tabs and wrap; large UTF-8 and ANSI files detect their encoding); `encrypted-load` (Wrong passphrase or master key: Retry, raw data, or the previous document; a canceled Open dialog keeps the encryption); `missing-file` (The question to create it, answered No and Yes). | – |
| `web-actions-envvar` | Web actions with `%ENVVAR%` and `${SEL}` or `%s` start the expanded target. | – |
| `zoom-tooltip-limits` | The zoom calltip at both limits for each `ZoomTooltipPosition`; the zoom stays at the limit. | Readability; second monitor. |

### Not automated

- Customize Schemes: how colours with alpha render in dark and light mode.
- The hover tip of a `file:///` URL.
- MiniPath.

### Known failures

Product bugs a fixture reports on purpose; the check stays failing until the
product is fixed. None is known.

`context-menus` opens the margin menu at the real mouse cursor: moving the mouse during the
test fails that check.

## Writing and fixing fixtures

Start from the closest fixture. The library's functions are documented in
[`lib\Np3Gui.ahk`](lib/Np3Gui.ahk).

- **Ids, not text:** commands from `language\common_res.h` (`IDM_*`, `CMD_*`),
  dialog controls from `language\np3_en_us\*.rc`; en-US strings only for checks
  of message text.
- **Messages over input:** prefer `Np3Cmd` (posted, for commands that open a
  modal dialog), `Np3CmdSync` (returns after the command ran), dialog helpers
  and posted window messages. Real input only through `SafeSend`, `SafeClick`
  and `SafeMouseMove`.
- **Pointers across processes:** Scintilla messages with a buffer go through
  `SciRemote`; `GetDocText`/`SetDocText` use it, not the clipboard.
- **Expected dialogs by title or text:** `WaitDlg("")` returns any dialog of the
  process, so a box that an earlier step left open passes as the expected one,
  and the failure shows up steps later. Answer every box a step raises
  (`encrypted-load`).
- **Menu states** are set on `WM_INITMENU`; call `RefreshMenus` before
  `MenuState`/`MenuChecked`.
- **The status bar is owner-drawn:** read it with `StatusText`, not
  `StatusBarGetText`.
- **Coordinates:** test scripts run per-monitor-v2 aware like Notepad3;
  `[Window]` INI keys carry the virtual-screen size in physical pixels.
- **Child instances** (New Window, open at caret) start without `/f` and read
  `Notepad3.ini` next to the exe: ship that name, and close them yourself.
- **Message box layouts:** only the Yes/No/Cancel InfoBox (`IDD_MUI_INFOBOX4`
  in `language\np3_en_us\dialogs_en_us.rc`) puts the "don't display again"
  check box between text and buttons; the other templates keep it in the
  button row.
- **Helpers inside a suite case** share every variable that the case function
  also assigns (AutoHotkey v2 nested functions); declare a helper's own
  variable `local` when the names collide. A parameter or variable also hides
  a helper of the same name, ignoring case (`caret` hides `Caret()`): the call
  fails with "has no method named Call".
- **`Sort()`** takes a trailing delimiter as the last item's end, not as an
  empty item: to compare the line sets of texts that can end in an empty line,
  append a delimiter to both (`sort-lines-options`).
- **A 32-bit Notepad3** (`-Binary` of an x86 build): a direct `SendMessage`
  result arrives zero-extended, so `-1` reads as `4294967295` (`Sci()` corrects
  it through `Np3Result`), and a structure written into Notepad3's memory needs
  the x86 layout (`Np3Is32`).
- **Writing a watched file:** append with `FileOpen(path, "a")`, not
  `FileAppend`: a reload during a `FileAppend` failed with a sharing violation
  and an error box (`log-monitor`).
- **Syntax check without running:** `AutoHotkey64.exe /ErrorStdOut /Validate test.ahk`.
- Mark what cannot be automated with `Manual` and give it an item in
  [`manual-checklist.md`](manual-checklist.md), environment limits with `Warn`,
  and print the values that decide an unclear failure with `Info`.

## Triage

1. Rerun the fixture alone and read its `output.log` and run folder.
2. Run it with `-Baseline`: `REGRESSION` points at the current build,
   `PRE-EXISTING` at an older bug, a failure in both runs of the same way often at
   the test.
3. Decide from the source which side is wrong. Fix a test only with evidence
   from the code; leave a product bug failing and list it under
   [Known failures](#known-failures).
