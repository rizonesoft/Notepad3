# Manual GUI checklist

The checks of Notepad3 that the AutoHotkey fixtures cannot make: how something
looks, real mouse input, the tray, a second monitor with another scaling, a
native reader's judgement. Work through it before a release and after changes
to the UI, rendering, DPI handling, dialogs or menus.

## Running the checklist

1. **Copy, then tick.** This file is the unticked template. Copy it to
   `test\test_tmp\manual-checklist-<date>.md` (ignored by Git) and fill the run
   record and the ticks there.
2. **Prepare the fixtures.** Run the fixtures this list names, so their run
   folders exist and their automated parts have passed:

   ```powershell
   pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests autocomplete-order,colordef-hotspot,context-menus,csidl-relative-paths,suite-dialogs,dark-mode-print-default,dark-mode-setting,dialog-placement,favorites-names,suite-find,fullscreen-restore,ini-webtemplate-filters,lexer-encoding-list-language,menu-toolbar-states,msgbox-system-error,new-window-folder-line,open-at-caret-kinds,open-at-caret-nonascii,recent-favorites-icons,style-parsers,suite-editing,zoom-tooltip-limits
   ```

   A fixture that fails its automated checks gets triaged first (see the
   [README](README.md#triage)); its manual items wait.
3. **Start Notepad3 from the fixture's run folder**
   (`test\test_tmp\gui\<timestamp>\<fixture>\`, it holds the exe and the
   fixture's files) with `Notepad3.exe /f settings.ini <file>`, or without
   `/f` where the fixture ships `Notepad3.ini`. Items without a fixture name
   their own start.
4. **Work the flows in order.** Each flow names its setup once; do the setup,
   then its items top to bottom.
5. **Each item reads:** *Checks* (what the item protects), *Do* (the steps),
   *Expect* (the pass result). Tick only when everything under *Expect* holds.
6. **On a failure:** leave the box empty, write `FAIL:` with what you saw under
   the item, take a screenshot, and go on. Compare with the baseline build
   ([`_baseline_exe`](_baseline_exe/baseline.md)) before reporting: a failure
   the baseline shows too is pre-existing. On a crash or hang, note the item,
   restart Notepad3 and continue with the next item.
7. **Close the run:** fill the result line; report each failure as an issue or
   in the pending list of the change under test.

### Equipment

- A second monitor with a different scaling (for example 100 % and 150 %),
  placed left of or above the primary one, so that it has negative
  coordinates.
- Language DLLs for `de-DE` and a non-Latin language (`ja-JP` or `ru-RU`), and
  a native reader of that language for item F1.
- A standard (non-elevated) user, and a folder that user cannot write to.
- The baseline build in `_baseline_exe\Notepad3.exe`.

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

## Flow A: single monitor, light mode

Setup: one monitor at 100 % scaling, Windows in light mode.

- [ ] **A1 Autocomplete keeps its selection** (`autocomplete-order`)
  - Checks: typing does not move the selection in the word list.
  - Do: open `input.txt`, type `al` at the end, press Ctrl+Alt+Enter
    (Complete Word), move the selection to `alphabet`, type `h`.
  - Expect: `alphabet` stays selected; the list does not flicker to another
    word.
- [ ] **A2 Color definition hover tip** (`colordef-hotspot`)
  - Checks: the tip of a color definition shows the color it names.
  - Do: open `colors.txt`; for each mode under View > Color Definition
    Hotspots (RGB+A, A+RGB, BGRA), hover over `#112233` and `#80112233`.
  - Expect: the box behind the text shows the color, with alpha for the
    8-digit form; the text stays readable on it.
- [ ] **A3 Brace highlighting** (`suite-editing`, case `edit-commands`)
  - Checks: matching and unmatched braces are marked.
  - Do: open `code.cpp`; put the caret next to each of `( ) [ ] { }`, then
    next to an unmatched one.
  - Expect: the matching brace pair highlights; an unmatched brace shows the
    bad-brace style.
- [ ] **A4 Favorites list** (`favorites-names`)
  - Checks: links created by Add to Favorites appear and work.
  - Do: File > Favorites > Open Favorites (Alt+I); open each entry.
  - Expect: the three links are listed by their names, including the
    non-ASCII one; each opens the file.
- [ ] **A5 Find scrolls to far matches** (`suite-find`, case `find-next-prev-close`)
  - Checks: find keeps the match in view and does not jump on close.
  - Do: open `input.txt`, open Find (Ctrl+F) with `target` (three matches,
    screens apart), press F3 several times, close the dialog.
  - Expect: each match scrolls into view; closing leaves the view where it is.
- [ ] **A6 Find box coloring** (`suite-find`, case `find-statusbar`)
  - Checks: the find box signals no match and invalid regex.
  - Do: open Find (Ctrl+F); type a text with no match; switch on regular
    expressions and type an invalid one (for example `a(`).
  - Expect: the find box shows the no-match coloring, then the error
    coloring.
- [ ] **A7 Fold margin** (`suite-editing`, case `folding-commands`)
  - Checks: folding by mouse and its rendering.
  - Do: open `input.cpp`; click the fold markers in the margin to fold and
    unfold several blocks.
  - Expect: blocks fold and unfold; the +/- symbols and the folded-line marks
    render cleanly.
- [ ] **A8 New window starts in the selected folder** (`new-window-folder-line`)
  - Checks: File > Launch > New Window with a selected folder path.
  - Do: open `links.txt`, select `sub`, press Alt+N.
  - Expect: the new window's Open dialog starts in `sub`. Close the new
    window.
- [ ] **A9 Open at caret on a missing name** (`open-at-caret-kinds`)
  - Checks: the failure feedback of Open File from Selection.
  - Do: open `paths.txt`, put the caret on `missing-name.txt`, choose File >
    Launch > Open File from Selection.
  - Expect: a beep; nothing opens.
- [ ] **A10 Ctrl+click on `file:///` links** (`open-at-caret-kinds`)
  - Checks: file links launch with the shell.
  - Do: type a `file:///` link to `target.txt` and one to the `folder`
    subfolder (full paths of the run folder); Ctrl+click each.
  - Expect: the file opens in its associated program; the folder opens in
    Explorer.
- [ ] **A11 Non-ASCII link underline** (`open-at-caret-nonascii`)
  - Checks: the hotspot covers the whole path.
  - Do: open `input.txt`; hover over each link.
  - Expect: the whole path, including the `:line` suffix, is underlined.
- [ ] **A12 `file:///` hover tip** (no fixture)
  - Checks: the hyperlink tooltip of a local file.
  - Do: switch on View > Display > Show Hyperlink Tooltip; in a document,
    write `file:///` links to an existing file whose path holds non-ASCII
    characters and `%20`, and to a missing file; hover over each.
  - Expect: the tip names the decoded file path and whether it exists.
- [ ] **A13 Recent Files and Favorites icons** (`recent-favorites-icons`)
  - Checks: the list icons load and draw.
  - Do: open File > Recent (Ctrl+Alt+H), then File > Favorites > Open
    Favorites (Alt+I); scroll through each.
  - Expect: each entry shows its file-type icon.
- [ ] **A14 Resizable dialogs** (`suite-dialogs`, case `resizable-dialogs`)
  - Checks: the layout of dialogs at all sizes.
  - Do: open Encoding (F9), Recent Files, Favorites, Add to Favorites and
    Open With (Alt+L); drag each grip to the smallest and a large size.
  - Expect: no control overlaps or is clipped; Add to Favorites resizes in
    width only. No dialog uses the two-list mode (`ResizeDlg_InitY2`); when
    one does, both lists share the extra height.
- [ ] **A15 Run dialog Browse** (`suite-dialogs`, case `run-dialog`)
  - Checks: Browse starts in the command's folder and keeps the arguments.
  - Do: File > Launch > Command (Ctrl+R); enter a command in another folder
    with arguments (for example `C:\Windows\System32\cmd.exe /k echo x`);
    click Browse; pick another file there.
  - Expect: the file dialog opens in the command's folder; the picked file
    replaces the command, the arguments stay.
- [ ] **A16 Toolbar bitmaps** (`ini-webtemplate-filters`)
  - Checks: custom toolbar images in all button states.
  - Do: in `settings.ini` under `[Toolbar Images]`, set `BitmapDefault`,
    `BitmapHot` and `BitmapDisabled` to three visibly different strips; start
    Notepad3; hover a button; look at a disabled one (Undo on a fresh
    document).
  - Expect: normal, hot and disabled buttons show their bitmap.
- [ ] **A17 Menu and toolbar states** (`menu-toolbar-states`)
  - Checks: check marks and greyed items render as their state.
  - Do: open `input.txt`; open the View menu and its submenus; look at the
    toolbar.
  - Expect: check and radio marks sit on the active entries; unavailable
    entries and buttons are greyed.
- [ ] **A18 Theme menu** (`suite-dialogs`, case `theme-menu`)
  - Checks: the theme menu and the theme's colors.
  - Do: open Appearance > Scheme Collection; select each theme.
  - Expect: the entries show the theme names; the radio mark sits on the
    selected one; the editor colors match the theme.
- [ ] **A19 Zoom calltip at the limits** (`zoom-tooltip-limits`)
  - Checks: the zoom calltip text and readability.
  - Do: open `input.txt`; zoom in (Ctrl++) to the upper limit, then out
    (Ctrl+-) to the lower limit.
  - Expect: the calltip reads `Zoom: 1000%`, then `Zoom: 10%`, fully readable.
- [ ] **A20 Clamped scheme values on screen** (`suite-dialogs`, case `customize-schemes-clamp`)
  - Checks: alpha values beyond the range still render sensibly.
  - Do: in Customize Schemes (Ctrl+F12), set "Mark Occurrences (Indicator)"
    to `fore:#00FF00; alpha:300; indic_plain` and "Caret (Color, Size 1-20)"
    to `fore:#FF0000; alpha:5`; select a word that occurs several times.
  - Expect: the occurrence marks are opaque; the caret is faint but visible.
- [ ] **A21 `%CSIDL:MYDOCUMENTS%` for toolbar bitmaps** (`csidl-relative-paths`)
  - Checks: a path under Documents is stored relative to it.
  - Do: View > Panels > Load Toolbar Theme, pick a bitmap under Documents
    (for example the run folder's `toolbar48.bmp` of `ini-webtemplate-filters`,
    copied there);
    Settings > Advanced Configuration > Save Settings Now (F7); open the
    settings file (Ctrl+F7).
  - Expect: the saved bitmap path starts with `%CSIDL:MYDOCUMENTS%`.
- [ ] **A22 Full-screen toggle redraw** (`fullscreen-restore`)
  - Checks: F11 redraws cleanly.
  - Do: press F11 several times.
  - Expect: no flicker, no leftover frame; the window returns to its place.
- [ ] **A23 Style sizes on screen** (`style-parsers`)
  - Checks: parsed whitespace and caret sizes are visible.
  - Do: start with `settings.ini`, open `code.cpp`, show whitespace
    (View > Show Whitespace); repeat with `settings-abc.ini`.
  - Expect: dots of size 3 and a 4-pixel caret; with `settings-abc.ini` dots
    of size 2 and a 1-pixel caret, both visible.
- [ ] **A24 Font dialog of a parsed style** (`style-parsers`)
  - Checks: the font dialog reads the parsed style values.
  - Do: Customize Schemes (Ctrl+F12), C/C++ Source Code, Keyword; Select Font.
  - Expect: Consolas, bold, condensed and the charset 238 (Central European)
    script.
- [ ] **A25 `[Styles]` keys on save** (`style-parsers`)
  - Checks: only non-default Select Scheme settings are written.
  - Do: in Select Scheme (F12) change Auto Select and Use 2nd Default Style,
    resize the dialog, Save Settings Now (F7); set both back, save again.
  - Expect: the `[Styles]` keys appear after the first save and are removed
    after the second.

## Flow B: dark and light mode

Setup: one monitor; switch Windows between dark and light apps mode as the
items say.

- [ ] **B1 Dark and light mode look** (`dark-mode-setting`, `dark-mode-print-default`)
  - Checks: every part of the window follows the mode.
  - Do: switch Appearance > Windows Dark Mode on and off (and the Windows
    setting for auto); open a dialog (Find, Customize Schemes) in each mode.
  - Expect: title bar, menus, toolbar, status bar, editor and dialogs use the
    matching colors; nothing stays in the other mode.
- [ ] **B2 Fonts and colors render** (`suite-dialogs`, case `customize-schemes-font`)
  - Checks: Select Font changes reach the preview and the editor.
  - Do: open `input.cpp`; in Customize Schemes pick a different font and
    colors for the global default, the C++ default and one style; repeat with
    dark mode on.
  - Expect: the preview and the editor show the chosen font and colors in
    both modes.
- [ ] **B3 Colors with alpha** (no fixture)
  - Checks: alpha colors in schemes render in both modes.
  - Do: in Customize Schemes set a style to `fore:#80FF0000`, and the
    current-line highlight, caret and whitespace colors with and without
    alpha; switch dark mode on and off.
  - Expect: each renders with its alpha in both modes, matching the baseline.

## Flow C: second monitor with another scaling

Setup: move the Notepad3 window to the second monitor (other scaling,
negative coordinates).

- [ ] **C1 Dialog placement** (`dialog-placement`)
  - Checks: dialogs open on the window's monitor.
  - Do: open Encoding (F9), Find/Replace (Ctrl+H) and Customize Schemes
    (Ctrl+F12).
  - Expect: each opens on the second monitor, inside its work area.
- [ ] **C2 Context menus** (`context-menus`)
  - Checks: menu position under another scaling.
  - Do: right-click in the text and in the margin.
  - Expect: each menu opens at the cursor.
- [ ] **C3 Full-screen toggle** (`fullscreen-restore`)
  - Checks: F11 on the second monitor.
  - Do: press F11 twice.
  - Expect: full screen covers the second monitor; the window returns to its
    place there, without flicker or leftover frame.
- [ ] **C4 Zoom calltip** (`zoom-tooltip-limits`)
  - Checks: the calltip under another scaling.
  - Do: repeat A19.
  - Expect: as A19, on the second monitor.
- [ ] **C5 Message box across scalings** (`msgbox-system-error`)
  - Checks: the system-error box keeps its layout on a scale change.
  - Do: open `locked.txt` and change it; lock it from PowerShell in the run
    folder with
    `$f = [IO.File]::Open((Resolve-Path locked.txt), 'Open', 'Read', 'None')`;
    save (Ctrl+S); drag the error box to the other monitor. Then
    `$f.Close()`.
  - Expect: text and buttons keep their layout on both monitors.

## Flow D: real mouse and the tray

Setup: one monitor; use the physical mouse and keyboard.

- [ ] **D1 Context menus by real input** (`context-menus`)
  - Checks: the real right-click and keyboard routes.
  - Do: open `input.txt`; right-click the text, the margin, the menu bar and
    the status bar; press Shift+F10 in the text.
  - Expect: each menu opens at the click point, Shift+F10 at the caret.
- [ ] **D2 Tray icon menu** (`context-menus`)
  - Checks: the tray icon's menu.
  - Do: switch on Settings > Window > Minimize To Tray; minimize; right-click
    the tray icon.
  - Expect: the menu opens at the cursor; Open Notepad3 restores the window.

## Flow E: file system rights

Setup: Notepad3 running as a standard user.

- [ ] **E1 Save into a read-only folder** (`msgbox-system-error`)
  - Checks: the save-error path for missing write access.
  - Do: open `readonly.txt`; Save As (F6) into a folder you cannot write to.
  - Expect: the question to relaunch elevated; when elevated, the error box
    with "Access is denied." Both match the baseline.

## Flow F: UI language

Setup: the language DLL of a non-Latin language installed; a native reader at
hand.

- [ ] **F1 List order in a non-Latin language** (`lexer-encoding-list-language`)
  - Checks: linguistic ordering beyond Latin scripts.
  - Do: Settings > Language > `ja-JP` or `ru-RU`; open Select Syntax Scheme
    (F12) and the encoding list (F9).
  - Expect: a native reader finds both lists in the order they expect.

## Maintaining this list

- A fixture's `Manual(...)` call and its item here describe the same check:
  add, change or remove them together, and keep the fixture name on the item.
- A check that becomes automated leaves this list.
- A feature with visual or input behavior that AutoHotkey cannot check gets an
  item in the flow whose setup it needs.
