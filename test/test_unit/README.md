# Catch2 unit tests

C++ unit tests of first-party modules on [Catch2](../external/catch2/README.md).
They replace the runners of [`test_harness`](../test_harness/README.md) and
[`test_regression`](../test_regression/README.md) one by one. CI does not run them.

Each folder with a `suite.psd1` is a suite and builds one executable: the product
sources the suite lists, each with optional compiler options and a forced include
(the seam that redirects system calls to fakes), and every `.cpp` file in the
folder, linked to Catch2's own `main`. Suites whose fakes differ cannot share an
executable. `Configurations` lists the builds, `Release` by default.

```powershell
# All suites on one architecture.
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x86
# Selected suites, with Catch2 arguments such as a tag or test name filter.
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Suites helpers -TestArguments '[selection]'
# Both architectures in parallel; -Sanitize builds with AddressSanitizer.
pwsh -NoProfile -File test\RunTests.ps1 -Suite unit -Sanitize
```

Every run builds in its own directory under the ignored `test\test_tmp` and removes
it afterwards. The compiled Catch2 object is kept in `test\test_tmp\catch2`, per
architecture, configuration and sanitizer flags.

Catch2 runs test cases in random order: a test case sets every fake it relies on
(`ResetFakes()` in a suite's fakes).
