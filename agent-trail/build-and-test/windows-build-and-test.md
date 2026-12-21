# Windows Build and Test

When to read: Build, MSBuild, platforms, Python scripting

Run commands from the repository root. Discover installed tools before assuming they are on PATH.

## Focused feedback

See [Focused native tests](focused-native-tests.md) for runner commands and safety boundaries, [Native test coverage](native-test-coverage.md) for coverage, and [Tests, CI and static analysis](tests-ci-and-analysis.md) for the GUI tests, CI and analysis tools.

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
- [Notepad3](../../src/Notepad3.vcxproj#L261) and [MiniPath](../../minipath/minipath.vcxproj#L207) explicitly use `/EHs` in their project configurations (`SyncCThrow`); this supports standard C++ unwinding without assuming `extern "C"` functions cannot throw.
- Keep `/Zc:__cplusplus` in [Notepad3's options](../../src/Notepad3.vcxproj#L260): without it MSVC reports `__cplusplus` as `199711L`, and TinyExpr++ compiles its rotate operators only under `__cplusplus >= 202002L` ([gate](../../src/tinyexprcpp/tinyexpr.cpp#L2584)). `test\test_unit\CMakeLists.txt` sets the switch itself, so the `tinyexpr` suite does not detect its removal from the project.
- Language-project post-build steps delete and regenerate MUI outputs relative to `TargetDir`; verify those destinations before redirecting or running a build against shared outputs ([example](../../language/np3_en_us/np3_en_us.vcxproj#L418-L421)).
- `Build\Build_x64.cmd [Release|Debug]` invokes the full solution for one platform; variants are `_Win32`, `_ARM64`, and `_x64_AVX2`. Default is Release; x64_AVX2 maps to platform x64 and configuration `Release_AVX2` in `Build\scripts\Build.ps1` and is Release only: the solution has no `Debug_AVX2`. Outputs go to `Bin\$(Configuration)_$(PlatformShortName)_$(PlatformToolset)` ([OutDir](../../src/Notepad3.vcxproj#L180-L182)), so the AVX2 build lands in `Bin\Release_AVX2_x64_v145`, not `Release_x64_AVX2_v145`, and Win32 in `Release_x86_v145`. The projects choose `PlatformToolset` by `VisualStudioVersion` ([17.0 gives `v143`, 18.0 gives `v145`](../../src/Notepad3.vcxproj#L53-L57)), so a Visual Studio 2022 build lands in `*_v143` folders.
- To check what a linked build produced, use `dumpbin /headers` (machine `14C`, `8664` or `AA64`; `CET compatible` except on ARM64), `dumpbin /loadconfig` (`0800 Dependent Load Flag`) and `dumpbin /dependents` (no CRT DLL and no delayed DLL; `Build\scripts\Test-Imports.ps1` checks the import lists). AVX2 and plain x64 have the same machine type; only the compiler command line shows `/arch:AVX2`.
- For missing packages or a first build, use a current NuGet CLI: `nuget restore Notepad3.sln`. CI provisions it with `NuGet/setup-nuget`. The bundled `.nuget\NuGet.exe` is legacy (2.7); its restore compatibility has not been verified.
- `pwsh -NoProfile -File Version.ps1` regenerates `src\VersionEx.h` and `res\Notepad3.exe.conf.manifest` and updates version bookkeeping in `Versions\`. It changes local build state; do not run it solely for a documentation check.

Equivalent Release/x64 solution invocation after discovering MSBuild above:

```powershell
& $msbuild Notepad3.sln /m /p:Configuration=Release /p:Platform=x64 /nologo /v:minimal
if ($LASTEXITCODE -ne 0) { throw "Build failed: $LASTEXITCODE" }
```

Use the default solution target for integration, as CI does. If a narrower target fails, record its exact command and project context rather than assuming it is universally unsupported. Exit status is required; a fresh `Bin\Release_x64_v145\Notepad3.exe` timestamp alone does not establish a successful build.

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

- Both ARM64 and x64 define `_WIN64`; use `_M_ARM64` or `NP3_BUILD_ARM64` in `TypeDefs.h` to distinguish them.
- ARM64 build settings include `CETCompat=false` (CET is x86/x64 only), `TargetMachine=MachineARM64`, and `_WIN64`. Related scripts: `Build\scripts\FixARM64{CETCompat,CrossCompile,OutDir}.ps1`.
- An ARM64 build needs the Visual Studio component "MSVC v145 ARM64/ARM64EC build tools" (`MSBuild\Microsoft\VC\v180\Platforms\ARM64\PlatformToolsets\v145` and `bin\Hostx64\arm64`); without it every project stops with `MSB8020: The build tools for v145 ... cannot be found`, and CI's ARM64 leg is the only ARM64 check.
