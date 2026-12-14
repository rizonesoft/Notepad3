# MiniPath GUI tests

AutoHotkey v2 scripts that drive a built MiniPath through its commands, dialogs and
directory list; not run in CI. Runner, options, selection list, output protocol, results,
baseline comparison and triage work as for Notepad3's [GUI tests](../../../test/test_gui/README.md);
this page lists what differs.

```powershell
# The fixtures selected in test-selection.md, against bin\Release_x64_v145\minipath.exe.
pwsh -NoProfile -File minipath\test\test_gui\RunGuiTests.ps1

# Named fixtures, compared with the baseline build in _baseline_exe.
pwsh -NoProfile -File minipath\test\test_gui\RunGuiTests.ps1 -Tests 'ini-*',launch-target -Baseline
```

- `-Binary` names a `minipath.exe`; its `lng\mplng.dll` and `lng\<locale>\mplng.dll.mui` are copied along.
- `-Baseline` runs [`_baseline_exe\minipath.exe`](_baseline_exe/baseline.md).
- Run folders and logs: `test\test_tmp\gui-minipath\<timestamp>\<fixture>[.baseline]`.
- Fixtures include [`lib\MpGui.ahk`](lib/MpGui.ahk) and end with `MpFinish()`; `settings.ini` is
  passed with `/f`, and every start adds `/n`, so a running MiniPath of the desktop is never reused.
  Test INIs set `ReuseWindow=0` and `PreferredLanguageLocaleName=en-US` unless the test is about languages.
- Launched programs are `.cmd` helpers in the fixture that write their arguments to a file of the run dir.
- No fixture changes anything outside its run folder.

## Writing fixtures

- **Ids, not text:** commands and dialog controls from `minipath\language\common_res.h`; en-US
  dialog titles from `minipath\language\mp_en_us\dialogs_en_us.rc`.
- **Directory list:** the title shows the folder (`MpCurrentDir`); `ListSelect` selects an item through
  `LVM_SETITEMSTATE` in MiniPath's memory. Items carry Shell display names, which drop known
  extensions when Explorer hides them; `NameMatches` accepts both.
- **Options** is a property sheet: `OpenOptionsPrograms` switches to its fourth page, `CloseOptions`
  presses OK or Cancel.
- **Rename** acts only on a modified name: set `EM_SETMODIFY` after the text.
- **Message boxes:** the only button of an OK box has the id `IDCANCEL`; close it with `BoxEnd`.

## Index

The manual remainders, and checks no fixture can make, are steps in
[`manual-checklist.md`](manual-checklist.md).

| Fixture | Automated | Manual remainder |
|---|---|---|
| `ini-discovery` | `/f` relative to the working directory, `/fx` relative to the executable, absolute and a directory; `minipath.ini` next to the executable and its redirect, a missing redirect target is created; without any INI, Save Settings creates `minipath.ini` next to the executable. | – |
| `launch-target` | A file, a name with a blank and a `.lnk` reach the target application with its parameters; the Target Application dialog writes and uses another program; in launch mode a `.lnk` runs its target. | Browse and Find Window. |
| `navigation-fileops` | Open a folder, up, back, forward; Go To the same folder in another case adds no history entry; File Filter and Show All; Rename selects the renamed item; New Directory creates the folder; Copy to a destination typed in two cases keeps one history entry. | Delete and Move. |
| `settings-roundtrip` | Quick View program and parameters from Options run and survive Save Settings and a restart in `Quikview.exe` and `QuikviewParams`; favorites and Open With folders are stored application-relative off the Program Files drive; clearing the parameters deletes only their key. | Browse buttons. |
| `smoke-language` | Start folder, list, drive box, toolbar, status bar, About box; no window position with `SaveSettings=0`; en-US built in, de-DE from its language pack; an unknown locale warns once and falls back to en-US. | – |

### Known failures

None recorded.
