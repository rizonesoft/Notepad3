# Local regression tests

These tests pin product behavior: encoding detection, the UCHARDET and
TinyExpr++ integrations, INI parsing and locking, the resampler, lexer style
layout, and directory, dialog-sorting and tooltip regressions. Module
characterization tests for refactoring live in
[`test\test_harness`](../test_harness/README.md). CI does not run either.
They require Windows, PowerShell and Visual C++ build tools.
Generated harness build files use unique directories under the ignored
`test\test_tmp` directory and are removed after each run.

From the repository root, run all tests sequentially (requires approval to use
the shared desktop: the lexer-sorting and zoom-tooltip tests create hidden
Win32 windows):

```powershell
pwsh -NoProfile -File test\test_regression\RunRegressionTests.ps1
```

The runner stops at the first failure. It runs the architecture-aware tests on
x86 and x64 and the directory, lexer-sorting and zoom-tooltip regressions on
x64. For individual commands and safety boundaries see
[focused native tests](../../agent-trail/build-and-test/focused-native-tests.md),
and for coverage [native test coverage](../../agent-trail/build-and-test/native-test-coverage.md).
When adding a regression runner, add it to `RunRegressionTests.ps1` explicitly.
