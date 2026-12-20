# Build scripts

Scripts for building, checking and maintaining the repository. Run them from any folder; each one finds the repository from its own location. Visual Studio's tools are located with `vswhere.exe`, so no Developer Command Prompt is needed.

- The build and maintenance scripts run under Windows PowerShell 5.1 or PowerShell 7. The `Build\*.cmd` wrappers start them with `powershell -ExecutionPolicy Bypass`.
- The `Test-*.ps1` checks need PowerShell 7 (`pwsh -NoProfile -File ...`). They print one `ERROR` line per finding and exit 1 on any finding, 0 otherwise. Each has a test in [`tests\`](tests) that runs on disposable fixtures.

## Build

| Script | Purpose and usage |
|---|---|
| `Build.ps1` | Builds `Notepad3.sln` for one platform with MSBuild: `Build.ps1 -Platform Win32\|x64\|x64_AVX2\|ARM64 [-Configuration Release\|Debug] [-Clean]`. `x64_AVX2` builds platform `x64` with configuration `Release_AVX2`/`Debug_AVX2`. `-Clean` runs the `Clean` target only and does not build. Wrappers: `Build\Build_Win32.cmd`, `Build_x64.cmd`, `Build_x64_AVX2.cmd`, `Build_ARM64.cmd`, each taking `[Release\|Debug]`. Outputs and prerequisites: [Windows build and test](../../agent-trail/build-and-test/windows-build-and-test.md). |
| `BuildAll.ps1` | Builds all four platforms in turn and prints a summary: `BuildAll.ps1 [-Configuration Release\|Debug] [-Clean] [-WhatIf]`. `-WhatIf` prints the MSBuild commands without running them. Wrapper: `Build\BuildAll.cmd [Release\|Debug]`. It prefers a Visual Studio 2022 installation (`vswhere -version [17.0,18.0)`), while the projects use the `v145` toolset; `Build.ps1` takes the latest 17.x or 18.x. |
| `Clean.ps1` | Meant to delete every folder under `Bin`. Wrapper: `Build\Clean.cmd`. It resolves the folder as `Build\Bin`, which does not exist, so it deletes nothing. |
| `AVX2.props` | Property sheet that enables `/arch:AVX2` and defines `NP3_AVX2_BUILD`. No project imports it; the `Release_AVX2` configurations set the option themselves. |

## Checks

| Script | Purpose and usage |
|---|---|
| `Test-Docs.ps1` | Validates the agent trail: index completeness, links, anchors, page size, declared evidence and the adapter copies of `AGENTS.md`. `pwsh -NoProfile -File Build\scripts\Test-Docs.ps1 [-DocsDir <folder>] [-MaxPageBytes 8192]`. Warnings ("possibly stale", page size) do not fail. Runs in CI (`.github/workflows/docs.yml`). Test: `tests\Test-Docs.Tests.ps1` (creates and removes Git fixture repositories). |
| `Test-CppIdioms.ps1` | Runs clang-tidy with `src\.clang-tidy` and `minipath\.clang-tidy` on the first-party `.cpp` files: `pwsh -NoProfile -File Build\scripts\Test-CppIdioms.ps1 [-Fix] [-Path <file>]`. Needs the Visual Studio component "C++ Clang tools". `-Fix` applies the fixes, which need review. Details and traps: [Tests, CI and static analysis](../../agent-trail/build-and-test/tests-ci-and-analysis.md). Test: `tests\Test-CppIdioms.Tests.ps1`. |
| `Test-SettingsDrift.ps1` | Checks that `LoadSettings()` and `_SaveSettings()` in `src\Config\Config.cpp` cover the same `[Settings]` keys: `pwsh -NoProfile -File Build\scripts\Test-SettingsDrift.ps1`. Run it after adding or changing a key ([Configuration and INI](../../agent-trail/domain/configuration-and-ini.md)). |
| `Test-Imports.ps1` | Checks the DLL imports of `Notepad3.exe`, `minipath.exe` and `np3encrypt.exe`: no C/C++ runtime DLL, no delay-loaded DLL other than `uxtheme.dll`, and only the direct imports on the binary's allowlist in the script. `pwsh -NoProfile -File Build\scripts\Test-Imports.ps1 [<binary or pattern> ...]`; the default is every `Bin\Release_*` folder. Pass several binaries as positional arguments: under `-File`, `-Path` takes one value. Run it after a linked build. Test: `tests\Test-Imports.Tests.ps1` (compiles fixture programs with `cl`). |
| `check_scicall.py` | Compares `scintilla\include\Scintilla.iface` with the wrappers in `src\SciCall.h` and exits 1 on a stale or mismatched wrapper: `python -I Build\scripts\check_scicall.py [--verbose] [--category <name>] [--show-wrapped] [--generate]`. `--generate` prints declarations for unwrapped messages. Step 3 of `scintilla\scripts\RegenerateFromIface.cmd`; see [Scintilla API usage](../../agent-trail/architecture/scintilla-api-usage.md). |

## Maintenance

These scripts edit tracked files. Run them with `-WhatIf` first and review the diff.

| Script | Purpose and usage |
|---|---|
| `rc_to_utf8.ps1` | Removes a UTF-8 BOM from every `.rc` file under `language\` (the files must be UTF-8 without BOM, see [Localization](../../agent-trail/domain/localization.md)). No `-WhatIf`. Wrapper: `Build\rc_to_utf8.cmd`. |
| `FixARM64CETCompat.ps1` | Sets `<CETCompat>` to `false` in the ARM64 configurations of every `.vcxproj`; CET exists only on x86 and x64. `FixARM64CETCompat.ps1 [-RootPath <repo>] [-WhatIf]`. |
| `FixARM64CrossCompile.ps1` | Makes the post-build steps of the language projects (`language\`, `minipath\language\`) call the x64 `muirct.exe`, which runs on an x64 build host for every target. `[-RootPath <repo>] [-WhatIf]`. |
| `FixARM64OutDir.ps1` | Adds the missing `OutDir`/`IntDir` to the `Release\|ARM64` configurations of every `.vcxproj`. `[-RootPath <repo>] [-WhatIf]`. |

The three `FixARM64*` scripts repair project files after Visual Studio's Configuration Manager creates ARM64 configurations; nothing calls them.
