# Pending GUI tests

Manual checks for C++ migration batches that the test runners do not cover, deferred after the migration closed (TODO.md, "Deferred GUI checks of the C++ migration"). Tick an item when it passes; remove a batch's section once all of its items pass.

Markers: `[AHK: <fixture>]` — an AutoHotkey fixture (`test\test_gui`, `minipath/…` in `minipath\test\test_gui`, `suite/case` for a suite case) covers the item, or its automatable part; what is left needs a person (a second monitor, real mouse input, a beep, the look). `[AHK todo]` — the item, or its open part, can be automated; a named fixture is the one to extend. `[HUMAN]` — needs a person: a UAC prompt, a sound, the look, real mouse input, or a special build, machine, share or Windows setting; next to an `[AHK …]` marker it applies to the part after "By hand:". Unmarked items are build checks without a GUI.

## File hyperlink in the browser, main accelerators in their own file

- [ ] [AHK todo] Ctrl+click a `file:///` hyperlink to an existing file with `HyperlinkShellExURLWithApp` empty, and once with a browser set: it opens, and the launched process's working directory is the file's folder (Process Explorer), not a `file://` path.
- [ ] [AHK todo] A linked Release build: Ctrl+Shift+1 to 3, Ctrl+N, Ctrl+F and a few other main-window shortcuts work (the table is in `src\Accelerators.rc`).

## Sort Lines: no rectangular padding, Shuffle keeps empty lines in place

- [ ] [AHK: suite-editing/sort-lines-options] Run `suite-editing` (cases `sort-lines-options`: rectangular sort of short lines, Shuffle with the remove options checked).
- [ ] [AHK todo: suite-editing/sort-lines-options] By hand: a rectangular selection reaching past short lines, sorted with and without column sort and remove blank lines: no trailing spaces are added, and the rectangle (with virtual space) is back at its columns. Shuffle on a full-line and on a rectangular selection with empty lines: the empty lines move among the others; undo restores the text in one step.

## Unchecked allocations: info box, settings path buffer, Sort Lines

- [ ] [AHK: msgbox-system-error] Message boxes with a system error text (save to a read-only folder, file locked by another process): text, layout and the "don't show again" check box are as before; resize the window across monitors with different DPI while one is open. Automated by `msgbox-system-error` (passes); by hand: the resize across monitors.
- [x] [AHK: ini-webtemplate-filters] Start with an INI that sets `WebTemplate1`, `FileDlgFilters` and the toolbar bitmaps: the values load.
- [x] [AHK: suite-editing/sort-lines-options] Sort Lines on a selection, on the whole document (no selection) and on a rectangular selection with column sort, each with remove duplicates, unique-only and remove blank lines: results and the selection afterwards are as before.
- [x] [AHK: suite-editing/sort-lines-invalid-utf8] Sort Lines on a UTF-8 document with invalid bytes (paste part of a binary file): no line is cut or replaced by another; the invalid bytes stay as they are (`suite-editing` case `sort-lines-invalid-utf8`).

## One comparison rule per intent (continuation item 17)

- [ ] [AHK todo: autocomplete-order] Autocomplete: words that differ only in case or start with non-letters are listed in ASCII upper-case byte order after the typed root, the list keeps the selection while typing, and no word appears twice. Automated by `autocomplete-order` (passes); by hand: the selection while typing.
- [x] [AHK: suite-editing/sort-lines-collation] Sort Lines with umlauts, `ß`, mixed case and numbers: the standard and case-insensitive modes order as before; logical mode orders numbers by value and follows the selected Notepad3 language.
- [x] [AHK: lexer-encoding-list-language] Switch the UI language (for example German, then English): the lexer list (Select Scheme) and the encoding list are ordered linguistically and case-insensitively in that language.

## Standard `min`, `max` and `clamp` (continuation item 7)

- [x] [AHK: ini-values-clamped] Start with a non-default `Notepad3.ini` (zoom, long-line limit, opacity, `FileCheckInterval`, `IMEInteraction`): the values load, and out-of-range entries are still clamped.
- [ ] [AHK: dialog-placement] Dialogs larger than the work area, and on a second monitor (Encoding, Find/Replace, Customize Schemes): placement is correct. Automated by `dialog-placement` (passes); by hand: the second monitor.
- [ ] [AHK: zoom-tooltip-limits] Zoom in and out to the limits: the zoom tooltip is positioned correctly. Automated by `zoom-tooltip-limits`: all pass but `mode 1 at 10 % - calltip at the upper right`, which fails in the baseline too.
- [x] [AHK: suite-dialogs/customize-schemes-clamp] Customize Schemes: alpha and stroke-width values beyond their range are clamped; the margin style can be edited.
- [x] [AHK: suite-dialogs/theme-menu] A theme can be selected from the theme menu.
- [ ] [AHK todo: suite-editing/edit-commands] Edit commands: Go To Line beyond the end, Align, Pad with Spaces, Split Lines, Sort Lines, toggle line comments, brace highlighting. Automated by the `suite-editing` cases `edit-commands` and `sort-lines-*` (passed as fixtures); by hand: brace highlighting.
- [x] [AHK: suite-find/mark-occurrences-large] Mark all occurrences, and Find Next on a large file.
- [x] [AHK: suite-load/modelines-encoding] A file with Vim or Emacs modelines opens with its settings applied; encoding detection works on large files.

## Function-like macros, groups 1 and 2 (continuation item 6), and the item 3 constants

- [ ] [AHK: suite-file-watch/file-watch-modes] Change the open file outside Notepad3 in each file-watching mode (message box, auto-reload, silent indicator), several times in quick succession: one prompt or reload per change, and no stuck state afterwards. Automated by the `suite-file-watch` case `file-watch-modes`: the mode checks pass; after the silent indicator, File New asks nothing (passes on Release x64 and x86).
- [x] [AHK: suite-file-watch/file-watch-recreate] Delete and re-create the open file (atomic save from another editor): the document reloads.
- [ ] [AHK: colordef-hotspot] Color definitions in a document (`#RRGGBB`, `#AARRGGBB`) with each `ColorDefHotspot` mode (1 ARGB, 2 RGBA, 3 BGRA): the hover tip shows the right color, and Ctrl+click opens the color dialog with it. Automated by `colordef-hotspot` (passes); by hand: the hover tip.
- [ ] [AHK todo: style-parsers] Customize Schemes: colors with and without alpha (`fore:#80FF0000`), dark mode on and off: styles, current-line highlight, caret and whitespace colors render as before.
- [x] [AHK: suite-editing/bookmarks-changehistory] Bookmarks: toggle, Next and Previous, clear all; change-history markers: Next and Previous.
- [x] [AHK: ini-old-version] An INI from an older version (`SettingsVersion` below 5) loads its zoom, long-line marker and file-watching settings as before.

## Scoped enumerations (continuation item 3)

- [x] [AHK: file-change-dialog-modes] File Change Notification dialog: each of the five modes is preselected correctly, saves, and survives a restart (`FileWatchingMode` in the INI keeps its number).
- [x] [AHK: dark-mode-setting] Dark mode setting (auto, dark, light) switches, saves and survives a restart (`WinThemeDarkMode` in the INI keeps its number).
- [x] [AHK: suite-editing/folding-commands] Folding: Toggle All Folds, Expand All, fold/expand at the caret, and the fold navigation keys (next/previous fold point, fold and expand the current one).
- [x] [AHK: suite-editing/line-comments] Line comments: add, remove and toggle on a selection.
- [ ] [AHK todo: suite-dialogs/resizable-dialogs] Resizable dialogs grow and shrink as before, including the ones that resize in one direction only and the two-pane ones. Automated by the `suite-dialogs` case `resizable-dialogs` (passed as a fixture); by hand: the two-pane dialogs.
- [x] [AHK: fullscreen-restore] Full-screen mode on and off restores the window position.
- [x] [AHK: suite-dialogs/customize-schemes-font] Customize Schemes: Select Font for the global default, the current lexer's default and a normal style; foreground and background colors apply.
- [ ] [AHK: suite-find/find-statusbar] Find/Replace: the status bar reports found, not found and wrapped in both directions; typing a search text that has no match, and an invalid regex, shows the matching indication in the dialog. Automated by the `suite-find` case `find-statusbar` (passed as a fixture); by hand: the find box coloring.

## Win32 buffer helpers (continuation item 1)

- [x] [AHK: suite-dialogs/run-dialog] Run dialog: a command with `%ENVVAR%` runs; Browse opens the file dialog at the expanded command; a command of several hundred characters is read whole.
- [x] [AHK: favorites-names] Add to Favorites: the prefilled name, an edited name and a name with non-ASCII characters create the matching `.lnk`.
- [ ] [AHK: admin-tool] Administration tool (`AdministrationTool.exe` in `[Settings2]`): a name on `PATH` starts it; a name not on `PATH` falls back to the program directory. Both start (fixture `admin-tool`), but `DialogAdminExe` (`src\Dialogs.cpp`) then always shows "No administration executable found / Check website?", also after a successful launch, and the program-directory fallback does not check that the file exists; open until that is decided.
- [x] [AHK: suite-find/find-nonascii-selection] Find/Replace: a selection with non-ASCII text in a UTF-8 and in an ANSI document fills the find box correctly; typed find and replace texts are used as typed.
- [x] [AHK: open-at-caret-nonascii] Open the file name at the caret, and Ctrl+click a file path, both with non-ASCII characters.
- [ ] [AHK todo] [HUMAN] Hover over a `file:///` URL with non-ASCII and `%20` characters: the tip names the file and its state. By hand: the text of the tip.
- [x] [AHK: web-actions-envvar] Web actions 1 and 2 with a `%ENVVAR%` in the template launch the expanded URL.
- [ ] [AHK: long-and-short-path] Open a file in a folder path longer than 260 characters, and a file given by its 8.3 short name: the title shows the long name. Automated by `long-and-short-path`: the long path passes; the 8.3 check is skipped on a volume without short names.

## Function-like macros, groups 3 and 4 (continuation item 6)

- [x] [AHK: menu-toolbar-states] Menus and toolbar: Word Wrap, Pin on Top, zoom in/out/reset and Toggle View show the right checked and enabled state; View > Mark Occurrences, Highlight Current Line, Change History and Color Definition Hotspots submenus are checked by position as before.
- [x] [AHK: dark-mode-print-default] View > Dark Mode toggles and survives a restart; the print color mode default follows it on a fresh INI.
- [ ] [AHK: context-menus] Context menus: right-click in the text, the margin, the menu bar and the tray icon, and Shift+F10 (no mouse position): each menu opens at the right place. Automated by `context-menus` (passes); by hand: the real right-click and the tray icon.
- [x] [AHK: suite-find/find-next-prev-close] Find/Replace: Find Next and Find Previous (F3, Shift+F3, Ctrl+F3), then close the dialog: the selection and scroll position stay where the search left them; Replace with wrap-around asks once and continues.
- [x] [AHK: suite-editing/comments-per-language] Toggle line comment and stream comment in C++, VB, Python, Batch, HTML with embedded PHP and JavaScript, and XML: the comment strings are the language's.
- [x] [AHK: suite-editing/column-wrap] Column Wrap (Ctrl+Shift+W) on text with tabs, punctuation and several line breaks: the result is the same as before.
- [x] [AHK: forced-encoding-open] Open a file with a forced encoding (`/e`), a UTF-8 file with signature and a `.nfo` file with `LoadNFOasOEM`: each loads in the expected encoding.
- [x] [AHK: error-msgbox-no-checkbox] An error message (for example saving to a folder without write access) shows no "do not show again" checkbox.

## `[[nodiscard]]` for PathLib and result types (continuation items 8 and 9)

- [x] [AHK: ini-discovery] Start without an INI next to Notepad3.exe and with an INI in `%APPDATA%\Rizonesoft\Notepad3`: the found INI loads; with none, Save Settings creates `Notepad3.ini` next to the executable.
- [x] [AHK: ini-readonly-save] A read-only INI: Save Settings asks to override, saves, and the file is read-only again afterwards.
- [x] [AHK: open-lnk] Open a `.lnk` file: the link target loads.
- [ ] [AHK: open-at-caret-kinds] Ctrl+click or "Open file at caret" on a file path, a folder path and a non-existing name: the file opens, the folder behaves as before, the missing name beeps. Automated by `open-at-caret-kinds` (passes); by hand: the beep.
- [x] [AHK: new-window-folder-line] File > New Window with a selected folder path and with a selected `file.txt:12`: the folder opens without a line jump; the file opens at line 12.
- [ ] [AHK todo: csidl-relative-paths] Settings with `%CSIDL:MYDOCUMENTS%`-relative paths (themes, favorites) stay relative after a save. Automated by `csidl-relative-paths` (passes); by hand: themes.

## `std::atomic` worker state (continuation item 2)

- [ ] [AHK: suite-file-watch/file-watch-modes] Edit the open file in another program with file watching on (both "notify" and "auto-reload" modes): Notepad3 notices the change; closing the file or switching files while a change is pending neither crashes nor reports a stale change.
- [x] [AHK: recent-favorites-icons] Open the Recent Files dialog and Favorites with many entries and close them while icons are still loading: the icons fill in, closing early does not crash.

## MiniPath phase M1: idioms, `bool`, `enum class` (continuation item 15)

- [ ] [AHK: minipath/smoke-language] Build MiniPath Win32 and x64 (linked) and start each: the window, toolbar, drive box and status bar appear as before; the language follows the configured one.
- [ ] [AHK todo: minipath/settings-roundtrip] Options dialog: toggle several check boxes (single click, track select, full-row select, recycle bin, confirm delete, always on top, minimize to tray) and toggle transparency (Ctrl+U, no Options check box), close, restart: the settings persist; the INI holds only values that differ from the defaults.
- [ ] [AHK todo: minipath/launch-target] Target application dialog: switch between "always run", "send drop message" and "DDE", and toggle "launch target"; reopen the dialog and restart: the selection persists; the context menu's "Open with ..." entry shows the target name.
- [ ] [AHK todo: minipath/navigation-fileops] Filter dialog: set a filter, a negative filter and the default/custom colors; the list filters and colors entries; the toolbar filter button and "Show all" menu state follow.
- [ ] [AHK todo] Context menus: enabled and checked states of the item and list background menus follow the selection (for example Quick View only with a file selected and a Quick View program set).
- [ ] [AHK todo: minipath/navigation-fileops] Directory list: sort by name, size, type and date, reverse order; hidden files fade (unless `NoFadeHidden`); history back and forward; delete the last item in a folder: the focus moves to the new last item; Page Down at the end of a long folder.
- [ ] [AHK todo] Transparent mode with a lower focus-lost opacity: the window uses the lower of the two when it loses focus.
- [ ] [AHK todo] Move the saved window position off-screen in the INI and start: the window snaps into the work area with a width no larger than its height.
- [ ] [AHK todo: minipath/smoke-language] `ToolbarLook=5` (and `-1`) in the INI's `[Settings2]`: the toolbar uses look 2 (and 0).
- [ ] [AHK todo: minipath/navigation-fileops] Open With dialog, Copy/Move, rename, new directory, Quick View, drag a file out of the list, minimize to the tray and restore: unchanged.

## MiniPath phases M2, M3 and M6: ordinal comparisons, launches, INI guards, DLL hardening (continuation item 15)

- [x] Linked build Win32 and x64: `dumpbin /loadconfig minipath.exe` shows the dependent load flag 0x800, as for `Notepad3.exe`.
- [ ] [AHK: minipath/smoke-language] Language: with `PreferredLanguageLocaleName` set to an installed language DLL (for example `de-DE`), MiniPath starts in that language; with an unknown locale it shows the "not available" warning once and falls back to English.
- [ ] [AHK todo: minipath/settings-roundtrip] Quick View with a file whose name has blanks, on a volume without 8.3 names (or with 8.3 creation disabled), and through a `.lnk` to such a file: the viewer receives the whole quoted name.
- [ ] [AHK todo: minipath/launch-target] Open With: open a file with blanks in its name (and a `.lnk` to it) with a program from the Open With list: the program receives the whole quoted name.
- [ ] [AHK todo: minipath/navigation-fileops] Filter: "*.*" and an empty filter show all files; a typed filter that matches a stored filter (any case) checks that menu entry, also for the negative form ("-" prefix); the toolbar filter button and file count text follow.
- [ ] [AHK todo: minipath/settings-roundtrip] Settings: change and restore Quick View path/parameters, toolbar buttons and the Open With directory: the INI holds only values that differ from the defaults; an INI path of `*?` still asks for the INI location.
- [ ] [AHK todo] Toolbar labels: `[Toolbar Labels]` entries with text and with `(none)` (any case) show or hide the labels as before.
- [ ] [AHK todo: minipath/navigation-fileops] Parent directory: `..` at a drive root and in a subfolder, `.` in the address/run field: behave as before.
- [ ] [AHK todo] Second instance and target application: starting MiniPath again activates the running window; with a target application window class set, MiniPath snaps to and sends files to it.
- [ ] [AHK todo: minipath/settings-roundtrip] INI cache: change options, filters, history and MRU (Copy/Move list), target application settings, close and restart: everything persists; read-only INI: MiniPath does not crash.

## MiniPath phase M4: shared PathLib, path comparisons (continuation item 15)

- [x] Linked build of Notepad3 and MiniPath, Win32 and x64: both link (MiniPath links `PathLib.cpp`).
- [ ] [AHK todo: minipath/settings-roundtrip] Favorites: in Options, re-enter the favorites directory with different case or a trailing blank: the "use Notepad3's favorites" setting stays; a different directory clears it.
- [ ] [AHK: minipath/navigation-fileops] Copy/Move: copy a file twice to the same destination typed in different case: the destination list holds one entry.
- [ ] [AHK: minipath/navigation-fileops] History: navigate into a folder, then to the same folder typed in different case: Back does not stop at a duplicate.
- [ ] [AHK todo: minipath/navigation-fileops] Select item: after renaming or creating a file in the current folder (and in a folder with an 8.3 short name), MiniPath selects that file.

## MiniPath long-path phase 2: globals and settings as `std::wstring` (continuation item 15)

- [ ] [AHK todo: minipath/settings-roundtrip] Linked build of MiniPath, Win32 and x64; start each with an existing `minipath.ini`: favorites, Open With directory, Quick View viewer, toolbar bitmaps, filter and target application load as before.
- [ ] [AHK: minipath/settings-roundtrip] Quick View: in Options set a viewer with parameters (for example `"C:\Tools\viewer.exe" -x`), save settings, restart: both survive, and the INI holds `Quikview.exe=` and `QuikviewParams=` separately; clearing the parameters keeps the viewer. Quick View (F3 equivalent) opens the selected file in it.
- [ ] [AHK: minipath/settings-roundtrip] Saved paths: with MiniPath on a drive other than Program Files, saved favorites and Open With directories are application-relative (`fav\`), on the Program Files drive absolute; both load back.
- [ ] [AHK: minipath/ini-discovery] INI discovery: start with `/f` and a relative, an absolute and a directory INI path, and with a redirect (`[minipath] minipath.ini=...`) in the INI: MiniPath uses the expected file (Ctrl+F12 or "Open INI file" opens it); Save Settings works without an INI (creates the second candidate).
- [ ] [AHK: minipath/launch-target] Launch target: open a file with the configured target (Notepad3), a file with blanks in its name, and, in "launch" mode without target, a `.lnk` to a file: the link's target opens.
- [ ] [AHK todo: minipath/launch-target] Find target window dialog and the target dialog's Browse: the picked program appears quoted and application-relative where possible.
- [ ] [AHK todo] Open With: "Browse" for the directory updates the list; the language DLL still loads (MiniPath in another language).

## Conversion range check and UTF-16 load buffer (continuation item 10)

- [x] Linked build of Notepad3, Win32 and x64.
- [ ] [AHK: suite-editing/text-conversions, suite-editing/column-wrap] Tabs to Spaces, Spaces to Tabs (with and without "indenting whitespace only") and Wrap to Column on a selection and, for Wrap, without one: results and selection as before; Undo restores the text. Automated by the `suite-editing` case `text-conversions` (passes on Release x64); by hand: Wrap on a selection.
- [x] [AHK: suite-editing/text-conversions] Align (left, right, center, justify) on a few lines: results as before. Automated by the `suite-editing` case `text-conversions` (passes on Release x64).
- [x] [AHK: encoding-save] Change Encoding (for example UTF-8 to ANSI and to a code page such as 1251) with non-ASCII text: converts as before. Automated by `encoding-save` (passes on Release x64 and x86) (Change Encoding to ANSI and Windows-1251, saved bytes).
- [ ] [AHK: suite-load/encoding-load] Load a UTF-16 LE and BE file (with and without BOM, and a BOM-only file), an invalid-UTF-8 file (ANSI fallback), a binary file and a file in an 8-bit code page: each loads as before. Automated by the `suite-load` case `encoding-load` (passes on Release x64); the BOM-only file loads without a box (passes on Release x64 and x86).
- [ ] [AHK todo] Optional, needs about 1 GB of free memory: an ANSI (code page, not UTF-8) or UTF-16 file of about 750 MB loads instead of failing with an error.

## Last unchecked `AllocMem` results (migration-plan open point)

- [x] Linked build of Notepad3, Win32 and x64.
- [x] [AHK: suite-editing/swap-autoclose] Edit > Swap (Ctrl+K) with a selection and with an empty selection: text and clipboard swap as before; Undo restores the text. Automated by the `suite-editing` case `swap-autoclose` (passes on Release x64); per the code an empty selection swaps nothing (the `IDM_EDIT_SWAP` handler needs a selection), and the fixture checks that.
- [x] [AHK: suite-editing/swap-autoclose] With auto-close quotes and brackets on, select a word (and a selection longer than 200 characters) and type `"`, `(`, `[`, `{`: the selection is enclosed as before. Automated by the `suite-editing` case `swap-autoclose` (passes on Release x64).

## Sort Lines keeps invalid UTF-8 (migration-plan open point)

- [x] Linked build of Notepad3, Win32 and x64.
- [ ] [AHK todo: suite-editing/sort-lines-collation] Sort lines ascending, descending, with column sort and logical order, on non-ASCII text: results as before; Undo restores the original order.
- [x] [AHK: suite-editing/sort-lines-invalid-utf8] A document holding invalid UTF-8 bytes (set through Scintilla by the `suite-editing` case `sort-lines-invalid-utf8`): after sorting and Save, the bytes stay.
- [ ] [AHK: suite-editing/sort-lines-options] Sort Lines with "remove duplicates", "unique only" and "merge duplicates", with blank-line removal, and on a rectangular selection: results as before.

## MiniPath long-path phase 3: directory list (continuation item 15)

Automated on x64 by `minipath\test\test_gui` (navigation, rename, copy, launches); by hand:

- [ ] [AHK: minipath, all fixtures] Win32 build: `RunGuiTests.ps1 -Binary bin\Release_x86_v145\minipath.exe -Tests '*'` passes.
- [ ] [AHK todo] Drive box: pick another drive and back; the list and title follow.
- [ ] [AHK todo] "Run w/ Arguments..." with a selected file whose name holds a blank: the command line shows the name quoted.
- [ ] [AHK todo] Drag a file from the list to Explorer and to Notepad3; Copy Name (context menu) copies the full path.
- [ ] [AHK todo] Next/previous file toolbar buttons over a folder with links to folders.

## MiniPath long-path phase 4: `Helpers.cpp` (continuation item 15)

Automated on x64 by `minipath\test\test_gui` after the linked build; by hand:

- [ ] [AHK todo] Command line: `minipath.exe /f <ini> /m *.txt <folder>` and `/p 10,10,600,400`: INI, filter, position and folder apply.
- [ ] [AHK todo] "Run w/ Arguments...": Browse keeps the arguments after the picked program; `/<folder>` opens the folder; a program with arguments starts.
- [ ] [AHK todo: minipath/settings-roundtrip] Options > Programs: Quick View browse keeps its parameters; Find Window shows the module path of the picked window.
- [ ] [AHK todo: minipath/launch-target] Links: open a link to a file (launches the target), a link to a folder (navigates), Go to Target (Alt+G) and Open With onto a link to a folder (copies there).
- [ ] [AHK todo: minipath/navigation-fileops] Window title over a folder and a drive root.

## MiniPath long-path phase 4: `minipath.cpp` (continuation item 15)

Automated on x64 by `minipath\test\test_gui` after the linked build; by hand:

- [ ] [AHK todo] With MiniPath running, start a second `minipath.exe <relative folder>` and `minipath.exe %TEMP%`: the running window shows that folder.
- [ ] [AHK todo] New File (`Ctrl+N`) and Save As (`Ctrl+S`): the dialog starts in the current folder; the new or copied file is selected afterwards.
- [ ] [AHK todo] New Window (`Alt+N`): the second window opens on the same folder and INI, offset by 10 pixels.
- [ ] [AHK todo] "Run w/ Arguments..." with `/<name>` of a file that only the Favorites folder holds: MiniPath shows and selects it.
- [ ] [AHK todo] Custom toolbar bitmap given relative to `minipath.exe` (`[Toolbar Images] BitmapDefault=`): it loads.

## MiniPath long-path phase 4: `Dialogs.cpp` (continuation item 15)

Automated on x64 by `minipath\test\test_gui` after the linked build; by hand:

- [ ] [AHK: minipath/navigation-fileops] Rename a file (`F2`): the renamed file is selected; Undo in Explorer reverts it.
- [ ] [AHK todo: minipath/navigation-fileops] Copy/Move (`F6`) to a relative folder, to `%TEMP%`, to a folder picked with the browse button and to a new file name: the file lands there; the destination appears in the drop-down next time.
- [ ] [AHK todo: minipath/navigation-fileops] New Folder (`Alt+D`), Change Directory (`Ctrl+D`) and Create Link (`Ctrl+K`) (pick the destination folder): each acts on the chosen folder.
- [ ] [AHK todo] Open With (`Alt+L`): pick a program, and pick a link to a folder (copies there); the folder button changes the Open With folder.
- [ ] [AHK todo: minipath/settings-roundtrip] Options > Programs: clear the Favorites field and apply: it becomes the Documents folder; a quoted folder with spaces is stored without quotes.
- [ ] [AHK todo: minipath/launch-target] Target application: browse, and Find Window on a running program: the path field shows the quoted module path; DDE fields left empty with DDE selected give the "invalid target" message.
- [ ] [AHK todo: minipath/navigation-fileops] Paste a path of more than 260 characters into Go To and Copy/Move: the field takes it whole.

## MiniPath long-path phase 5: Shell calls (continuation item 15)

Automated on x64 by `minipath\test\test_gui` after the linked build; by hand:

- [ ] [AHK todo] Drive box: lists the drives; selecting one opens it.
- [ ] [AHK todo] [HUMAN] Drag a file and then a folder from Explorer onto MiniPath: it shows the folder and selects the file; dropping two files gives the "one file only" message. By hand: a real drag from Explorer (a test posts `WM_DROPFILES`).
- [ ] [AHK todo] Create Link (`Ctrl+K`) twice for the same file into one folder: the second link gets a ` (2)` name; both open the target.
- [ ] [AHK todo: minipath/navigation-fileops] Delete (`Del`, `Shift+Del`): the file goes to the recycle bin or is deleted; the focus moves to a neighbor.

## MiniPath long-path phase 6: `longPathAware` (continuation item 15)

Needs `LongPathsEnabled=1` and a linked build. Create a folder over 260 characters with a file in it, for example in PowerShell: `$d = "\\?\$env:TEMP\lp\" + (('a'*60),('b'*60),('c'*60),('d'*60),('e'*60) -join '\'); New-Item -ItemType Directory -Force $d; Set-Content "$d\x.txt" x`. Automated on x64 by `minipath\test\test_gui` after the linked build; by hand, in that folder:

- [ ] [AHK todo] Navigate there (Go To, double clicks, the window title, history back and forward); the list shows the file; a restart reopens the folder.
- [ ] [AHK todo] Copy/Move (`F6`) the file out and back, Rename (`F2`), New Folder (`Alt+D`), Delete (`Del`); Copy/Move remembers the long destination in its drop-down after a restart.
- [ ] [AHK todo] Create Link (`Ctrl+K`) to the file inside the long folder, twice: the links land there (` (2)` for the second) and open the file.
- [ ] [AHK todo] Open the file with the target application, Quick View and Open With (`Alt+L`); drag the file from Explorer onto MiniPath.
- [ ] [AHK todo: minipath/ini-discovery] An INI file below the long folder (`minipath.exe /f <ini>`) loads and saves; an existing INI from before the change keeps its settings.

## MiniPath code remainder: clamps, heap buffers, target-app menu (continuation item 15)

Automated on x64 by `minipath\test\test_gui` after the linked build (Win32 and x64); by hand:

- [ ] [AHK todo: minipath/smoke-language] Start MiniPath without a language setting in the INI: the UI uses the Windows display language; the directory list fills with icons; the Open With dialog (`Alt+L`) shows its folder list.
- [ ] [AHK todo: minipath/launch-target] File menu: the default entry reads "Open with <target name>" for a configured target and "Open with ..." when the target is still to be defined, as before the change.
- [ ] [AHK todo: minipath/launch-target] Target Application dialog: the radio button matches the saved mode; an INI with `TargetApplicationMode=9` selects the last button.
- [ ] [AHK todo: minipath/navigation-fileops] Status bar file counts with and without a filter; the Save As dialog (`Ctrl+S` on a file) lists its file types.
- [ ] [AHK todo] With transparent mode on, an INI with `OpacityLevel=200` loads as 100 (opaque); `FocusLostOpacity=-5` loads as 0.
- [ ] [AHK todo] Make the INI file read-only, change a setting and exit: the "AcquireWriteFileLock" error box shows the system message (access denied).
- [ ] [HUMAN] A dialog larger than the work area (small screen or high DPI) opens at the parent's position, not off screen.

## MiniPath item 15 closed: `DirList_SelectItem` by file identity (continuation item 15)

Automated on x64 by `minipath\test\test_gui` after the linked build; by hand, each time the item named must be selected and visible in the list:

- [ ] [AHK todo: minipath/navigation-fileops] Rename (`F2`) a file, create a folder (`Alt+D`), copy/move (`F6`) a file within the folder, create a link (`Ctrl+K`): the new or renamed item.
- [ ] [AHK todo: minipath/navigation-fileops] History back and forward, and Go To (`Ctrl+G`) with a file path: the file.
- [ ] [AHK todo: minipath/navigation-fileops] Go To with the 8.3 form of a path with a long name (`dir /x` shows it, on a volume with 8.3 names): the file.
- [ ] [HUMAN] Go To through a mapped drive and through its `\\server\share` path to the same file: the file.

## GUI-test failures characterized: confirm the causes (continuation open point)

No code changed; each check confirms a cause read from the code (then in the continuation plan's "Proposed bug fixes"; the causes are recorded with their fixes in `plans\archive\cpp-migration-done.md`). On the current build:

- [x] [AHK: suite-dialogs/customize-schemes-font] `customize-schemes-font` with Windows in light mode: both failing checks pass (the failure needs dark mode).
- [x] [AHK: suite-find/mark-occurrences-large] `mark-occurrences-large` with `FileLoadWarningMB=2048` in its `settings.ini` (temporary edit): whole-word marks pass (100 marks); `last match marked` fails on a fixture defect (it probes column 13, the match on line 119400 starts at 16).
- [ ] [AHK todo: suite-find/mark-occurrences-large] By hand, default settings: open a file over 4 MB (accept the warning), then a small file; select a word: not reproduced. Brace matching and the toolbar follow the selection, so notifications stay on; the in-text marks are missing in a fresh instance too (see the open point's "Unexplained").
- [x] [AHK: suite-file-watch/file-watch-modes] `file-watch-modes` with `FileCheckInterval=200` in its `settings.ini` (temporary edit): `message box - switched to a new document` passes (the save prompt is a race with the 500 ms poll); with 500 ms it fails with a save prompt for an unmodified buffer.
- [x] [AHK: suite-find/find-statusbar] `find-statusbar`: the four predicted checks fail (`next 1`, `next wraps`, `previous wraps`, `not found`), each showing `[>>--]`; the fix comes with the bug-fix batch.
- [x] [AHK: suite-load/modelines-encoding] `modelines-encoding` with `DevDebugMode=1` in `[Settings2]` (temporary edit; a relative `/f` path resolves against the exe's directory): the large Windows-1252 file shows `UCD(83.8%)=ISO-8859-1` in the title.

## Load chain: document swap before the load is prepared (GUI-test failures open point)

Needs a linked build. Automated: `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests suite-find,suite-load,suite-editing,forced-encoding-open,ci-smoke -Baseline` (`mark occurrences …`, `vim modeline …` and `emacs file variables …` pass, the baseline's failures there are listed in `baseline.md`). By hand, default settings:

- [ ] [AHK todo: suite-load/modelines-encoding] Open a file over 4 MB (accept the warning), then a small file with a modeline (`vim: ts=3 sw=3 et`): Settings > Tab Settings (`Ctrl+T`) shows 3/3/spaces; Mark Occurrences, brace matching and the status bar follow the caret.
- [ ] [AHK todo: suite-load/modelines-encoding] In that small file: Ctrl+Left/Right stops at the same word boundaries as before the large file (also with Settings > Alternate Word Separators on); the EOL mode in the status bar matches the file; typing shows change-history marks in the margin; Undo works.
- [ ] [AHK todo: suite-load/modelines-encoding] The large file itself: loads with the warning, scrolls, Find works; with `FileLoadWarningMB=0` no warning appears and the file loads with syntax highlighting.
- [ ] [AHK todo: suite-load/modelines-encoding] File > New after the large file, then Revert from File (`F5`) on a small file: no error, tab settings from the INI.

## Windows-1252 fixture: euro sign in the large ANSI file (GUI-test failures open point)

- [ ] [AHK: suite-load/modelines-encoding] `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests suite-load -Case modelines-encoding -Baseline`: `large Windows-1252 file - detected encoding` and `text decoded` pass on both builds (on a system with ANSI code page 1252); `large UTF-8 file without signature - detected encoding` still passes.

## File-watch pair: silent indicator and save prompt (GUI-test failures open point)

Needs a linked build. Automated: `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests file-watch-*,file-change-dialog-modes -Baseline` (`silent indicator - title shows the changed indicator` and `message box - switched to a new document` pass). By hand, change the open file in another editor:

- [ ] [AHK todo: suite-file-watch/file-watch-modes] Message-box mode: one prompt per change; Cancel turns on the indicator (`[@]` in the title, Save enabled) and keeps it until Save, Reload or File > New; File > New after a reloaded change asks nothing.
- [ ] [AHK todo: suite-file-watch/file-watch-modes] Silent-indicator mode (`FileWatchingMode` in the INI): the indicator appears within the check interval and stays; File > New asks nothing; Save writes the buffer and clears it.
- [ ] [AHK todo: log-monitor] Auto-reload and Monitoring Log (View > View Mode > Monitoring Log): every change reloads, no prompt, no indicator left after the reload.
- [ ] [AHK todo: suite-file-watch/file-watch-recreate] Delete the open file, then restore it: the deletion prompt appears once; a rename-over save (atomic save by another editor) reloads instead.

## Confirmed causes plus one-liners: Find status, Select Font, Toggle View toolbar, stroke clamp (GUI-test failures open point)

Needs a linked build. Automated: `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests suite-find,suite-dialogs,menu-toolbar-states -Baseline` (the checks listed in `baseline.md` for these fixtures pass). By hand:

- [ ] [AHK todo: suite-find/find-statusbar] Find with Mark Occurrences on: Find Next, a wrap in both directions and a not-found search show their own status symbols; Find Next after a Replace All works.
- [ ] [AHK: suite-dialogs/customize-schemes-font] Dark mode, Customize Schemes: pick a foreground, then a background, then Select Font with OK: the style's `fore:` value stays the picked one; the editor shows it contrasted once; the color dialog opens with the stored color. Light mode: unchanged.
- [ ] [AHK todo: menu-toolbar-states] Toggle View and View > Mark Occurrences on/off: the toolbar buttons follow at once, without a caret move.
- [ ] [AHK todo: suite-dialogs/customize-schemes-clamp] Mark occurrences style with `size:999`: the indicator stroke is 1000 (thick), not the previous width.

## Zoom pair: limits and the calltip at 1000 % (GUI-test failures open point)

- [x] The hidden-window placement checks are unit tests (`test\test_unit\notepad3\TestZoomCallTip.cpp`, `[zoom]`) and pass on x86 and x64.
- [ ] [AHK: zoom-tooltip-limits] Linked build: `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests zoom-tooltip-limits,menu-toolbar-states -Baseline` (`mode N - zoom level stays at the ... limit` and `mode N at 1000 % - calltip ...` pass), with the window on the monitor that has another monitor to its right, as in the recorded run.
- [ ] [AHK: zoom-tooltip-limits] By hand: Ctrl+wheel and View > Zoom In/Out to both limits; the status bar and calltip show 1000 % / 10 % and another step changes nothing; at 1000 % with line numbers on, the calltip appears over the editor for each `ZoomTooltipPosition`; at 100 % the calltip placement is unchanged.

## Print default and administration tool box (GUI-test failures open point)

Needs a linked build. Automated: `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests dark-mode-print-default,admin-tool -Baseline` (`restart dark - print color mode default`, both `no website box` checks and the `missing tool` checks pass). By hand:

- [ ] [AHK todo: dark-mode-print-default] Dark mode without `PrintColorMode` in the INI: File > Page Setup shows the print colour mode invert light (1); with `PrintColorMode=3` in the INI it shows colour on white (3); light mode shows colour on white.
- [ ] [AHK: admin-tool] Help > Launch Administration Tool with a working tool: it starts and no box follows; with a tool name that does not exist: the website box appears, OK opens the website.

## `%ENVVAR%` in `%s` web templates (GUI-test failures open point)

- [ ] [AHK: web-actions-envvar] Linked build: `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests web-actions-envvar -Baseline` (`web action 3 runs the expanded percent template` and `no error box` pass).
- [ ] [AHK todo: web-actions-envvar] By hand: `WebTemplate1=https://www.google.com/search?q=%s+%USERNAME%` searches for the selection plus your user name; `WebTemplate1=https://example.com/?q=%s&p=100%%` opens with `p=100%`.

## ARGB colour swap in colour definition hotspots (GUI-test failures open point)

- [ ] [AHK: colordef-hotspot] Linked build: `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests colordef-hotspot -Baseline` (`mode 1 - #80112233 opens the dialog with R,G,B` and `mode 1 - OK without a change keeps the text` pass).
- [ ] [AHK todo: colordef-hotspot] By hand, `ColorDefHotspot=1`: hovering `#80FF0000` shows red; Ctrl+click opens the dialog at 255,0,0, picking blue writes `#800000FF`; modes 2 and 3 unchanged.

## File-watch follow-ups (GUI-test failures open point)

- [ ] [AHK todo: suite-file-watch/file-watch-modes] By hand, message-box mode: change the file outside, Cancel the box (silent indicator); switch to auto-reload: no reload at once; change the file again: it reloads.
- [ ] [AHK todo: suite-file-watch/file-watch-modes] Same start, switch back to the message-box mode: no box at once; the next external change asks.
- [ ] [AHK todo: suite-file-watch/file-watch-modes] With a kept change, toggle the exclusive lock off and on: no box or reload at once.

## Final review, layer 1: foundations

1. [AHK: suite-editing/codec-commands] Select `QUI=` and run Edit > Base64 decode: the selection becomes `AB`. With `QUJDQ` it becomes `ABC`. Automated by the `suite-editing` case `codec-commands` (passed as a fixture).
2. [AHK todo] Set Settings2 `DarkModeHiglightContrast=200`, restart in dark mode: dark highlight colours get darker (towards black), not light.
3. [AHK: suite-load/modeline-fill-column] Open a file whose first line is `-*- fill-column: 7 7 7 ... -*-` with about 130 characters of values: Notepad3 opens it and shows the first edge lines, with no crash. Automated by the `suite-load` case `modeline-fill-column` (passes on Release x64): file variables read at most 31 characters and an unquoted value ends at a blank, so `7 7 7 ...` sets one edge line at 7; a quoted list sets its first 10 columns.
## Final review, layer 2: configuration and INI

1. [AHK: ci-smoke] Note the INI's modification time, start and close Notepad3 without changing anything, with `SaveSettings=0`: the INI is not rewritten. Automated by `ci-smoke`.
2. [HUMAN] On ARM64: View > Rendering Technology > DirectWrite, save settings, restart: DirectWrite stays selected.
3. [AHK todo: ini-readonly-save] Make the INI unreadable to Notepad3 (deny read in its permissions), then File > Save Settings Now: a failure message, not "settings saved".
4. [AHK: ini-redirect-uncreatable] Redirect the INI (`[Notepad3] Notepad3.ini=` pointing into a folder you cannot write), start Notepad3: the creation error box appears once, not twice.

## Final review, layer 3: file I/O and watcher

1. [AHK todo: error-msgbox-no-checkbox] Open a file, change it in another editor with the message-box watching mode, then from a second Notepad3 open a file another program holds locked (for example an open Excel workbook): the load error appears, and a later external change of the first file is still reported.
2. [AHK todo: error-msgbox-no-checkbox] Edit a file, lock it in another program, choose File > Revert: the load error appears and the document stays modified (asterisk in the title); closing asks to save.
3. [AHK todo: msgbox-system-error] Open a read-only-share file, deny write access, edit and save, answer No to elevation: the save error appears; change the file externally: the change is still reported.
4. [AHK todo: log-monitor] Tail mode (Chasing Document Tail) on a log that a writer briefly locks: after the load error, the next write of the log reloads again.
5. [AHK: encoding-save] Save a UTF-16 and a Windows-1252 file with atomic save off (`AtomicFileSave=0` in `[Settings2]`): content and encoding round-trip. Automated by `encoding-save` (passes on Release x64 and x86), also with `AtomicFileSave=1`.
6. [HUMAN] Out of memory (only with a fault-injection build): a load that clears the document leaves an untitled document and shows the out-of-memory message.

## Final review, layer 3 follow-up: atomic save

1. [AHK todo: encoding-save] With `AtomicFileSave=1`, save a file while Process Monitor filters on its folder: the save writes a temporary file next to it and replaces the target (`ReplaceFileW`); the file keeps its creation time and permissions.
2. [AHK: encoding-save] With `AtomicFileSave=0`, save: the file is written directly, no temporary file appears.
3. [AHK todo] Turn on periodic auto-save and Fix Trailing Blanks, type a line ending in spaces, wait for the auto-save: the file is saved, the spaces stay in the document and the title loses its asterisk; a manual Save then strips them.
4. [AHK: autosave-background] Auto-save on shutdown: edit a file, sign out of Windows; the file is saved. By hand: a real sign-out.

## Final review, layer 4: dialogs

1. [AHK todo: msgbox-system-error] Edit an existing file, Save As into a write-protected folder (for example `C:\Program Files`): the save error names the chosen path, no elevation is offered, and the original file is unchanged on disk. Save Copy into that folder: the same.
2. [HUMAN] Edit a file in a write-protected folder and save (Ctrl+S): elevation is still offered, and accepting saves the file.
3. [AHK: suite-dialogs/settings-dialog-limits] Settings > Long Lines: enter a column list longer than 127 characters (for example 40 columns): it is accepted, the edge lines appear, and reopening the dialog shows the whole list. Automated by the `suite-dialogs` case `settings-dialog-limits` (passed as a fixture).
4. [AHK: suite-dialogs/settings-dialog-limits] Settings > Tab Settings: enter tab width 0 and indent 5000: reopening shows 1 and 1024. Automated by the `suite-dialogs` case `settings-dialog-limits` (passed as a fixture).
5. [AHK todo: recent-favorites-icons] Open With and Favorites: open each, resize, choose another directory with the folder button, open an entry by double-click, cancel once; each keeps its own size and directory after a restart, also in dark mode.
6. [AHK todo] File > Open and Save As: filters, default extension and the initial directory behave as before.
7. [AHK todo: ini-webtemplate-filters] With a custom toolbar bitmap that has Hot and Disabled variants, choose View > Load Toolbar Bitmap and cancel: after a restart the toolbar still shows the hot and disabled variants.
8. [AHK todo] About: click a link; Copy Version Info shows the main window position as (left, top) and the rendering technology by name for each mode.
9. [AHK: autosave-dialog-options] Auto-Save settings: check "backup on auto-save" without "side by side", OK, reopen: the checkbox states are kept. Automated by `autosave-dialog-options` (passes on Release x64 and x86); the dialog has no menu entry in any language (commented out in `language\np3_en_us\menu_en_us.rc`), the fixture opens it by command.

## Final review, layer 5: find, regex and URLs

1. [AHK: suite-editing/codec-commands] Select about 1000 spaces or 700 CJK characters and run URL Encode: the selection is encoded completely; a selection of 5000 ASCII characters too. URL Decode reverses both. Automated by the `suite-editing` case `codec-commands` (passed as a fixture) with the blanks between two letters: a selection of blanks only encodes to nothing, because `UrlEscape` drops blanks at both ends.
2. [AHK: suite-find/mark-occurrences-long-word] With Mark Occurrences and "current word" on, put the caret in a single word of 5000 letters: nothing is marked and Notepad3 keeps running; a short word is still marked. Automated by the `suite-find` case `mark-occurrences-long-word` (passed as a fixture).
3. [AHK: suite-find/find-box-patterns] Find dialog with wildcard search, pattern `*.txt`; close it, clear the selection and reopen it several times: the box keeps `*.txt`. The same with "Transform backslashes" and `C:\\temp`. Automated by the `suite-find` case `find-box-patterns` (passed as a fixture).
4. [AHK: suite-find/find-box-patterns] Search once with wildcard search on, close the dialog, select `x?` in a text containing `xy` and `x?`, press Ctrl+F3: only `x?` is found. Automated by the `suite-find` case `find-box-patterns` (passed as a fixture).
5. [AHK todo: suite-find/regex-replace] Replace dialog with replacement `^c` and clipboard text that needs recoding (a character outside the file's ANSI code page): answer the encoding question while Mark All is on; the replacement works and Notepad3 keeps running.
6. [AHK todo: open-at-caret-nonascii] Ctrl+click a malformed `file://` link (for example `file://///`): an error box appears; a valid `file://` link opens the file.
7. [AHK todo: suite-find/find-box-patterns] Find dialog: the Save Find accelerator on a selection while regex is checked: the box shows the selection, regex is unchecked, and the box is not briefly red.

## Final review, layer 6: styles and lexers

1. [AHK todo: suite-dialogs/theme-readonly-switch] Customize Schemes with a theme selected (not Standard Config), change a style, make the theme's `.ini` read-only, then pick another theme: an export error naming the file appears and the other theme is applied. Switch back to the read-only theme and away again without changing anything, then toggle dark mode: no box appears and the file's timestamp is unchanged. With a customized Standard Config, Factory Reset (or toggle dark mode) and switch to a theme: `Notepad3.ini` receives the reset styles. Open a colour picker, add a custom colour, Cancel, switch themes: the custom colour survives in the theme file. With Save Settings Now while that theme is active: the write error appears. Automated by the `suite-dialogs` case `theme-readonly-switch` (passed as a fixture): no box for the unchanged read-only theme, the export error for a changed one; the rest by hand.
2. [AHK todo: suite-dialogs/theme-menu] With 24 `.ini` files in the `themes` folder, select the last entry of the Themes menu: it is applied and checked.
3. [AHK: suite-load/binary-extension-warnings] Open a text file renamed to `.iso` or `.pdb`: no EOL or indentation mismatch warning appears; the same text as `.txt` still gets them. Automated by the `suite-load` case `binary-extension-warnings` (passed as a fixture).
4. [AHK todo] With the Makefiles scheme active, open the Open and Save As dialogs: the filter lists `*.mak;*.make;...;Makefile*;Kbuild*` without a space after `*.`; a file named `Makefile` is listed under that filter. With CMake, `cmakelists.txt` is listed.
5. [AHK todo: suite-dialogs] Dark mode, Customize Schemes: select a style without `fore:`: the foreground colour button shows no colour inlay; a style with `fore:` shows it.
6. [AHK todo: ini-readonly-save] Read-only `Notepad3.ini` with a theme whose file is read-only: Save Settings Now, agree to override: the write error appears, and the INI is read-only again afterwards.
7. [AHK: suite-load/binary-extension-warnings] `WarnInconsistentIndents=1` and `AutoDetectIndentSettings=1`: open a space-indented text file named `model.obj`: no indentation warning, and Use Tabs stays off. Automated by the `suite-load` case `binary-extension-warnings` (passed as a fixture).
8. [HUMAN] Brace highlighting, bad brace, Mark Occurrences, Unicode-point hover, multi-edit and URL hover indicators look as before in the standard and a theme scheme (the indicator setup was merged into one helper); the Customize Schemes title keeps its bold font after moving the dialog to a monitor with a different DPI.
## Final review, layer 7: startup, window lifecycle and Shell

1. [AHK: cmdline-scheme-flags] `Notepad3.exe /h file.txt` selects Web Source Code, `/x file.txt` selects XML Document. Automated by `cmdline-scheme-flags` (passes).
2. [AHK todo] With `ReuseWindow=1` and one instance open: `Notepad3.exe /s Python /m needle file.txt` opens the file in that instance with the Python scheme and finds `needle`; `/t "Excerpt" file.txt` shows the excerpt in the title. With `SingleFileInstance=1` and the file already open: `/s Python file.txt` keeps the scheme and the find pattern handoff works.
3. [AHK todo] Start a shutdown, cancel it in the "apps are preventing shutdown" screen (an unsaved document in another editor): Notepad3 keeps its tray icon, file watching (external change is noticed), AutoSave and drag and drop.
4. [AHK todo] With `MultiFileArg=1`: `Notepad3.exe - a.txt b.txt c.txt` opens three windows; icons in title bar, taskbar, message boxes and the grepWin menu entry look as before.
## Final review, layer 8: MiniPath

1. [AHK todo] Start a shutdown and cancel it (an unsaved document in another editor): MiniPath keeps working; change into another folder and add a file to it: the list refreshes, no crash.
2. [AHK todo] With MiniPath open, start `minipath.exe C:\Windows`: the running instance shows `C:\Windows`.
3. [AHK todo] Settings with Clear Read-Only and Rename On Collision: copy a read-only file into a folder that already holds a read-only file of that name: the new copy ("... - Copy") loses its read-only attribute, the existing file keeps it. Copy without a collision and through Open With into a folder link: the copy loses the attribute.
4. [AHK todo: minipath/launch-target] Open a file with the target application in each mode (drop message to a running Notepad3, no running instance, no target defined, a `.lnk` file): it opens as before.

## Final review, layer 9, batch A: cross-cutting fixes and failure reports

- [x] [AHK: encryption-iv-compat] Run `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests encryption-iv-compat` with `_baseline_exe\Notepad3.exe` present and `np3encrypt.exe` next to the tested `Notepad3.exe`: no WARN, all checks pass.
- [x] [AHK: mru-long-path] Open a file with a path longer than 4,100 characters, close Notepad3, start it again: the path is in Recent Files whole and opens. Automated by `mru-long-path` (passes on Release x64 and x86).
- [ ] [AHK todo] `[Settings2] UndoTransactionTimeout=-1`: typing undoes in the usual steps, not as one 24-hour transaction.
- [ ] [AHK todo: suite-load/encoding-load] Open a file above `FileLoadWarningMB`, accept the warning, and make the read fail (lock the file exclusively from another process after the warning box appears): the load error box appears. Declining the warning shows no second box.
- [ ] [AHK todo: dark-mode-setting] A theme switch (dark and light) with the About, Encoding, Find/Replace, Customize Schemes, Sort Lines and Column Wrap dialogs open: all buttons follow the theme.
- [ ] [AHK todo] [HUMAN] Optional (needs a memory-limited process, for example a job object): Sort Lines and Column Wrap on a very large document show an out-of-memory box instead of doing nothing; a failed paste shows one "Edit" out-of-memory box, and the document can still be saved; a failure that recurs on repaint shows no further box until the next edit. By hand: the failure that recurs on repaint.

## Final review, layer 9, batch B: one INI module for Notepad3 and MiniPath

- [ ] [AHK todo] Notepad3: change a few settings, Save Settings Now, restart: they are kept; Recent Files and the find history (with a multi-line pattern) survive a restart.
- [ ] [AHK todo] Notepad3: make `Notepad3.ini` read-only by another process holding it open exclusively, then Save Settings Now: the lock error box names the INI path.
- [ ] [AHK todo: minipath/settings-roundtrip] MiniPath: change the favorites folder, the file filter, Reuse Window and the target application, close and restart: all are kept; the history and the toolbar labels load as before.
- [ ] [AHK todo: minipath/settings-roundtrip] MiniPath: with `[Settings2] AutoRefreshRate` set and a `[Target Application]` section, both take effect; an INI held exclusively by another process shows MiniPath's error box naming the path.

## Final review, layer 9, batch C1: owners and the wait cursor

Automated run on the linked Release x64 build (2026-12-14, `-Baseline`, log `test\test_tmp\gui\20261214-223143`): `ci-smoke` and `column-wrap` pass; the full suite was stopped after 46 of 60 fixtures (up to `open-at-caret-kinds`), with no failure caused by C1. Two fixtures failed: `encryption-iv-compat` did not get the foreground (needs a rerun), and `file-watch-modes` hit the close failure the baseline shares. The rerun of `encryption-iv-compat` and of `replace-statusbar` through `zoom-tooltip-limits` (log `test\test_tmp\gui\20261214-224707`) has no failure: 7 pass; `resizable-dialogs`, `run-dialog` and `theme-menu` leave manual checks; `theme-readonly-switch` warns only because the baseline lacks the checked behavior; `zoom-tooltip-limits` fails one calltip-position check that the baseline also fails. Not run: `open-at-caret-kinds`, `open-at-caret-nonascii`, `open-lnk` and `recent-favorites-icons`.

- [ ] [AHK todo: suite-load/encoding-load] Open a UTF-8, a UTF-16 BE, a UTF-32 and an encrypted file, a file above `FileLoadWarningMB` (decline and accept) and a file with an unknown extension (decline): each loads or stops as before, and the cursor, scroll bars and status bar are normal afterwards.
- [ ] [AHK todo: encoding-save] Save with `AtomicFileSave=1` and `=0`, in UTF-8, UTF-16 and an 8-bit code page, encrypted and plain: the file is written; save to a read-only file: the error box appears and the cursor is normal.
- [ ] [AHK todo: suite-editing] Sort Lines on more than 10,000 lines, Replace All, a code-page recoding and a line-break conversion on a large file: the wait cursor appears and goes away.
- [ ] [AHK todo] Mark Occurrences with a multi-line selection and with a word under the caret; Swap Clipboard with and without a selection; Column Wrap on a selection.
- [ ] [HUMAN] The About dialog and other dialogs with a custom font look as before; the toolbar images (resampled bitmaps) look as before at 150 % and 200 % scaling.

## Final review, layer 9, batch C2: style parsers

- [ ] [AHK: style-parsers] Standard scheme, Whitespace `size:3` and Caret `size:4`: dots and caret have that size; `size:abc` in both: whitespace dots of size 2 and a one-pixel caret, not invisible. Automated by `style-parsers` (passes on Release x64 and x86); by hand: the look (`manual-checklist.md` T15).
- [ ] [AHK: style-parsers] Default Text `size:+2`, a lexer default `size:-1`, Extra Line Spacing `size:2`: font sizes and line spacing follow; `font:Consolas; bold; condensed; case:U; charset:238` on a style applies weight, stretch, upper case and the charset; Customize Schemes > Font shows the same values. Automated by `style-parsers` (passes on Release x64 and x86) (Extra Line Spacing with `size:3`, since 2 is the default); by hand: the font dialog (T16).
- [ ] [AHK todo] Change Auto Select and Use 2nd Default Style, resize the Select Scheme dialog, save settings: the `[Styles]` keys appear; reset them to the defaults and save: the keys are removed. By hand (`manual-checklist.md` T17).

## Final review, layer 9, batch C3: moderate idioms

- [ ] [AHK todo] Status bar with the default sections and with a custom `VisibleSections`/`SectionWidthSpecs` (fixed, proportional, dynamic widths): sections, order, prefixes/postfixes from the language file and clicks on EOL mode, encoding and lexer sections work; resizing redistributes the proportional sections.
- [ ] [AHK todo: cmdline-line-suffix] Open `file.txt:99999999999` from the command line and via Open at Caret: it is treated as the file name `file.txt:99999999999`, not as a line; `file.txt:12:3` at the caret jumps to line 12, column 3 (also by a hyperlink); on the command line it shows an error box, as `/g 12,3` is the form there. Automated by `cmdline-line-suffix` (passes on Release x64 and x86); by hand: the hyperlink.
- [ ] [AHK todo] MiniPath `/p 10,20` (partial) leaves the saved position; `/p 10,20,600,400` places the window.
- [ ] [AHK todo: ini-values-clamped] `[Settings2] FileWatchingMethod=0/1/2` and `ZoomTooltipPosition=0..3` behave as before; out-of-range values fall back to 0.

## Final review, layer 9, batch C4: text conversions

- [ ] [AHK: mru-bookmarks] Set more than 100 bookmarks on high line numbers (over 512 characters as a list), close and reopen the file from the MRU: every bookmark returns, none on a wrong line. Automated by `mru-bookmarks` (passes on Release x64 and x86) (reopened from the command line, which restores them through the same `FileLoad` path).
- [ ] [AHK todo] Find/Replace with "use selection", Find Next from the MRU find history, and Ctrl+F3 on a selection: the pattern and its MRU entry are the selected text.
- [ ] [AHK todo: minipath/navigation-fileops] MiniPath: Go To with a quoted path, `/path` command in Go To, drop a folder, start with a path argument and with the favorites directory: each displays the folder.
- [ ] [AHK todo] Drop a file from `%TEMP%` and from `%LOCALAPPDATA%\Microsoft\Windows\INetCache`: a snapshot copy opens; a file from another folder opens directly.

## Full sweep: `DirList_Fill` default icons

- [ ] [AHK todo: recent-favorites-icons] Open With and Favorites (File menu): the lists show their entries with file and folder icons; closing a dialog directly after opening it on a folder with many entries does not crash.

## MiniPath: directory list destroyed while filling

- [ ] [AHK todo: minipath/navigation-fileops] MiniPath: navigate through folders (small, large, a network share), change the filter and the sort order, refresh: the list fills and the icons appear as before.
- [ ] [AHK todo] MiniPath: close the window while a large or slow folder is still loading its icons, several times: no crash.
- [ ] [AHK todo] MiniPath Open With dialog: the list fills; change the folder with the browse button; close the dialog.

## INI open points: save durability, load-only redirect, `MRU_Save`

- [ ] [AHK todo] Change settings, exit, restart (Notepad3 and MiniPath): the settings, the recent files and the find/replace history are kept; the INI has a BOM and no leftover bytes at its end after a save that makes it shorter (remove recent files, save).
- [ ] [AHK todo] Two Notepad3 instances, change a setting in each, close both: both changes are in the INI.
- [ ] [AHK todo] Toggle "Reuse Window", save a default window position, tick "don't show again" in a message box: each is written to the INI directly.
- [x] [AHK: ini-redirect-uncreatable] Redirect to a target that cannot be created (for example `Notepad3.ini=Z:\missing-drive\Notepad3.ini` in `[Notepad3]`): the error box appears once at start, the settings of the redirecting INI apply, the save commands other than "Save Settings Now" are disabled, and the redirecting INI is unchanged after exit (compare its content). Automated by `ini-redirect-uncreatable` (passes on Release x64 and x86) (a folder occupies the target name; a missing parent folder blocked by a file fails without a box).
- [ ] [AHK todo: ini-redirect-uncreatable] In that session make the target creatable (or use "Save Settings Now" while it is not: the creation-failure box appears and the redirecting INI stays unchanged; automated by `ini-redirect-uncreatable`, passes on Release x64 and x86), then "Save Settings Now": the target is created with the settings, and the next start uses it.
- [ ] [AHK todo: ini-discovery] Redirect to an existing or creatable target, and start without any INI then "Save Settings Now": both work as before.

## Launch and Shell open points: relaunch arguments, Explorer selection, grepWin

- [ ] [AHK todo] Search in Files (grepWin) with the current file in a normal folder, in a drive root (`D:\file.txt`) and on a share root: grepWin opens with that folder as search path (a root shows as `D:\.`) and with the current pattern and options; it searches there.
- [ ] [AHK todo] Search in Files with `grepwin.ini` read-only: grepWin still opens with the current pattern (passed on the command line), not the pattern of the previous call.
- [ ] [AHK todo] Search in Files with grepWin only under `%APPDATA%\Rizonesoft\Notepad3\grepWin`, and with no grepWin at all: the first opens it, the second shows the grepWin warning.
- [ ] [HUMAN] Relaunch elevated (File menu, and saving to a protected folder) with an INI path or file name that contains ` /u `, ` -u ` or ` /f ` (for example `C:\Temp\a -u b\Notepad3.ini`, started with `/f "<that path>"`): the elevated instance uses the same INI and file, and no second elevation prompt appears.
- [ ] [HUMAN] Start with `/u` and a file: one elevation prompt, then the elevated window with the file.
- [ ] [AHK todo: ini-redirect-uncreatable] Admin redirect whose target cannot be created (redirecting `Notepad3.ini` with `Notepad3.ini=<path in a read-only folder>`): File > New Window and Relaunch elevated open with the redirecting INI's settings, and an elevated instance writes its settings to the target. With the folder writable again, Save Settings Now (F7) creates the target and saves; with a target that already has settings it first asks, No leaves the target unchanged. After a Yes, the Themes menu's standard entry and a second instance use the target.
- [ ] [AHK todo] File > Explore Directory, Open Containing Folder for a selected path, and "Open folder" in the recent-files dialog: Explorer opens with the item selected; for a recent file that no longer exists the nearest existing folder opens.

## Argument quoting: trailing backslash before a closing quote

- [ ] [AHK todo] MiniPath View > New Window while showing a share root with a blank (`\\srv\my share\`), a drive root and a folder with a blank: the new MiniPath window shows the same directory and uses the same INI.
- [ ] [AHK todo] MiniPath Open With / Quick View on a folder whose path has a blank: the target program gets the folder path.
- [ ] [AHK todo] Search in Files from a file in a drive root and in a folder with a blank: grepWin's search path is the folder (a root shows as `D:\.`), as before.

## Toolbar variants and MiniPath message boxes

- [ ] [AHK todo: ini-webtemplate-filters] Notepad3 with a read-only INI (or `/f0`): View > Toolbar > select a custom bitmap that has `<name>Hot.bmp` and `<name>Disabled.bmp` beside it: hover and disabled buttons use the new variants; then a bitmap without variants: no old variant remains.
- [ ] [AHK todo] MiniPath in dark mode and in light mode: an error message (for example Go To a nonexistent directory, or File > Save Settings with a read-only INI): the box has the MiniPath title or the message title, the warning or error icon, the wrapped text, a dark title bar, background and button in dark mode; Enter and Esc close it.
- [ ] [AHK todo] MiniPath with an existing MiniPath window that has a dialog open, start a second MiniPath: the Yes/No question appears themed (dark in dark mode) before the language DLL is loaded; Yes opens another window, No and Esc do not.
- [ ] [AHK todo: minipath/launch-target] MiniPath with a target window that is busy or has a dialog open, launch a file: the Yes/No question appears themed; No cancels the launch.
- [ ] [AHK todo: minipath/smoke-language] MiniPath with a language pack (for example German): the message box buttons and texts; switch the Windows theme while a box is open: the box follows.

## Survey fixes: elevated handoff, taskbar reply, automatic saves, fewer boxes

- [ ] [HUMAN] Relaunch as administrator (File menu) with a modified document, and save to a protected folder (`Yes` to the access-denied question): the elevated window shows the document (modified, or saved for the save case), then the original closes; `%TEMP%` has no `NP3*` snapshot left.
- [ ] [HUMAN] Same with an elevated Notepad3 already open on that file and `SingleFileInstance` on (and once with `ReuseWindow` on): a second elevated window with the snapshot opens; nothing is lost.
- [ ] [HUMAN] Cancel the UAC prompt: the original stays with the document modified and shows the elevation error once.
- [ ] [HUMAN] Relaunch an extensionless file named `Temp` (or `Local`): the elevated window shows that path in its title, not Untitled.
- [ ] [HUMAN] Taskbar Shift+Click on a Notepad3 button while its window is saving settings to a slow or locked INI: exactly one new window opens.
- [ ] [AHK todo] Periodic autosave on (short interval): a read-only file and a file on a removed drive show one warning, not one per interval; after an edit and another failure the warning does not repeat; a manual save (Ctrl+S) asks as usual; an untitled modified document opens no Save As from the timer.
- [ ] [AHK todo] With the INI locked exclusively by another program: start Notepad3 and use commands with "don't show again" messages: one INI read error box per session.
- [ ] [AHK todo] Drop three files of which two cannot be read (for example locked temp copies from an archive): one error box naming the count, the readable file opens.
- [ ] [AHK todo] Rectangular or multiple selection, then a command that does not support it (URL Encode, Copy Line, Replace in selection): a beep, no box; with Mute Message Beep, nothing.

## Auto-save on shutdown: session-end answer

Needs `AutoSaveOptions=4` in `[Settings]` (the settings dialog has no menu entry) and a linked build.

- [ ] [AHK todo] Modified named file, sign out of Windows: the file is saved, no question, the sign-out is not held up by Notepad3.
- [ ] [AHK todo] Unmodified document, sign out: no question, the sign-out is not held up.
- [ ] [AHK todo] Modified untitled document, sign out: the save question appears; Cancel keeps Notepad3 and the session.
- [ ] [AHK todo] Modified read-only file, sign out: the save question only, no save warning before it.
- [ ] [AHK todo] Afrikaans UI: the Settings menu shows no AutoSave / Backup entry.

## Silent failures, snapshot as is, unused strings

- [ ] [HUMAN] Ctrl+Click a `file://` link (open-in-Notepad3 mode) to a missing file: a beep; with Mute Message Beep, nothing.
- [ ] [HUMAN] Help > Check for Updates with no handler for the update URL (or the launch blocked): an error box instead of nothing.
- [ ] [AHK todo] With the INI made read-only after start, toggle Reuse Window twice and pick another language: one error box naming the INI, the settings apply for the session.
- [ ] [HUMAN] Fix Line Endings and Fix Trailing Blanks on, mixed line endings and trailing spaces in a document, Relaunch as Administrator and cancel the UAC prompt: the document is unchanged (no line-ending or blank fixes); with the relaunch confirmed, the elevated window shows the document unfixed until it saves.
- [ ] [HUMAN] Terminate path of the fatal handler (fault-injection or debugger-forced `std::terminate`) with unsaved changes: the recovery question appears; Yes writes a copy to `%LOCALAPPDATA%\Rizonesoft\Notepad3\Recovery` and the closing message names it; Windows Error Reporting records the crash.

## Shutdown warning, snapshot owned by handle

- [ ] [AHK: autosave-background] `AutoSaveOptions=2` in `[Settings]` (autosave on suspend), a read-only document modified, put Windows to sleep and resume: the one-time "could not save" warning is shown. By hand: a real suspend.
- [ ] [HUMAN] Relaunch as Administrator with a modified document (UTF-8, then UTF-16 and Windows-1252): the elevated window shows the same text and encoding; afterwards `%TEMP%` holds no `NP3*` snapshot or `.tmp` guard.
- [ ] [HUMAN] During the UAC prompt, try to overwrite or delete the `NP3*` snapshot in `%TEMP%` (for example from a command prompt): access is denied; opening it read-only in another editor works.
- [ ] [HUMAN] Same relaunch with `AtomicFileSave=1`: no extra `NP3*.tmp` file in `%TEMP%` during or after the relaunch.
- [ ] [HUMAN] Relaunch a modified `.tmp` document (snapshot named like its guard): the elevated window shows it; no files remain.

## Asynchronous document I/O: shutdown, suspend, exclusive lock

- [ ] [AHK: autosave-background] `AutoSaveOptions=2`, a modified local file, put Windows to sleep and resume: the file is saved, no question. By hand: a real suspend.
- [x] [AHK: suite-file-watch/file-lock] File > Lock File (Read-Shared), then Save, Save As (with `ResetFileWatching=0`; else Save As returns to `FileWatchingMode`) and Reload: another editor cannot write the current file after each of them, and can write the previous one after Save As.
- [x] [AHK: suite-file-watch/file-lock] File > Lock File (Read-Shared) on a file another program holds open for writing: the lock error box appears and the watching mode falls back.
- [ ] [AHK todo] [HUMAN] Open and save a file: it appears in the taskbar's recent documents, also when Notepad3 closes right after a Save As of an untitled document. By hand: the taskbar list itself (a test reads the shortcut in the Windows Recent folder).
- [ ] [HUMAN] Relaunch as Administrator with a modified file: the elevated window shows the original path and its read-only state.

## Dialogs.cpp declarations moved to `DialogsInternal.h` (Catch2 batch 9)

- [ ] [AHK todo: recent-favorites-icons] Open With and Favorites: each opens, lists the configured directory, its browse button changes the directory, OK opens the selection.
- [ ] [AHK todo] File > Open without a current file: the dialog starts in the most recent file's directory.
- [ ] [AHK todo] An error message box (for example a Favorites directory that cannot be listed) shows its text and closes.

## Dialogs.cpp helpers declared in `DialogsInternal.h` (Catch2 batch 10)

- [ ] [AHK todo: suite-file-watch/file-watch-modes] A message box with No as its default (for example the reload prompt of a file changed on disk) opens with No focused.
- [ ] [AHK todo] File > Open and Save As list their file type filters; choosing one filters the view.
- [ ] [AHK todo: recent-favorites-icons] Recent Files: entries show their file icons, a shortcut shows the link overlay, a hidden file is faded unless fading is off.

## Catch2-port defects: directory filter, bitmap buttons, grepWin language

- [ ] [AHK todo] With the UI language German and no `languagefile` in `grepwin.ini`: Search in Files opens grepWin in German, and `grepwin.ini` has `languagefile=<grepWin dir>\German.lang` (grepWin Portable: `<dir>\App\GrepWin\German.lang`).
- [ ] [AHK todo] With the UI language English (US): `grepwin.ini` gets no `languagefile` key and grepWin is in English.
- [ ] [AHK todo] Open With and Favorites with a filter (for example `*.txt`): matching files and all folders are listed, as before.
- [ ] [AHK todo: minipath/navigation-fileops] MiniPath with a filter (for example `*.txt`) and with an exclude filter (`minipath.exe /m -*.txt`): matching files and all folders are listed, as before.
- [ ] [AHK todo] Open With and Favorites: open and close each dialog twice; the browse button's icon shows each time.
- [ ] [AHK todo] MiniPath: open and close the Options dialog's Programs page (quick view and favorites browse buttons), Filter, Copy/Move and Run dialogs twice each; every browse button's icon shows each time.

## Chained `=?` results, single `&` / `|` shown as logical

- [ ] [AHK todo] Open `test\test_files\calculation\tiny_expr.cpp`: section 11 and its "Chained results" block give the commented values, each with `?` and with `=` + Enter (delete the `?` first).
- [ ] [AHK todo] Type `1+2=?` (gives `1+2=3`), then `*2=?`: the line reads `1+2=3*2=6`.
- [ ] [AHK todo] Select `1+2=3*2` (without `=?`): the status bar shows `false`.
- [ ] [AHK todo] `1&1=?` gives `true`, `1&&1=?` gives `true`; selecting `1|0` shows `true` in the status bar.

## Dark mode by GetProcAddress, no stub projects

- [x] Linked build of every platform: the solution builds without the stub projects; `pwsh -NoProfile -File Build\scripts\Test-Imports.ps1` passes (no delay-loaded DLL).
- [ ] [HUMAN] Notepad3 with Windows in dark mode, View > Windows Dark Mode on: dark title bar, menus, editor and list-view scroll bars (Open With, Favorites, Recent Files), and dark dialog buttons (Find/Replace, Encrypt).
- [ ] [AHK todo: dark-mode-setting] [HUMAN] Toggle Windows Dark Mode off and on while running: every element above follows; the scroll bars turn light again when it is off. By hand: the look of the scroll bars and menus (a test samples colors).
- [ ] [HUMAN] Switch Windows between light and dark mode while Notepad3 runs with dark mode on: the title bar and menus follow.
- [ ] [HUMAN] High Contrast on: Notepad3 shows no dark mode; off again: dark mode comes back.
- [ ] [HUMAN] MiniPath with Windows in dark mode: dark title bar, list view and scroll bar, and the Options dialog.

## Chained `=?` results, single `&` / `|` shown as logical

- [ ] [AHK todo: suite-editing] Open `test\test_files\calculation\tiny_expr.cpp`: section 11 and its "Chained results" block give the commented values, each with `?` and with `=` + Enter (delete the `?` first).
- [ ] [AHK todo: suite-editing] Type `1+2=?` (gives `1+2=3`), then `*2=?`: the line reads `1+2=3*2=6`.
- [ ] [AHK todo: suite-editing] Select `1+2=3*2` (without `=?`): the status bar shows `false`.
- [ ] [AHK todo: suite-editing] `1&1=?` gives `true`, `1&&1=?` gives `true`; selecting `1|0` shows `true` in the status bar.

## Deleted most-recent file at start: absent volume

- [ ] [AHK todo: mru-absent-volume] With `AutoLoadMRUFile=1`, open a file on a removable or `subst` drive, exit, remove the drive (`subst X: /d` or unplug), start Notepad3 and answer No to the create question: the file is still first in Recent Files, and opens from there once the drive is back.

## MiniPath shares the directory list with Notepad3

- [ ] [AHK todo: minipath/navigation-fileops] MiniPath: browse a folder with many files (`C:\Windows\System32`): icons appear while the list stays responsive; switch folders quickly several times and close MiniPath during icon loading: no hang, no crash.
- [ ] [AHK todo: minipath/navigation-fileops] MiniPath: in a folder with many files, change the sort order (name, size, type, date, reverse) while the icons still load: every row shows its own icon.
- [ ] [AHK todo: minipath/navigation-fileops] [HUMAN] MiniPath: hidden and system files look faded (unless the no-fade option is on); a shortcut shows the link overlay; a shared folder shows the share overlay. By hand: the overlay of a shared folder.
- [ ] [AHK todo: minipath/navigation-fileops] [HUMAN] MiniPath: filters (`*.txt;*.ini`, an exclude filter, `*.*`) list the same files as before; Properties, drag and drop to Explorer, the drive box and its Properties work. By hand: drag and drop to Explorer.
- [ ] [AHK todo: minipath/navigation-fileops] MiniPath: a folder with a path longer than 260 characters: the window title and the current directory show the long path; selecting a file there and opening it in Notepad3 works.
- [ ] [AHK todo: minipath/launch-target] MiniPath Open With dialog: icons appear, OK starts the chosen program.
- [ ] [AHK todo: recent-favorites-icons] Notepad3 Open With and Favorites dialogs: the list shows icons; choosing an entry opens the file or starts the program, also for an entry whose path is longer than 260 characters.

## LAN file freeze: offline share, in this order

Needs a linked build and an SMB share on another computer whose network can be disconnected; Notepad3, its INI and a second folder stay on local drives. "Offline" means that the other computer is disconnected, not this one. "Responsive" means that typing, scrolling and the menus work without a pause.

Share online, `AutoSaveOptions=1` with an interval of 2 seconds, `FileWatchingMode=2`:

1. [ ] [HUMAN] Open a file on the share and type: the autosave takes the `*` from the title, and no external change is reported (late time stamps of the share would cause one). Repeat with `[Settings2] AtomicFileSave=0`.
2. [ ] [HUMAN] Type and go offline: the window stays responsive past several autosaves and `FileCheckInterval`s; at most one "could not save" warning; the read-only state is kept; no change or deletion is reported. Repeat with `[Settings2] FileWatchingMethod=1`.
3. [ ] [HUMAN] Save while offline: "Waiting for the file" appears with Cancel, in light and dark mode; Cancel ends the wait within a few seconds, and the file is reported as not saved.
4. [ ] [HUMAN] Then Save As to a local drive: it works.
5. [ ] [HUMAN] Repeat 3, close and answer No to the save question: if the write is not over, Notepad3 asks whether to close although the file may be incomplete; Yes ends the process (Task Manager).
6. [ ] [HUMAN] Open the file while offline (Open dialog, recent file, drag and drop, command line): "Waiting for the file" appears with Cancel; after Cancel the previous document is open and unchanged. Drag and drop, the recent-files dialog and the command line can block before that, because they normalize the path on the window's thread: note for how long.
7. [ ] [HUMAN] Go online again with the file open: autosave and saving work again, without a restart.

Each from a fresh start with the share online:

8. [ ] [HUMAN] Change the file from another computer and go offline at once: the window stays responsive; when the share is back, the change is reported.
9. [ ] [HUMAN] `FileWatchingMode=3` (automatic reload), the file changing while the share goes offline: the window stays responsive.
10. [ ] [HUMAN] Monitoring Log on a file on the share, delete it from another computer and go offline: the window stays responsive and leaves the monitoring mode after about 10 seconds.
11. [ ] [HUMAN] Map the share to a drive letter, open a file through it and go offline, then disconnect the mapping (`net use X: /delete`): note whether the file is reported as deleted.
12. [ ] [HUMAN] Save a large file and go offline during the save: with `AtomicFileSave=1` an error or the wait dialog appears, never a success, and the original file is complete when the share is back.
13. [ ] [HUMAN] `AtomicFileSave=0`, a large file on a slow share that stays online: Cancel during the save reports the file as not saved, and the file is complete once the write ends.
14. [ ] [HUMAN] `AutoSaveOptions=4`, a modified file, offline, sign out: after about two seconds the save question appears, and the window keeps responding.

## LAN file freeze: watch and read-only state off the window's thread

- [x] [AHK: autosave-background] With `FileWatchingMethod=1`, an external change to a local file is still reported after `FileCheckInterval`.
- [x] [AHK: suite-file-watch/file-watch-readonly] Set the read-only attribute of the open file in Explorer: after the next edit the title bar shows it, and File > Read-only Attribute is checked; clear it again: after the next edit both are reset. With `[Settings] FileWatchingMode=0` both follow only at the next save or reload.

## LAN file freeze: autosave and saves on a worker

- [x] [AHK: autosave-background] Autosave on (every 2 seconds), local file: typing is not interrupted by a save, the title loses its `*` when typing stops, and no external change is reported. Repeat with each `[Settings] FileWatchingMode` and with `[Settings2] AtomicFileSave=0`.
- [x] [AHK: suite-file-watch/file-watch-overwrite] Change the open file in another program with file watching off, edit it in Notepad3 and save: the overwrite question appears; No keeps the file, Yes overwrites it.
- [x] [AHK: autosave-background] Change a document and press Shift+Esc: it is saved and the window closes without "Settings are unavailable"; the window position is kept at the next start.
- [x] [AHK: encryption-iv-compat] Save an encrypted file with a passphrase, and one with a master key; both open again, also in an earlier Notepad3 version.
- [ ] [AHK: suite-file-watch/file-watch-readonly, encoding-save] Save a read-only, a hidden and a protected file (`C:\Windows`): the read-only question, the save and the elevation question appear as before. By hand: the protected file.
- [x] Automated: `autosave-background`, `suite-load`, `encoding-save`, `suite-file-watch`, `log-monitor`, `encryption-iv-compat`.

## LAN file freeze: open and reload on a worker

- [x] [AHK: suite-file-watch/file-watch-modes, log-monitor] `FileWatchingMode=3` (automatic reload): an external change to a local file appears without a dialog, and the caret stays. Follow a log (Monitoring Log) that is written several times a second: the view follows its end.
- [x] [AHK: suite-load/encrypted-load] Open an encrypted file: wrong passphrase and Retry, then the right one; wrong passphrase, Cancel and OK shows the raw data; Cancel at the passphrase likewise. Repeat with a master key.
- [x] [AHK: suite-load/encrypted-load] With an encrypted document open, cancel the Open dialog, edit and save: the file is still encrypted.
- [x] [AHK: open-lnk] Open a `.lnk` file through the command line: its target opens. Open a file that another Notepad3 window shows with `SingleFileInstance=1`: that window is offered.
- [x] [AHK: suite-file-watch/file-size-question] Open a file above `FileLoadWarningMB`: the size question appears once; with automatic reload it appears before the reload.
- [x] [AHK: suite-load/missing-file] Open a missing file and answer Yes: it is created, empty and writable.

## Manual remainders of the automated GUI tests (`test\test_gui`)

The parts the fixtures report as `MANUAL` are steps in [`test\test_gui\manual-checklist.md`](../test/test_gui/manual-checklist.md), MiniPath's in [`minipath\test\test_gui\manual-checklist.md`](../minipath/test/test_gui/manual-checklist.md).
