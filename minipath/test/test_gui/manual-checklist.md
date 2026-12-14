# MiniPath manual GUI checklist

The checks of MiniPath that the AutoHotkey fixtures cannot make: system
dialogs, the shell, drag and drop, the tray and how the window looks. Work
through it before a release and after changes to MiniPath's dialogs, file
operations or window handling. Running it, failures and the run record work
as in Notepad3's [manual checklist](../../../test/test_gui/manual-checklist.md#running-the-checklist),
with these differences:

- Prepare the fixtures with
  `pwsh -NoProfile -File minipath\test\test_gui\RunGuiTests.ps1 -Tests launch-target,navigation-fileops,settings-roundtrip`.
- Start MiniPath from the fixture's run folder
  (`test\test_tmp\gui-minipath\<timestamp>\<fixture>\`) with
  `minipath.exe /n /f settings.ini <folder>`; items without a fixture start
  the same way from any run folder.
- The baseline build is `minipath\test\test_gui\_baseline_exe\minipath.exe`.
- Equipment: Notepad3 and Explorer open next to MiniPath (B1), a file with
  the hidden attribute (B3).

Copy this file to `test\test_tmp\manual-checklist-minipath-<date>.md` and fill
the run record there.

| Field | Value |
|---|---|
| Date | |
| Tester | |
| Build (version, configuration, Win32/x64) | |
| Windows version | |
| Fixture run folder | `test\test_tmp\gui-minipath\` |
| Result (passed / failed / skipped, item IDs) | |

## Flow A: dialogs and file operations

Setup: one monitor; MiniPath started from the fixture's run folder.

- [ ] **A1 Target Application: Browse** (`launch-target`)
  - Checks: picking the target program with the file dialog.
  - Do: Setup Target (Ctrl+F12); choose "Use the following target
    application"; click the browse button and pick `tools\other recorder.cmd`.
  - Expect: the field shows the program quoted (it holds a blank) and
    relative to the application folder where possible.
- [ ] **A2 Target Application: Find Window** (`launch-target`)
  - Checks: picking the target window with the crosshair.
  - Do: in Setup Target choose "Send a file open message to target
    application window", click Find Window, drag the crosshair over a
    Notepad3 window, OK.
  - Expect: the Find Window dialog shows the window title while dragging;
    after OK the target path holds Notepad3's program, quoted where it has
    blanks and application-relative where possible.
- [ ] **A3 Delete** (`navigation-fileops`)
  - Checks: the shell delete with recycle bin and confirmation.
  - Do: in `tree\sub`, delete `a.txt` with Del, with "Move deleted files to
    the recycle bin" on (Options > General); delete `b.txt` with
    Ctrl+Shift+Del.
  - Expect: Del asks and moves the file to the recycle bin; Ctrl+Shift+Del
    deletes without asking. Each file leaves the list, and the focus moves to
    the item before it.
- [ ] **A4 Move** (`navigation-fileops`)
  - Checks: Copy/Move with the Move action.
  - Do: select `tree\other\keep.txt`, Copy/Move (F6), destination `tree\sub`,
    Move, OK.
  - Expect: the file leaves the list and appears in `tree\sub`.
- [ ] **A5 Options > Locations browse buttons** (`settings-roundtrip`)
  - Checks: the browse buttons of the Quick View program and the favorites
    folder.
  - Do: Options (F12) > Locations; with `"qv dir\viewer.cmd" -x` as Quick
    View program, browse and pick `qv dir\viewer.cmd` again; browse the
    favorites folder and pick `fav2`.
  - Expect: the Quick View field holds the picked program and keeps `-x`;
    the favorites field holds `fav2`.

## Flow B: shell, tray and window look

Setup: one monitor; MiniPath started from any run folder.

- [ ] **B1 Drag a file out of the list** (no fixture)
  - Checks: the list as a drag source.
  - Do: drag a file from the list into an Explorer folder, then into a
    Notepad3 window.
  - Expect: Explorer copies the file; Notepad3 opens it.
- [ ] **B2 Minimize to the tray** (no fixture)
  - Checks: the tray icon and its menu.
  - Do: switch on Options > General > "Minimize to system tray"; minimize;
    click the tray icon; minimize again and right-click the tray icon.
  - Expect: the window leaves the taskbar; a click restores it; the
    right-click menu opens at the cursor, "Open MiniPath" restores and "Exit
    MiniPath" exits.
- [ ] **B3 Hidden files fade** (no fixture)
  - Checks: the faded look of hidden items.
  - Do: open a folder with a hidden file; switch on System Objects (list
    background context menu > Show); restart with `NoFadeHidden=1` in
    `[Settings2]`.
  - Expect: the hidden file is drawn faded (like a cut item); with
    `NoFadeHidden=1` it is drawn normally.
- [ ] **B4 Transparency on focus loss** (no fixture)
  - Checks: the opacity of the active and the inactive window.
  - Do: in `[Settings2]` set `OpacityLevel=75` and `FocusLostOpacity=40`;
    start; toggle transparency with Ctrl+U; click another window each time.
  - Expect: with transparency off the window is opaque while active and 40 %
    inactive; with it on, 75 % active and 40 % inactive (the lower of the
    two).

## Maintaining this list

As for [Notepad3's list](../../../test/test_gui/manual-checklist.md#maintaining-this-list):
a fixture's `Manual(...)` call and its item change together, an automated
check leaves the list, and a new visual or shell behavior gets an item.
