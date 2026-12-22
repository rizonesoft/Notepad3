# Focused Native Tests

When to read: Selecting and running native tests

Run commands from the repository root; discover Visual C++ build tools as described in [Windows build and test](windows-build-and-test.md). Stop on missing prerequisites. Do not clean existing user outputs or run GUI tests on a shared desktop without approval.

```powershell
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x64 -Configuration Debug -Suites encodingdetection,styles
# Run selected runners or suites in parallel; see test\README.md for the options.
pwsh -NoProfile -File test\RunTests.ps1 -Tests RunUnitTests -Architecture x86,x64
# Before a string or buffer change is done, rerun its runners with AddressSanitizer: it catches reads past a terminator that a plain build passes.
pwsh -NoProfile -File test\RunTests.ps1 -Tests RunUnitTests -Architecture x86,x64 -Sanitize
# Catch2 suites through CMake and ctest: all, or selected suite tags; see test\test_unit\README.md.
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x64 -Configuration Debug -Suites helpers
pwsh -NoProfile -File Build\scripts\Test-Docs.ps1
```

For a bounded change, search `test\test_unit` for the changed signatures, headers and source text, and run the matching suites with `-Suites`. `notepad3_tests` links the real `src\PathLib.cpp` once, so a suite that replaces a function of another linked product file redirects the call in its forced include (`test\test_unit\helpers\HelpersFaults.h`, `test\test_unit\muilanguage\MuiLanguageFaults.h`); a second definition fails with LNK2005. When a linked product file defines functions other suites fake, its forced include renames its own definitions instead, so its internal calls run the real code, observed at a Win32 call ([`DialogsFaults.h`](../../test/test_unit/dialogs/DialogsFaults.h) renames `InfoBoxLastError` and captures its text at `DialogBoxIndirectParamW`). A forced include that redirects a call inside an inline function of a product header renames that inline function too: otherwise the translation units define different bodies under one name, and the linker may keep the copy without the redirect (`SimpleBeep` in `DialogsFaults.h`). GDI object counts miss every image list after a button's first, so image-list ownership is checked by counting `ImageList_Create` and `ImageList_Destroy` ([`DialogsFaults.h`](../../test/test_unit/dialogs/DialogsFaults.h)). A redirected function must not be called from an inline function of a header the file includes, or the inline's copies differ between translation units; the dialog helpers `IsButtonChecked`, `IsDialogControlEnabled` and `DialogEnableControl` and `AllocMem` are such inlines. Fail `AllocMem` by giving `Globals.hndlProcessHeap` an exhausted fixed-size heap (`ExhaustedHeap` in [`FindReplaceFakes.cpp`](../../test/test_unit/findreplace/FindReplaceFakes.cpp)), which does not work under `-Sanitize` (below). A suite that runs `Config.cpp`'s INI lookup keeps its file queries and creation off the real disk, or the `%APPDATA%\Rizonesoft\Notepad3` lookup finds the developer's own `Notepad3.ini` and redirect tests create files on real drives: [`ConfigFaults.h`](../../test/test_unit/config/ConfigFaults.h) confines them to a temporary directory. A fake that a macro substitutes for a compiler intrinsic the STL redeclares, such as `__fastfail`, needs `extern "C"`. If the fake throws, compile the file that defines it with `/EHs`: `/EHsc` assumes `extern "C"` functions do not throw (C4297, an error under `/WX`).

No first-party code catches `std::bad_alloc` or `std::length_error` (fatal out-of-memory policy): an injected one (`failNewAt`, or a fake that throws) makes the runner exit with 0xC0000409 without printing a failure line. Use `operator new` overrides only to count allocations or to assert that code allocates nothing; test allocation failures through fakes that make the heap helpers (`AllocMem`) return `NULL`. To locate such a crash, rebuild the test with `/Zi` and `/link /DEBUG`, then run `cdb -g -c "kp; q"`. A test of `FatalTerminateHandler` that throws through a `noexcept` function keeps that function out of line: where an optimized build sees the throw inside the `noexcept` frame, it calls `std::terminate` with no current exception, and the handler reports an internal error instead of out of memory (`CallNoexcept` in [`TestFatal.cpp`](../../test/test_unit/helpers/TestFatal.cpp)).

Under `-Sanitize`, AddressSanitizer serves `HeapAlloc` itself, also for a `HeapCreate` heap, so `HeapWalk` sees no block: a test that counts live heap blocks must not expect them in that build (`walkedBlock` in [`TestWin32Buffer.cpp`](../../test/test_unit/helpers/TestWin32Buffer.cpp)).

`RunUnitTests.ps1` keeps a CMake build directory per preset under ignored `test\test_tmp\unit`; `test\RunTests.ps1` runs it for each architecture concurrently on that basis. CI runs the `test\test_unit` suites in Release x64.

After a full run, a fix that touches only test code needs no second full run: ctest runs each test case in a process of its own. Rerun the suites of the failed cases with `-Suites`, on every configuration that failed; after a change to a fake or fixture that other cases use, rerun those cases too.

Per-suite coverage and its limits: [Native test coverage](native-test-coverage.md).
