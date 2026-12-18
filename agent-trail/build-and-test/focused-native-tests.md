# Focused Native Tests

When to read: Selecting and running native regression runners

Run commands from the repository root; discover Visual C++ build tools as described in [Windows build and test](windows-build-and-test.md). Stop on missing prerequisites. Do not clean existing user outputs or run GUI tests on a shared desktop without approval.

```powershell
$tests = 'test\test_harness'
$regression = 'test\test_regression'
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x64 -Configuration Debug -Suites encodingdetection,styles
pwsh -NoProfile -File "$regression\TestCreateDirectory.ps1"
pwsh -NoProfile -File "$regression\TestZoomTooltipPosition.ps1"
pwsh -NoProfile -File "$tests\TestWebTemplates.ps1"
# Run selected runners or suites in parallel; see test\README.md for the options.
pwsh -NoProfile -File test\RunTests.ps1 -Tests TestDialogs,TestNotepad3 -Architecture x86,x64
# Before a string or buffer change is done, rerun its runners with AddressSanitizer: it catches reads past a terminator that a plain build passes.
pwsh -NoProfile -File test\RunTests.ps1 -Tests TestDialogs,TestNotepad3 -Architecture x86,x64 -Sanitize
# Run all tests of a folder sequentially, or choose an individual runner and architecture.
pwsh -NoProfile -File "$tests\RunModuleTests.ps1"
pwsh -NoProfile -File "$regression\RunRegressionTests.ps1"
# Catch2 suites through CMake and ctest: all, or selected suite tags; see test\test_unit\README.md.
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x64 -Configuration Debug -Suites helpers
pwsh -NoProfile -File Build\scripts\Test-Docs.ps1
```

For a bounded change, skip the aggregate runners: search `test\test_harness`, `test\test_regression` and `test\test_unit` for the changed signatures, headers and source text, and run the matching runners in one `test\RunTests.ps1 -Tests … -Architecture x86,x64` call, not one after another. Search for the old text too: a runner throws when a `$source.Contains('…')` marker or an extraction anchor no longer matches, so update it with the source. Keep `(` out of a marker written inside a double-quoted string: `"… $([int]$source.Contains('Name('))"` is a PowerShell ParserError, while the same marker without the bracket parses. Harnesses that compile a whole production file fail to link when that file calls a further PathLib function: add its stub or redirect to `test\test_regression\TestCreateDirectory.cpp`. `notepad3_tests` links the real `src\PathLib.cpp` once, so a suite that replaces a function of another linked product file redirects the call in its forced include (`test\test_unit\helpers\HelpersFaults.h`, `test\test_unit\muilanguage\MuiLanguageFaults.h`); a second definition fails with LNK2005. When a linked product file defines functions other suites fake, its forced include renames its own definitions instead, so its internal calls run the real code, observed at a Win32 call ([`DialogsFaults.h`](../../test/test_unit/dialogs/DialogsFaults.h) renames `InfoBoxLastError` and captures its text at `DialogBoxIndirectParamW`). GDI object counts miss every image list after a button's first, so image-list ownership is checked by counting `ImageList_Create` and `ImageList_Destroy` ([`DialogsFaults.h`](../../test/test_unit/dialogs/DialogsFaults.h)). A redirected function must not be called from an inline function of a header the file includes, or the inline's copies differ between translation units; the dialog helpers `IsButtonChecked`, `IsDialogControlEnabled` and `DialogEnableControl` and `AllocMem` are such inlines. Fail `AllocMem` by giving `Globals.hndlProcessHeap` an exhausted fixed-size heap (`ExhaustedHeap` in [`FindReplaceFakes.cpp`](../../test/test_unit/findreplace/FindReplaceFakes.cpp)), which does not work under `-Sanitize` (below). A suite that runs `Config.cpp`'s INI lookup keeps its file queries and creation off the real disk, or the `%APPDATA%\Rizonesoft\Notepad3` lookup finds the developer's own `Notepad3.ini` and redirect tests create files on real drives: [`ConfigFaults.h`](../../test/test_unit/config/ConfigFaults.h) confines them to a temporary directory. A fake that a macro substitutes for a compiler intrinsic the STL redeclares, such as `__fastfail`, needs `extern "C"`. If the fake throws, compile the file that defines it with `/EHs`: `/EHsc` assumes `extern "C"` functions do not throw (C4297, an error under `/WX`).

No first-party code catches `std::bad_alloc` or `std::length_error` (fatal out-of-memory policy): an injected one (`failNewAt`, or a fake that throws) makes the runner exit with 0xC0000409 without printing a failure line. Use `operator new` overrides only to count allocations or to assert that code allocates nothing; test allocation failures through fakes that make the heap helpers (`AllocMem`) return `NULL`. To locate such a crash, rebuild the test with `/Zi` and `/link /DEBUG`, then run `cdb -g -c "kp; q"`. A test of `FatalTerminateHandler` that throws through a `noexcept` function keeps that function out of line: where an optimized build sees the throw inside the `noexcept` frame, it calls `std::terminate` with no current exception, and the handler reports an internal error instead of out of memory (`CallNoexcept` in [`TestFatal.cpp`](../../test/test_unit/helpers/TestFatal.cpp)).

Under `-Sanitize`, AddressSanitizer serves `HeapAlloc` itself, also for a `HeapCreate` heap, so `HeapWalk` sees no block: a test that counts live heap blocks must not expect them in that build (`walkedBlock` in [`TestWin32Buffer.cpp`](../../test/test_unit/helpers/TestWin32Buffer.cpp)).

Each local runner builds in its own GUID directory under ignored `test\test_tmp` and removes its generated files afterwards, except `RunUnitTests.ps1`, which keeps a CMake build directory per preset under `test\test_tmp\unit`; `test\RunTests.ps1` runs runners concurrently on that basis, so a new runner must not share build or output paths. The lexer-sorting, zoom call-tip and Dlapi runners create hidden Win32 windows; obtain approval before running any of them or an aggregate runner on a shared desktop. `test\RunTests.ps1` skips the first two and runs Dlapi with `-Windowless` unless `-IncludeWindowTests` is passed. CI runs none of the `test\test_harness`, `test\test_regression` or `test\test_unit` runners.

Extraction runners locate functions and source files by text: renaming either, changing an extracted function's return type, or moving it to another file requires updating the runner. Extracted code compiles against the runner's support header, not the source file's includes, so a standard header that extracted code starts using must be added there too; otherwise the error names a missing member, not the header (`TestFileWatcher.ps1` with `TestFileWatcherSupport.h`). Some runners cut one function into segments at marker comments and compile each alone: a local declared in one segment and used in another breaks only the harness build, so check the markers when restructuring such a function (`DialogGrepWin` in `TestDialogs.ps1`, the `GrepWinPrepare.inc` and `GrepWinIni.inc` segments).

Per-runner coverage and its limits: [Native test coverage](native-test-coverage.md).
