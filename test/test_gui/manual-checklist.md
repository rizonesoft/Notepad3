# Manual GUI checklist

The smoke checks of Notepad3 that the AutoHotkey fixtures cannot make: how
something looks, real mouse input, the tray, printing, a second monitor. Work
through the smoke flows before a release and after changes to the UI,
rendering, DPI handling, dialogs or menus; work a targeted check when its
area changes.

## Running the checklist

1. **Copy, then tick.** Copy this file to
   `test\test_tmp\manual-checklist-<date>.md` (ignored by Git); fill the run
   record and the ticks there.
2. **Prepare the run folders** of the fixtures the smoke flows use:

   ```powershell
   pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests suite-editing,suite-find,suite-dialogs,menu-toolbar-states,dark-mode-setting,context-menus,cmdline-line-suffix,msgbox-system-error,dialog-placement
   ```

   Each fixture leaves a folder `test\test_tmp\gui\<timestamp>\<fixture>\`
   with its own copy of Notepad3 and its files. A fixture that fails gets
   triaged first (see the [README](README.md#triage)); its items wait.
3. **Start each item as its *Start* line says**, from that folder in a
   terminal: `.\Notepad3.exe /f settings.ini <file>`; where the fixture ships
   `Notepad3.ini`, leave out `/f settings.ini`.
4. **Do, then look.** Follow *Do*; tick only when everything under *Expect*
   holds.
5. **On a failure:** leave the box empty, write `FAIL:` and what you saw under
   the item, take a screenshot and go on; after a crash or hang, restart
   Notepad3 and go on. Repeat the item with the baseline build
   (`test\test_gui\_baseline_exe\Notepad3.exe`, see
   [`baseline.md`](_baseline_exe/baseline.md)): a failure it shows too is
   pre-existing.
6. **Close the run:** fill the result line and report each failure as an issue
   or in the pending list of the change under test.

### Run record

| Field | Value |
|---|---|
| Date | |
| Tester | |
| Build (version, configuration, Win32/x64) | |
| Windows version | |
| Monitors (resolution, scaling, position) | |
| Fixture run folder | `test\test_tmp\gui\` |
| Result (passed / failed / skipped, item IDs) | |

## Flow A: one monitor, light and dark mode

Setup: one monitor; Windows in light mode unless an item says otherwise.

- [ ] **A1 Main window** (`menu-toolbar-states`)
  - Start: `input.txt`.
  - Do: open the View menu and its submenus; look at the toolbar and the
    status bar. Set the monitor to 150 % scaling and look again.
  - Expect: check and radio marks sit on the active entries; unavailable
    entries and buttons are greyed; text and icons are sharp at both
    scalings.
- [ ] **A2 Dark and light mode** (`dark-mode-setting`, `dark-mode-print-default`)
  - Start: `input.txt`.
  - Do: switch Appearance > Windows Dark Mode on and off; open Find (Ctrl+F)
    and Customize Schemes (Ctrl+F12) in each mode.
  - Expect: title bar, menus, toolbar, status bar, editor and dialogs use the
    colors of the mode; nothing stays in the other one.
- [ ] **A3 Schemes and themes** (`suite-dialogs`, cases `customize-schemes-font`, `theme-menu`)
  - Start: `files\customize-schemes-font\input.cpp`.
  - Do: in Customize Schemes pick another font and colors for the C++
    default style; then select each theme under Appearance > Scheme
    Collection.
  - Expect: the preview and the editor show the chosen font and colors; the
    radio mark sits on the selected theme and the editor takes its colors.
- [ ] **A4 Resizable dialogs** (`suite-dialogs`, case `resizable-dialogs`)
  - Start: no file.
  - Do: open Encoding (F9), Recent Files (Ctrl+Alt+H), Favorites (Alt+I) and
    Add to Favorites; drag each size grip to the smallest and a large size.
  - Expect: no control overlaps or is clipped; Add to Favorites resizes in
    width only. A dialog with two lists (`ResizeDlg_InitY2`, none at present)
    shares the extra height between them.
- [ ] **A5 Braces and folding** (`suite-editing`, cases `edit-commands`, `folding-commands`)
  - Start: `files\edit-commands\code.cpp`, then `files\folding-commands\input.cpp`.
  - Do: put the caret next to each of `( ) [ ] { }` and next to an unmatched
    one; in `input.cpp` click the fold markers to fold and unfold blocks.
  - Expect: a matching pair highlights, an unmatched brace shows the
    bad-brace style; blocks fold and unfold with clean +/- symbols.
- [ ] **A6 Find** (`suite-find`, cases `find-next-prev-close`, `find-statusbar`)
  - Start: `files\find-next-prev-close\input.txt`.
  - Do: Find (Ctrl+F) `target`, press F3 several times, close the dialog;
    reopen it, type a text with no match, then switch on regular expressions
    and type `a(`.
  - Expect: each match scrolls into view and closing leaves the view in
    place; the find box shows the no-match coloring, then the error coloring.
- [ ] **A7 Print** (no fixture)
  - Start: any text file of a few pages.
  - Do: File > Page Setup, then File > Print to "Microsoft Print to PDF";
    open the PDF.
  - Expect: every page holds the text with its syntax colors, header and
    footer, nothing cut at the margins.

## Flow B: real mouse, keyboard and shell

Setup: one monitor; use the physical mouse and keyboard.

- [ ] **B1 Context menus and tray** (`context-menus`)
  - Start: `input.txt`.
  - Do: right-click the text, the margin, the menu bar and the status bar;
    press Shift+F10 in the text. Switch on Settings > Window > Minimize To
    Tray, minimize, right-click the tray icon.
  - Expect: each menu opens at the click point, Shift+F10 at the caret; the
    tray menu opens at the cursor and Open Notepad3 restores the window.
- [ ] **B2 Drag and drop** (no fixture)
  - Start: no file; Explorer next to Notepad3.
  - Do: drag a text file from Explorer onto the editor.
  - Expect: the file opens, with the previous document's save question first
    when it was modified.
- [ ] **B3 Ctrl+click hyperlinks** (`cmdline-line-suffix`, `open-at-caret-kinds`)
  - Start: `links.txt` (the fixture ships `Notepad3.ini`).
  - Do: add a line with the full path of the folder's `file.txt` followed by
    `:12:3`; Ctrl+click it, once with Settings > Window > Reuse Window off
    and once on. Then Ctrl+click a `file:///` link to `file.txt` and one to
    the folder.
  - Expect: `file.txt` opens at line 12, column 3, in a new window and then
    in this one; the `file:///` file opens in its associated program and the
    folder in Explorer.
- [ ] **B4 Save into a read-only folder** (`msgbox-system-error`)
  - Start: `readonly.txt`, as a standard (non-elevated) user.
  - Do: Save As (F6) into a folder you cannot write to.
  - Expect: the question to relaunch elevated; when elevated, the error box
    with "Access is denied."

## Flow C: second monitor (optional)

Setup: a second monitor with another scaling (for example 100 % and 150 %),
left of or above the primary one; move the Notepad3 window there. Without
such a monitor, record the flow as skipped.

- [ ] **C1 Dialog placement** (`dialog-placement`, `context-menus`)
  - Start: `input.txt`.
  - Do: open Encoding (F9), Find/Replace (Ctrl+H) and Customize Schemes
    (Ctrl+F12); right-click in the text.
  - Expect: each dialog opens on the second monitor inside its work area; the
    context menu opens at the cursor.

## Targeted checks

Work a row when its area changes. Start from the fixture's run folder as in
[Running the checklist](#running-the-checklist); the fixture prints the check
as a `MANUAL` line.

| ID | Area | Fixture | Do, and expect |
|---|---|---|---|
| T1 | Autocomplete | `autocomplete-order` | Complete Word (Ctrl+Alt+Enter) after `al`, select `alphabet`, type `h`: the selection stays. |
| T2 | Color definitions | `colordef-hotspot` | Hover `#112233` and `#80112233` in each Color Definition Hotspots mode: the tip shows the color, with alpha. |
| T3 | Favorites | `favorites-names` | Open Favorites (Alt+I): the three links, also the non-ASCII one, are listed and open. |
| T4 | New window | `new-window-folder-line` | Select `sub` in `links.txt`, Alt+N: the new window's Open dialog starts in `sub`. |
| T5 | Open at caret | `open-at-caret-kinds` | File > Launch > Open File from Selection on `missing-name.txt`: a beep, nothing opens. |
| T6 | Link hotspot | `open-at-caret-nonascii` | Hover the links of `input.txt`: the whole path including `:line` is underlined. |
| T7 | Link tooltip | no fixture | View > Display > Show Hyperlink Tooltip; hover `file:///` links to a non-ASCII path with `%20` and to a missing file: the tip names the decoded path and whether it exists. |
| T8 | List icons | `recent-favorites-icons` | Recent Files and Open Favorites: each entry shows its file-type icon. |
| T9 | Run dialog | `suite-dialogs` (`run-dialog`) | Ctrl+R with `C:\Windows\System32\cmd.exe /k echo x`, Browse, pick another file: the dialog starts in the command's folder, the arguments stay. |
| T10 | Toolbar bitmaps | `ini-webtemplate-filters` | Three different strips in `[Toolbar Images]` `BitmapDefault`/`BitmapHot`/`BitmapDisabled`: normal, hot and disabled buttons show theirs. |
| T11 | Zoom | `zoom-tooltip-limits` | Ctrl++ and Ctrl+- to the limits, also on a second monitor: the calltip reads `Zoom: 1000%` and `Zoom: 10%`. |
| T12 | Clamped styles | `suite-dialogs` (`customize-schemes-clamp`) | Mark Occurrences `fore:#00FF00; alpha:300; indic_plain`, Caret `fore:#FF0000; alpha:5`: marks opaque, caret faint but visible. |
| T13 | Documents paths | `csidl-relative-paths` | Load a toolbar bitmap under Documents, Save Settings Now (F7): the saved path starts with `%CSIDL:MYDOCUMENTS%`. |
| T14 | Full screen | `fullscreen-restore` | F11 several times, also on a second monitor: no flicker or leftover frame, the window returns to its place. |
| T15 | Style sizes | `style-parsers` | `code.cpp` with whitespace shown: dots of size 3 and a 4-pixel caret; with `settings-abc.ini` size 2 and a 1-pixel caret. |
| T16 | Font dialog | `style-parsers` | Customize Schemes, C/C++ Keyword, Select Font: Consolas, bold, condensed, Central European script. |
| T17 | `[Styles]` keys | `style-parsers` | Change Auto Select and Use 2nd Default Style in Select Scheme (F12), resize it, F7: the keys appear; set back, F7: they are removed. |
| T18 | Alpha colors | no fixture | `fore:#80FF0000` on a style, current line, caret and whitespace with and without alpha, in both modes: each renders with its alpha. |
| T19 | Message box DPI | `msgbox-system-error` | Lock `locked.txt` (`$f = [IO.File]::Open((Resolve-Path locked.txt), 'Open', 'Read', 'None')`), change and save it, drag the error box to a monitor with another scaling, then `$f.Close()`: the layout holds. |
| T20 | UI language | `lexer-encoding-list-language` | Language `ja-JP` or `ru-RU`, Select Syntax Scheme (F12) and the encoding list (F9): a native reader finds the order right. |
| T21 | IME | no fixture | Type Japanese with the Microsoft IME: the composition shows at the caret and commits as typed. |
| T22 | Search in Files | no fixture | Ctrl+Shift+F with a selection: grepWin starts in the document's folder with the selection as search text. |
| T23 | Suspend | `autosave-background` | `AutoSaveOptions=2` in `[Settings]`, change a file, put Windows to sleep and resume: the file is saved, no question. |
| T24 | Sign-out | `autosave-background` | `AutoSaveOptions=4` in `[Settings]`, change a file, sign out of Windows: the file is saved, no question. |

## Maintaining this list

- A fixture's `Manual(...)` call and its item or row describe the same check:
  add, change or remove them together, and keep the fixture name on it.
- A check that becomes automated leaves this list.
- A smoke item is a check whose failure most users would meet; any other
  visual or input check is a targeted row.
