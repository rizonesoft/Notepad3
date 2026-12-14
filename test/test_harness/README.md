# Local module tests

These tests characterize first-party modules for the C++ migration and other
refactoring; product-behavior regressions live in
[`test\test_regression`](../test_regression/README.md). CI does not run either.
They require Windows, PowerShell and Visual C++ build tools.
Generated harness build files use unique directories under the ignored
`test\test_tmp` directory and are removed after each run.

From the repository root, run all tests sequentially (requires approval to use
the shared desktop: the Dlapi test creates hidden Win32 windows):

```powershell
pwsh -NoProfile -File test\test_harness\RunModuleTests.ps1
```

The runner stops at the first failure and runs each test on x86 and x64.
Individual runners can also be invoked separately; see
[focused native tests](../../agent-trail/build-and-test/focused-native-tests.md)
for their commands and safety boundaries, and
[native test coverage](../../agent-trail/build-and-test/native-test-coverage.md)
for their coverage. When adding a local runner,
add it to `RunModuleTests.ps1` explicitly.
