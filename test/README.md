# Running the native tests

`RunTests.ps1` runs the local native test runners in parallel and prints one
summary at the end. Run it from the repository root in PowerShell 7 (`pwsh`)
with the Visual C++ build tools installed.

| Folder | Contents | Sequential runner |
|---|---|---|
| [`test_regression`](test_regression/README.md) | Product-behavior regressions | `RunRegressionTests.ps1` |
| [`test_harness`](test_harness/README.md) | Module characterization tests for refactoring | `RunModuleTests.ps1` |
| [`test_unit`](test_unit/README.md) | Catch2 unit tests of first-party modules | `RunUnitTests.ps1` |

CI runs none of these tests.

AutoHotkey GUI tests against a built Notepad3 live in [`test_gui`](test_gui/README.md)
with their own runner, `RunGuiTests.ps1`.

## Examples

```powershell
# Everything, on x86 and x64.
pwsh -NoProfile -File test\RunTests.ps1 -Suite all

# One folder.
pwsh -NoProfile -File test\RunTests.ps1 -Suite regression

# Selected runners on one architecture (names with or without .ps1).
pwsh -NoProfile -File test\RunTests.ps1 -Tests TestPathLib,TestNotepad3 -Architecture x64
```

## Options

| Option | Meaning |
|---|---|
| `-Suite harness\|regression\|unit\|all` | Every `Test*.ps1` in the folder(s); `RunUnitTests.ps1` for `unit`. |
| `-Tests a,b,...` | Named runners; the folder is found by name. |
| `-Architecture x86,x64` | Architectures to build; default both. Runners without an `-Architecture` parameter run once. |
| `-ThrottleLimit n` | Concurrent runs; default half the logical processors. |
| `-IncludeWindowTests` | Also run the tests that create Win32 windows (see below). |
| `-Sanitize` | Build every runner with AddressSanitizer (`/fsanitize=address`, set through `_CL_` and `_LINK_`) and put its runtime on `PATH`. |

Pass either `-Suite` or `-Tests`.

## Results

Each runner and architecture runs as its own process; every run builds in its
own directory under `test\test_tmp`, so runs do not interfere. The summary
lists each run with its result and duration, then the last lines of every
failed run's log. Full logs stay in `test\test_tmp\runs\<timestamp>`. The
script exits with 1 if any run failed.

## Window tests

`TestLexerDialogSorting`, `TestZoomTooltipPosition` and the windowed mode of
`TestDlapi` create Win32 windows. Without `-IncludeWindowTests` the first two
are reported as skipped and `TestDlapi` runs with `-Windowless`. With it, they
run one at a time after the parallel runs, so they do not compete for focus.
They can disturb work on the same desktop; run them only when that is
acceptable.
