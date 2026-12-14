# Windows Build and Test

When to read: Build, MSBuild, CI, test scripts, Python scripting

Run commands from the repository root. Discover installed tools before assuming they are on PATH.

## Focused feedback

See [Focused native tests](focused-native-tests.md) for runner commands and safety boundaries, and [Native test coverage](native-test-coverage.md) for coverage.

For compiler-only feedback on the main project, locate MSBuild:

```powershell
$msbuild = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" `
    -latest -requires Microsoft.Component.MSBuild `
    -find MSBuild\**\Bin\MSBuild.exe | Select-Object -First 1
if (!$msbuild) { throw 'MSBuild not found' }
& $msbuild src\Notepad3.vcxproj /t:ClCompile /p:Configuration=Release /p:Platform=x64 /nologo /v:minimal
if ($LASTEXITCODE -ne 0) { throw "Compilation failed: $LASTEXITCODE" }
```

`ClCompile` is not a linked application build: it does not validate resource DLLs or integration with rebuilt dependencies. To isolate compiler outputs, add `/p:BuildProjectReferences=false` and override `IntDir` / `OutDir` with separate directories outside the checkout. Do not clean existing user build outputs.

## Linked builds and prerequisites

- When isolating a solution build with `ForceImportBeforeCppTargets`, verify that the exact target file exists and evaluate each project's output, intermediate and post-build destinations before starting. A mistyped, nonexistent import path was silently ignored in a Release/Win32 build, which wrote to the default shared `Bin` outputs instead ([application defaults](../../src/Notepad3.vcxproj#L180-L182)).
- [Notepad3](../../src/Notepad3.vcxproj#L261) and [MiniPath](../../minipath/minipath.vcxproj#L207) explicitly use `/EHs` in their project configurations (`SyncCThrow`); this supports standard C++ unwinding without assuming `extern "C"` functions cannot throw. In isolated Debug/Release Win32/x64 builds, Scintilla and Lexilla used `/EHsc`.
- Keep `/Zc:__cplusplus` in [Notepad3's options](../../src/Notepad3.vcxproj#L260): without it MSVC reports `__cplusplus` as `199711L`, and TinyExpr++ compiles its rotate operators only under `__cplusplus >= 202002L` ([gate](../../src/tinyexprcpp/tinyexpr.cpp#L2584)). `test\test_regression\TestTinyExpr.ps1` sets the switch itself, so it does not detect its removal from the project.
- Language-project post-build steps delete and regenerate MUI outputs relative to `TargetDir`; verify those destinations before redirecting or running a build against shared outputs ([example](../../language/np3_en_us/np3_en_us.vcxproj#L418-L421)).
- `Build\Build_x64.cmd [Release|Debug]` invokes the full solution for one platform; variants are `_Win32`, `_ARM64`, and `_x64_AVX2`. Default is Release; x64_AVX2 maps to platform x64 and configuration `Release_AVX2` / `Debug_AVX2` in `Build\scripts\Build.ps1`. Outputs go to `Bin\$(Configuration)_$(PlatformShortName)_$(PlatformToolset)` ([OutDir](../../src/Notepad3.vcxproj#L180-L182)), so the AVX2 build lands in `Bin\Release_AVX2_x64_v145`, not `Release_x64_AVX2_v145`, and Win32 in `Release_x86_v145`.
- To check what a linked build produced, use `dumpbin /headers` (machine `14C`, `8664` or `AA64`; `CET compatible` except on ARM64), `dumpbin /loadconfig` (`0800 Dependent Load Flag`) and `dumpbin /dependents` (no CRT DLL, `UxTheme.dll` delayed). AVX2 and plain x64 have the same machine type; only the compiler command line shows `/arch:AVX2`.
- For missing packages or a first build, use a current NuGet CLI: `nuget restore Notepad3.sln`. CI provisions it with `NuGet/setup-nuget`. The bundled `.nuget\NuGet.exe` is legacy (2.7); its restore compatibility has not been verified.
- `pwsh -NoProfile -File Version.ps1` regenerates `src\VersionEx.h` and `res\Notepad3.exe.conf.manifest` and updates version bookkeeping in `Versions\`. It changes local build state; do not run it solely for a documentation check.
- `Build\BuildAll.cmd` builds all four platforms; `Build\Clean.cmd` removes build outputs. Neither is required for a docs-only change.

Equivalent Release/x64 solution invocation after discovering MSBuild above:

```powershell
& $msbuild Notepad3.sln /m /p:Configuration=Release /p:Platform=x64 /nologo /v:minimal
if ($LASTEXITCODE -ne 0) { throw "Build failed: $LASTEXITCODE" }
```

Use the default solution target for integration, as CI does. If a narrower target fails, record its exact command and project context rather than assuming it is universally unsupported. Exit status is required; a fresh `Bin\Release_x64_v145\Notepad3.exe` timestamp alone does not establish a successful build.

## Tests and CI

- For upstream PRs and CI runs, pass `--repo rizonesoft/Notepad3` to `gh` commands. Unqualified commands in a fork checkout can target the fork, returning a missing PR or an unrelated run; confirm the target with `gh repo view --json nameWithOwner`.
- In Git Bash, an argument that starts with `/` (a search term such as `/f`) is rewritten to a Windows path under the Git install folder before it reaches `gh`, which sends that local path to GitHub. Set `MSYS_NO_PATHCONV=1` for such commands.
- Product CI is `.github\workflows\build.yml`: `windows-2025-vs2026`, Release on Win32, x64, x64_AVX2, and ARM64. Version/GUI tests run on Win32 and x64.
- Docs CI is `.github\workflows\docs.yml`; it runs the existing docs checker independently, including Markdown-only changes that skip the product build.
- `cmd /d /c "call test\TestFileVersion.cmd"` checks existing x86/x64 binaries against today's date and `Versions\build.txt`. Old local binaries can fail without a source regression; compare the reported expected/actual versions.
- The GUI smoke test requires AutoHotkey v2, Windows PowerShell 5.1 (`powershell`) and an available desktop: `cmd /d /c "cd /d test && call TestAhkNotepad3.cmd"` runs the `test\test_gui` fixture `ci-smoke` on the x64 build, else the x86 build, under `test\test_tmp\gui`, and passes the runner's non-zero exit to CI; do not run it in a read-only review or on a shared desktop without approval. An agent shell may set `NoDefaultCurrentDirectoryInExePath=1`; cmd then does not find `TestAhkNotepad3.cmd` in the current folder, so call it as `.\TestAhkNotepad3.cmd`.
- The fixture GUI tests run with `pwsh -NoProfile -File test\test_gui\RunGuiTests.ps1 -Tests '*' [-Baseline]` (or named fixtures; without names it runs what the gitignored `test-selection.md` ticks, nothing on a fresh checkout) under the same desktop conditions; `powershell` works as well, and the runner and fixture scripts must stay compatible with both; `-Baseline` also runs each fixture on `test\test_gui\_baseline_exe\Notepad3.exe` and separates regressions from pre-existing failures. Authoring rules and known failures: [GUI tests](../../test/test_gui/README.md). To start Notepad3 by hand with a fixture's settings, pass an absolute `/f` path: a relative one resolves against the exe's directory (`_PrepareIniFileArgument` in `src\Notepad3.cpp`).
- In the shared CI `shell: cmd` test step, preserve `|| exit /b 1` after the version test so the GUI command cannot mask its failure.
- The About-box smoke test uses `PostMessage(WM_COMMAND, ...)` rather than `ControlClick`, which was unreliable on the runner desktop. Query dates/versions with PowerShell, not `wmic`.

## Formatting and analysis

`src\.clang-format` and `.editorconfig` are the formatting sources of truth; do not reformat unrelated legacy code. clang-format, clang-tidy, and clangd may be installed under Visual Studio's `VC\Tools\Llvm\x64\bin` even when absent from PATH.

`src\.clang-tidy` and `minipath\.clang-tidy` enforce the C++ idioms of first-party code (`nullptr`, named casts, `using` instead of `typedef`, `auto` for a variable initialized with a cast or `new`, `starts_with`/`ends_with` instead of a `find`, `rfind` or `compare` prefix test, `std::ranges` algorithms instead of iterator-pair calls, and `find_if`/`any_of` instead of a search loop); `pwsh -NoProfile -File Build\scripts\Test-CppIdioms.ps1` runs them on every first-party `.cpp` file (x64 Release and x86 Debug defines) and exits 1 on any finding. clang-tidy always reports in the file it is run on, so vendored `.cpp` files stay out only because the script does not pass them. Its `-Fix` applies clang-tidy's fixes, but `modernize-use-using` drops `const` from pointer typedefs (`typedef const T* P` becomes `using P = T*`): review them. Four other checks give wrong fixes here: `readability-redundant-string-cstr` removes a `.c_str()` that deliberately cuts a Win32 output buffer or a string with an embedded NUL at the first NUL (`test\test_harness\TestRunDialog.cpp` pins one), and `misc-include-cleaner` reports a header as unused when only a later header needs it (`<cstdint>` in `src\DarkMode\DarkMode.cpp` for the vendored `IatHook.hpp`). `misc-const-correctness` makes a pointee `const` although the code writes through `*p++ =` (`StrCutIW` and `ReadVectorFromString` in `src\Helpers.cpp`), and `readability-non-const-parameter` turns `LPWSTR` into `const LPWSTR`, a constant pointer, where `LPCWSTR` is meant (`InitInstance` in `minipath\src\minipath.cpp`). To survey other checks without editing the configs, pass `--checks=<list>` and `--warnings-as-errors=-*` with the script's flags: clang-tidy appends both to the `.clang-tidy` values, so the header filters apply and findings leave the exit code 0. clang-tidy suppresses findings inside Windows SDK macros unless `--system-headers` is passed, so a check on `memset`/`memcpy` (such as `bugprone-undefined-memory-manipulation`) does not see `ZeroMemory`/`CopyMemory`; with the flag, the enforced checks also report inside SDK headers, so the script runs `bugprone-undefined-memory-manipulation` and `bugprone-suspicious-memory-comparison` in a second pass with the flag and `--checks=-*,<list>`. Its `-Path` checks other `.cpp` files with the `src` flags; `pwsh -NoProfile -File Build\scripts\tests\Test-CppIdioms.Tests.ps1` runs it on fixtures in a disposable temporary folder. No compilation database is set up, and `test\RunTests.ps1 -Sanitize` builds the runners with AddressSanitizer; the manual checks below are compile-only. Tool availability alone is not a passing analysis run; report such checks as unrun unless configured and exercised for the affected code.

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
- For an MSVC AddressSanitizer run, pass `-Sanitize` to `test\RunTests.ps1` (see [Focused native tests](focused-native-tests.md)); the `operator new` fault injection works under ASan.

## Python environment

For scripting tasks, check for the optional git-ignored virtual environment before activating it, and inspect its Python version rather than assuming one:

```powershell
$activate = '.\.venv\Scripts\Activate.ps1'
if (Test-Path -LiteralPath $activate -PathType Leaf) {
    . $activate
    try {
        python --version
        if ($LASTEXITCODE -ne 0) { throw "Python failed: $LASTEXITCODE" }
    } finally {
        deactivate
    }
} else {
    Write-Output 'No .venv; check whether py or python is available.'
}
```

Activate, run Python and deactivate in the same shell call; activation does not persist across separate agent shell calls. If the venv is absent, check `py` / `python` instead; do not require or create a venv. Ask before installing dependencies, and do so only when required by the task.

## Windows platform support

Supported platforms: Win32 (x86), x64, x64_AVX2, and ARM64. ARM 32-bit is not supported; `Release|ARM` maps to Win32.

- For the Notepad3 application, solution `Debug|ARM64` maps to `Debug|Win32` and has no `Build.0` entry; a successful solution build in that configuration does not establish a Debug ARM64 application build ([mapping](../../Notepad3.sln#L384-L389)).
- Both ARM64 and x64 define `_WIN64`; use `_M_ARM64` or `NP3_BUILD_ARM64` in `TypeDefs.h` to distinguish them.
- ARM64 build settings include `CETCompat=false` (CET is x86/x64 only), `TargetMachine=MachineARM64`, and `_WIN64`. Related scripts: `Build\scripts\FixARM64{CETCompat,CrossCompile,OutDir}.ps1`.
- An ARM64 `ClCompile` needs the v145 ARM64 build tools; without them MSBuild stops with `MSB8020: The build tools for v145 ... cannot be found` before compiling, and CI's ARM64 leg is the only ARM64 check.
