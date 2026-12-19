# Tests, CI and Static Analysis

When to read: Test scripts, CI, GUI tests, static analysis

Run commands from the repository root; tool discovery and build prerequisites are in [Windows build and test](windows-build-and-test.md), native runners in [Focused native tests](focused-native-tests.md).

## Tests and CI

- For upstream PRs and CI runs, pass `--repo rizonesoft/Notepad3` to `gh` commands. Unqualified commands in a fork checkout can target the fork, returning a missing PR or an unrelated run; confirm the target with `gh repo view --json nameWithOwner`.
- In Git Bash, an argument that starts with `/` (a search term such as `/f`) is rewritten to a Windows path under the Git install folder before it reaches `gh`, which sends that local path to GitHub. Set `MSYS_NO_PATHCONV=1` for such commands.
- `cmd /d /c "call test\TestFileVersion.cmd"` checks existing x86/x64 binaries against today's date and `Versions\build.txt`. Old local binaries can fail without a source regression; compare the reported expected/actual versions.
- The GUI smoke test requires AutoHotkey v2, Windows PowerShell 5.1 (`powershell`) and an available desktop: `cmd /d /c "cd /d test && call TestAhkNotepad3.cmd"` runs the `test\test_gui` fixture `ci-smoke` on the x64 build, else the x86 build, under `test\test_tmp\gui`, and passes the runner's non-zero exit to CI; do not run it in a read-only review or on a shared desktop without approval. An agent shell may set `NoDefaultCurrentDirectoryInExePath=1`; cmd then does not find `TestAhkNotepad3.cmd` in the current folder, so call it as `.\TestAhkNotepad3.cmd`.
- The fixture GUI tests run with `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests '*' [-Baseline]` (or named fixtures; without names it runs what the gitignored `test-selection.md` ticks, nothing on a fresh checkout) under the same desktop conditions; `powershell` works as well, and the runner and fixture scripts must stay compatible with both; `-Baseline` reruns the failed fixtures (of a suite, the failed cases) on `test\test_gui\_baseline_exe\Notepad3.exe` and separates regressions from pre-existing failures; `-BaselineAll` runs everything on both. Suites run several cases in one Notepad3 instance. Authoring rules and known failures: [GUI tests](../../test/test_gui/README.md). To start Notepad3 by hand with a fixture's settings, pass an absolute `/f` path: a relative one resolves against the exe's directory (`_PrepareIniFileArgument` in `src\Notepad3.cpp`).
- In the shared CI `shell: cmd` test step, preserve `|| exit /b 1` after the version test so the GUI command cannot mask its failure.

## Formatting and analysis

`src\.clang-format` and `.editorconfig` are the formatting sources of truth; do not reformat unrelated legacy code. clang-format, clang-tidy, and clangd may be installed under Visual Studio's `VC\Tools\Llvm\x64\bin` even when absent from PATH.

`src\.clang-tidy` and `minipath\.clang-tidy` enforce the C++ idioms of first-party code; `pwsh -NoProfile -File Build\scripts\Test-CppIdioms.ps1` runs them on every first-party `.cpp` file (x64 Release and x86 Debug defines) and exits 1 on any finding. clang-tidy always reports in the file it is run on, so vendored `.cpp` files stay out only because the script does not pass them. Its `-Fix` applies clang-tidy's fixes, but `modernize-use-using` drops `const` from pointer typedefs (`typedef const T* P` becomes `using P = T*`): review them. Four other checks give wrong fixes here: `readability-redundant-string-cstr` removes a `.c_str()` that deliberately cuts a Win32 output buffer or a string with an embedded NUL at the first NUL (`test\test_unit\dialogs\TestToolLaunch.cpp` pins one), and `misc-include-cleaner` reports a header as unused when only a later header needs it (`<cstdint>` in `src\DarkMode\DarkMode.cpp` for the vendored `IatHook.hpp`), or when it holds the only definitions of functions other files call (`ListViewUtil.hpp` there, `InitListView`): only the link fails, so link and compare the generated code after removing includes, and mark a needed one `// IWYU pragma: keep (<reason>)`. Visual Assist's code inspection runs `misc-include-cleaner` without the `.clang-tidy` `CheckOptions`, so it reports the SDK entry headers and `TargetVersion.h` that `IgnoreHeaders` exempts: those findings are not to be fixed by removing the include. `misc-const-correctness` makes a pointee `const` although the code writes through `*p++ =` (`StrCutIW` and `ReadVectorFromString` in `src\Helpers.cpp`), and `readability-non-const-parameter` turns `LPWSTR` into `const LPWSTR`, a constant pointer, where `LPCWSTR` is meant (`InitInstance` in `minipath\src\minipath.cpp`). To survey other checks without editing the configs, pass `--checks=<list>` and `--warnings-as-errors=-*` with the script's flags: clang-tidy appends both to the `.clang-tidy` values, so the header filters apply and findings leave the exit code 0. clang-tidy suppresses findings inside Windows SDK macros unless `--system-headers` is passed, so a check on `memset`/`memcpy` (such as `bugprone-undefined-memory-manipulation`) does not see `ZeroMemory`/`CopyMemory`; with the flag, the enforced checks also report inside SDK headers, so the script runs `bugprone-undefined-memory-manipulation` and `bugprone-suspicious-memory-comparison` in a second pass with the flag and `--checks=-*,<list>`. Its `-Path` checks other `.cpp` files with the `src` flags; `pwsh -NoProfile -File Build\scripts\tests\Test-CppIdioms.Tests.ps1` runs it on fixtures in a disposable temporary folder. No compilation database is set up, and `test\RunTests.ps1 -Sanitize` builds the runners with AddressSanitizer; the manual checks below are compile-only. Tool availability alone is not a passing analysis run; report such checks as unrun unless configured and exercised for the affected code.

To check a change with MSVC code analysis and clang-cl, compile into separate directories (reusing them recompiles only changed units), then read the results:

```powershell
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -property installationPath
$msbuild = Join-Path $vs 'MSBuild\Current\Bin\MSBuild.exe'
$out = "$env:TEMP\np3-check"
$common = 'src\Notepad3.vcxproj', '/t:ClCompile', '/p:Configuration=Release', '/p:Platform=x64',
          '/p:BuildProjectReferences=false', '/m', '/v:minimal'
& $msbuild @common /p:RunCodeAnalysis=true "/p:IntDir=$out\analyze\int\" "/p:OutDir=$out\analyze\out\"
if ($LASTEXITCODE -ne 0) { throw "Analysis compile failed: $LASTEXITCODE" }
Get-ChildItem "$out\analyze\int\*.nativecodeanalysis.xml" |
    ForEach-Object { ([xml](Get-Content -Raw $_)).DEFECTS.DEFECT } | Where-Object { $_ } |
    ForEach-Object { '{0}({1}): C{2} {3}' -f $_.SFA.FILENAME, $_.SFA.LINE, $_.DEFECTCODE, $_.DESCRIPTION } |
    Sort-Object -Unique
$env:_CL_ = '-Wno-error -Wno-unused-command-line-argument'
& $msbuild @common /p:PlatformToolset=ClangCL "/p:IntDir=$out\clang\int\" "/p:OutDir=$out\clang\out\" 2>&1 |
    Select-String ': (warning|error)' | ForEach-Object { ($_ -replace ' \[O:.*', '').Trim() } | Sort-Object -Unique
Remove-Item Env:_CL_
```

Compare the output with a run on the unchanged base rather than expecting none; MSB8029 (output under the temporary directory) is harmless.

- `/p:RunCodeAnalysis=true` on the isolated `ClCompile` above writes its findings to `*.nativecodeanalysis.xml` files in `IntDir`, not to the build log; a clean log does not mean no findings. A unit that fails to compile keeps its earlier XML, so check the exit status before trusting the files.
- A clang-cl compile check (`/p:PlatformToolset=ClangCL`) needs the environment variable `_CL_=-Wno-unused-command-line-argument`: clang-cl ignores the project's `/GT`, and `/WX` turns that warning into an error. Add `-Wno-error` to see every warning rather than stopping at the first.
- For an MSVC AddressSanitizer run, pass `-Sanitize` to `test\RunTests.ps1` (see [Focused native tests](focused-native-tests.md)).
