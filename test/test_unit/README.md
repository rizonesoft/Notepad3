# Catch2 unit tests

C++ unit tests of first-party modules on [Catch2](../external/catch2/README.md).
CI runs them as Release x64 in the x64 build job (`.github/workflows/build.yml`).

`CMakeLists.txt` builds five executables: `notepad3_tests` with the Notepad3 suites;
`encoding_detection_tests`, which links the real encoding table that the `encoding`
suite fakes; `pathlib_tests`, whose `PathLib.cpp` calls Win32 and shell fakes and
keeps its caches out of the other suites, with the `config` suite that runs `Config.cpp` on it; `minipath_tests`, because MiniPath
defines functions of the same names as Notepad3; and `notepad3_app_tests` (suite `notepad3`), which links `Notepad3.cpp`
with the real product sources it calls and declares the file-local names it tests in `src\Notepad3Internal.h`.
A suite is a folder; its test cases carry the folder name as their first
tag (`[helpers][selection]`), and only a child process a test starts is hidden (`[.]`).
Product sources build in object libraries, one per forced include (the seam that
redirects a product file's calls to fakes). What several suites fake is in `fakes`:
the product globals, and `Scintilla_DirectFunction` and `InfoBoxLastError`, which
call the handler a suite installs, and in `notepad3_tests` the allocation functions,
which fail on request and count live `nothrow` allocations. `notepad3_tests` links the product's
dialog templates (`language\np3_en_us\dialogs_en_us.rc`): a dialog test opens the real dialog, which
its suite's forced include keeps hidden by redirecting `ShowWindow`. `notepad3_app_tests` links the product's
menus (`language\np3_en_us\menu_en_us.rc`) and main accelerator table (`src\Accelerators.rc`). Before each test case
a listener clears these handlers and sets the C locale; a test case sets every other fake it relies on, and
restores a product global that other test cases read, such as `Settings.MuteMessageBeep`.
A Scintilla handler that answers 0 can hang product loops or cut real paths short: answer
`SCI_MARKERNEXT` with -1 (`EditGetBookmarkList` loops on 0) and `SCI_POSITIONAFTER` with a
position past the text (`Sci_GetDocEndPosition` uses it; on 0 `FileSave` treats an untitled
document as empty), as `notepad3\TestFileCommands.cpp` does; a test that runs `MsgInitMenu`
answers `SCI_GETLEXER` with `SCLEX_NULL` (0 is `SCLEX_CONTAINER`, which asserts), as
`notepad3\TestWebTemplates.cpp` does.
`SciCall_PostMsg` and `SciCall_SendMsg` go to `g_hwndEditWindow`, not to the handler: a test
that checks what the product posts sets it to a message-only window and reads it back with
`PeekMessage`, as `notepad3\TestEditNotifications.cpp` does.
A test case with sections that starts an INI check delivers its result (`RunWorker`, then `Deliver(Receive())` in
`notepad3\TestEditMenu.cpp`): otherwise `s_iniAccessWorker` stays set, and the next sections start no check.
A fake that replaces a product function copies its parameters' top-level `const` from the
product header: MSVC mangles it, and the link fails (LNK2019).
In `notepad3_app_tests` only `Notepad3.cpp`'s calls reach the fakes; the other product files call
the real functions, so `IniFile.cpp` reading a missing INI opens its real error dialog, which
crashes without a template: a test reads an INI only once it exists.
`pathlib_tests` resets its fake modes and PathLib's caches in `testCasePartialStarting`:
Catch2 runs a test case's body once per leaf section, and `testCaseStarting` only once
per test case. A `GENERATE` after a test case's first `SECTION` fails the Debug run with "vector
subscript out of range": put generators first, and generate an index or flag, not a handle a
fixture creates, since generated values persist across the runs of a test case. A test file that includes `<windows.h>` before `catch_amalgamated.hpp`
needs `NOMINMAX`, or the `min`/`max` macros break Catch2 (C2589).

`CMakePresets.json` has a preset per architecture and configuration, also with
AddressSanitizer (`x64-asan-debug`); the build directories are under the ignored
`test\test_tmp\unit`. CMake and Ninja come with Visual Studio: configure from a
Developer Command Prompt of the preset's architecture, or open the folder in
Visual Studio. ctest runs each test case in a process of its own, in the build
directory, and `RunUnitTests.ps1` runs one per processor in parallel: a test that
writes files names them per process, and a directory it requires to be new gets a GUID name (`dialogs\TestToolLaunch.cpp`): a
crashed run leaves its files, and process IDs are reused. Every executable links `NoErrorDialogs.cpp`: a failed assert, `abort()` or
crash reports to stderr and ends the process instead of opening a dialog that blocks ctest. It does not cover
`FatalTerminateHandler`: a product function that installs it, such as the file watcher's observer, turns a failed
`REQUIRE` in a test's callback into a message box; catch the failure in the callback, rethrow it after the product
returns and restore the terminate handler (`Observe` in `notepad3\TestFileWatcher.cpp`). State that leaks between suites shows only within one process, so after
adding a suite or a fake, also run each executable whole with several `--rng-seed`
values.

```powershell
# Debug and Release on one architecture; -Suites takes suite tags.
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x86 -Configuration Debug -Suites helpers
# Both architectures in parallel; -Sanitize uses the asan presets.
pwsh -NoProfile -File test\RunTests.ps1 -Suite unit -Sanitize
```

In a Developer Command Prompt, after a build, a suite or any Catch2 test spec runs
in one process, in random order:

```bat
test\test_tmp\unit\x64-debug\notepad3_tests.exe "[helpers]"
test\test_tmp\unit\x64-debug\notepad3_tests.exe "[selection]" --rng-seed 1
test\test_tmp\unit\x64-debug\notepad3_tests.exe --list-tags
```

A comma separates test specs, so a test name that contains one is passed with `\,`.

An executable of an asan preset loads the AddressSanitizer runtime
(`clang_rt.asan_dynamic-*.dll`, in the folder of the toolset that built the preset,
`CMAKE_LINKER` in its `CMakeCache.txt`) from `PATH`, which the Developer Command
Prompt sets; without it, the executable exits with code 53 and prints nothing, and
another installed toolset's copy fails with 0xC0000139.
