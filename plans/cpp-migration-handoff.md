# C++ migration handoff

The only plan is [cpp-migration.md](cpp-migration.md): scope, rules, stage 9's completion gates (the user's linked builds and GUI tests) and the [open points](cpp-migration.md#open-points). Finished work, including the records of the continuation plan, the MiniPath plan and the stage 8 assessment, is in [cpp-migration-done.md](cpp-migration-done.md); the GUI checks are in [gui-tests-pending.md](gui-tests-pending.md). Read `AGENTS.md` and the relevant agent-trail guidance before continuing. This handoff is a snapshot, not permission to bypass decision gates; it is written so that a fresh session can continue from it alone.

Snapshot: `cpp_dev_master`, 2026-12-17 end of day, HEAD `7422bb8bb`, worktree clean. All migration work is complete in code: stages 6 to 8, the continuation plan's steps 1 to 6 and the [final step](cpp-migration-done.md#final-step-overall-code-review-simplification-and-cross-cutting-audit) (layers 1 to 9 and the survey follow-ups); the batches are in the [done list](cpp-migration-done.md#string-migration-progress). The last full harness sweep passed on x86 and x64, plain and with `-Sanitize` (46 passed, 2 skipped). The remaining open points are in [TODO.md](TODO.md) ("Found during the C++ migration"). What remains is the [close-out](#close-out), whose automated part is done.

Last session (2026-12-17, 34 commits since `51a231c05`):

- **Compound GUI suites:** related AutoHotkey fixtures share one Notepad3 instance as cases of `suite-editing`, `suite-find`, `suite-load`, `suite-dialogs` and `suite-file-watch` (`RunSuite`, `Np3Reset`, `-Case`; `-Baseline` reruns only failed cases, `-BaselineAll` runs everything on the baseline). The rest stay standalone fixtures by decision (INI discovery, restarts, MRU, dark mode, crypto, admin tool). [test\test_gui\README.md](../test/test_gui/README.md) documents the model and its traps, including a 32-bit Notepad3 (`Np3Is32`, `Np3Result`).
- **Automated GUI results:** all five suites and the seven fixtures that had not run pass on Release x64 and x86 (`mru-long-path` also under Windows PowerShell 5.1); `_baseline_exe\baseline.md` lists every check only the baseline fails.
- **Product fixes from those runs** (done-list entries at the end of "String migration progress"): Find Previous starts at the selection start (`EditFindPrev`); Open at Caret, New Window, File New with a selection and hyperlinks use the column of a `:line:col` suffix, also with Reuse Window (the command line still splits no suffix, by decision); a silently kept file change is written only by an explicit Save, no prompt; an empty UTF-16 file with a BOM loads without a conversion error. All pass their GUI checks on both builds.
- **Build:** `src\Notepad3.vcxproj`'s `DeployThemes` target copies `Build\Themes` next to the exe of every platform and keeps existing themes.
- **Manual checklist:** [test\test_gui\manual-checklist.md](../test/test_gui/manual-checklist.md) is cut to 12 smoke items in three flows plus a targeted-checks table (T1–T22).

## Next session

Top rule: vendored third-party code is outside the migration; the [plan's scope](cpp-migration.md#goal-and-scope) lists it with its exceptions (`src\crypto\` is modernized, its C sources stay C; `EncodingDetection.cpp` and `np3tinyexpr.cpp/h` are first-party). Check every batch's file list against it.

1. Recheck `git status`, HEAD and both plans; preserve all tracked and untracked work. Another session may have uncommitted work in progress (it happened with item 18 in `src\Edit.cpp` and `src\Helpers.h`): read `git diff`, pick candidates that avoid those files, say so in the question, and tell the user which files to leave out when staging.
2. The user drives the work with "next in plan" / "what is next". Each time:
   1. Propose the next batch with `AskUserQuestion`: three or four candidates, the recommended one first, the shaping decision (for example a proposed behavior that needs approval) stated in the question. The user prefers larger multi-batches (several related plan items in one batch) over micro-batches.
   2. Implement the whole approved scope.
   3. Verify (see "Verification recipe"): affected runners in parallel with the Debug symbol check and the Release `ClCompile`, `Test-CppIdioms.ps1`, then the full sweep plain and with `-Sanitize`; a per-function disassembly comparison only for batches that claim unchanged code generation.
   4. Add the batch entry at the end of "String migration progress" in `cpp-migration-done.md` (directly before "## Completed conversion and integration stages", no blank line), not in the plan. Rewrite any plan statement the batch makes wrong (status row, item text, open point); remove finished open points.
   5. Check CRLF in every changed file and run `pwsh -NoProfile -File Build\scripts\Test-Docs.ps1` (its "possibly stale" warnings are baseline).
   6. End with a trail harvest of recommended items only (durable traps, no nitpicks): `Trail harvest: none — <why>` or one line per proposal. Write to the trail only after the user agrees ("do the trail").
   7. Give a commit message: a past-tense subject like the log's, a few bullets, and the line `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. The user stages and commits; use only read-only Git.
   8. List the GUI tests the batch needs, and add them as a new checkbox section to [gui-tests-pending.md](gui-tests-pending.md) (CRLF, one section per batch, named after the plan item); the user runs them.
3. Linked builds, manual GUI tests and launching Notepad3 or MiniPath are the user's. Do not run them without approval. When the user asks for an automated GUI run, start `RunGuiTests.ps1` in the background with absolute paths (the shell's working directory moves), check first that the exe is newer than the changed sources, and tell the user to leave keyboard and mouse alone. Dlapi runs only with `-Windowless`.
4. Text parameters follow the [NULL/empty rule](../agent-trail/architecture/codebase-and-conventions.md#coding-conventions): C++ text parameters are non-null (assert in Debug, convert NULL to `L""` once at the boundary). Never construct a `std::wstring`/`std::wstring_view` from a possibly-NULL pointer, and never report NULL or empty as out of memory. Linguistic `StrCmpW`/`lstrcmp` accept NULL; `wcscmp` and `StrStartsWithOrdinalI` crash on it.
5. Heap buffers follow the size-source rule (`agent-trail\architecture\buffers-and-boundaries.md`): a size from a constant, a Win32 limit, the selection or a line takes a `std` container (allocation failure is fatal through `FatalTerminateHandler`); a size from a file, the clipboard or the whole document stays on `AllocMem` with a checked `NULL`, held in `HeapMemPtr<T>` (`src\Helpers.h`) where it is freed on several exits. Moving a buffer from `AllocMem` to a container removes a checked failure path: that is a behavior change and needs approval.
6. Ask before material behavior changes; when recommending one, say why keeping the old behavior makes no sense. Record broader findings in [TODO.md](TODO.md).
7. A batch that touches many runners can split harness work across parallel agents, one per runner group with disjoint files. Give each the working rules (read-only Git, CRLF, its own scratch subfolder, no edits under `src` or to shared runner files, both architectures green before reporting), keep production and shared files yourself, then review each report and rerun the sweep.
8. Another session may edit the plans and the trail with the user's approval. Re-read a file before editing it. New open points go into [TODO.md](TODO.md)'s "Found during the C++ migration".
9. `[[nodiscard]]` rule (item 8, user-approved): attribute a failure-reporting function only when all its callers check the result; functions whose callers ignore it by design (commands that report their own failure, best-effort writes, queries that leave defaults) stay unattributed instead of collecting `(void)` casts. A `(void)` at a call carries its reason. `crypto.h` takes no attribute (vendored C sources include it). `SciCall.h` wrappers take none either, and unused wrappers stay because the list mirrors the Scintilla API (in the trail).
10. Rendering default: `Defaults.RenderingTechnology` stays a D2D mode (`SC_TECHNOLOGY_DIRECTWRITE` or `DIRECTWRITERETAIN`; ARM64 uses `DIRECTWRITERETAIN`). Never make GDI (0) or `DIRECTWRITEDC` (3) the default without approval.

## Next candidates

No migration work is left in code: the continuation plan's items, MiniPath's phases, the GUI-test failures, the [final step](cpp-migration-done.md#final-step-overall-code-review-simplification-and-cross-cutting-audit) and the survey follow-ups are done in code ([record](cpp-migration-done.md#continuation-plan-modernization-after-the-migration)). The Catch2 port of `test\test_harness` and `test\test_regression` is done and both folders are retired. The remaining open points are in [TODO.md](TODO.md). Next is the [close-out](#close-out).

`modernize-use-auto` on casts is applied below clang-tidy's `MinTypeNameLength` too (`ListView_*` macros included), but `src\.clang-tidy` does not enforce that. `readability-redundant-string-cstr` is cleared: a padded Win32 buffer is cut explicitly where it is filled (`resize(wcslen(x.c_str()))`, `assign(data, length)` or `substr(0, find(L'\0'))`), not by a `c_str()` the linter calls redundant. The remaining Visual Assist findings in `workspace\_inbox` are accepted nits: `misc-include-cleaner` on headers that later headers or SDK umbrella headers need.

## Close-out

Stage 9's gates are listed in the [migration plan](cpp-migration.md) (step 9, "Run completion gates and review"); the user runs them, and each result decides the next step.

1. **Linked builds (the user's):** done on 2026-12-18 for every configuration, Debug ARM64 included; the output checks are in the [done list](cpp-migration-done.md#string-migration-progress) (last entry). Open: comparing the import lists with the previous release.
2. **Automated GUI suite:** done for the suites and the formerly pending fixtures on Release x64 and x86 (2026-12-17). A full `test\test_gui\RunGuiTests.ps1 -Tests '*' -Baseline` over every fixture has not been run since the suites exist; after any further product change, rerun the affected suite or fixture (with `-BaselineAll` when checks are new or changed, see the README).
3. **Manual checks (the user's):** the smoke flows A, B and the optional C of [manual-checklist.md](../test/test_gui/manual-checklist.md) first; then [gui-tests-pending.md](gui-tests-pending.md): 60 sections with 201 open checkboxes and 52 numbered checks (2026-12-17). Many items there are automated and marked "passes on Release x64 and x86"; what keeps them open is a "by hand" part, which the smoke flows or a targeted row cover. MiniPath's sections (item 15) are part of that list, the phase 6 long-folder checks and the M6 language switch first; MiniPath's manual remainders are in its own [checklist](../minipath/test/test_gui/manual-checklist.md). Report failures by section title; a section whose checks all pass is removed.
4. **Fixes (Claude, per the user's decision):** each failure becomes a batch: fix the product, fix the fixture, or accept; fixes of baseline bugs get a line in `baseline.md`.
5. **Closing the plans (Claude, after the user's confirmation):** mark stage 9 done in the plan, the done list and this handoff, and move the remaining manual checks that the user accepts as unrun into the plan's record.

## Open GUI tests (the user's)

The checklist of the last batches (items 17, 7, 6, 3, 1, 8 and 9 for PathLib, 2) is [gui-tests-pending.md](gui-tests-pending.md); the user ticks it. Item 2's status in the continuation record stays "GUI check open" until the user confirms its section. Older, unconfirmed: the recovery copy's terminate path; find/replace history, the recent-files dialog, MiniPath history and Copy/Move list (MRU as `std::wstring`); the converted `src\Edit.cpp` text commands (URL encode/decode, char/hex, tabs/spaces, align, pad, merge duplicates, wrap, join, find-dialog excerpt) and the item 18 functions (load/save in UTF-32 and 8-bit, encoding conversion, Base64, replace, clipboard append, TinyExpr); Copy as RTF; the autocomplete list order; stage 9's GUI smoke list.

## Stage 8 record

TimSort, uthash and the C-style COM calls are done, and the runners have an ASan switch.

- **Stage 8 assessment batches** ([assessment](cpp-migration-done.md#stage-8-assessment-raii-and-the-pathlib-review)), done; no PathLib open point remains. The `NormalizedPath` type is not worth building on `std::filesystem::path`.
- **Fatal out-of-memory plan** (spec and record in the [done list](cpp-migration-done.md)): done in all domains. The remaining catches are `FatalExceptionMessage`'s classification, the COM `ExceptionToHResult` blocks and `np3tinyexpr.cpp`'s catch-alls, which pass `std::bad_alloc` to `std::terminate`.
- **Recovery copy:** done in code; the manual GUI test of the terminate path is open, and no command in Notepad3 provokes a fatal error.
- **C idioms:** done for Notepad3 and MiniPath. `src\.clang-tidy` and `minipath\.clang-tidy` enforce named casts, `auto`, `nullptr`, `using`, `starts_with`/`ends_with` and the ranges algorithms (`modernize-use-ranges`, `readability-use-anyofallof`); `Test-CppIdioms.ps1` also runs a second pass with `--system-headers` for `bugprone-undefined-memory-manipulation` and `bugprone-suspicious-memory-comparison` (`ZeroMemory`/`CopyMemory` are SDK macros), and its `-Path` checks fixture files; `Build\scripts\tests\Test-CppIdioms.Tests.ps1` tests it. `SciCall.h`'s `DeclareSciCallV0(Null, NULL)` must stay, because the macro token-pastes it into `SCI_NULL`.

`/EHs` stays; the plan's triage records that decision.

## Verification recipe

Scripts are in the ignored `workspace\cpp-migration\` (recreate them from these descriptions if missing); run `.ps1` scripts from the PowerShell tool:

- `np3symcheck.ps1 [-Project <vcxproj>] [-Name <dir>]`: Debug Win32/x64 `ClCompile` into `workspace\cpp-migration\build\<dir>` (default `np3sym`; pass `-Project minipath\minipath.vcxproj -Name mpsym` for MiniPath, whose `Dialogs.obj`, `Dlapi.obj` and `Helpers.obj` would otherwise overwrite Notepad3's and fake unresolved symbols), then `symcheck.ps1` compares `dumpbin /symbols` of all objects and prints `DUPLICATE` non-COMDAT definitions and unresolved C++ names not from the runtime. A pass is two `exit=0` lines with only the STL's `__ExceptionPtr*` functions from `Helpers.obj` listed.
- `mpcompile.ps1 [-Project <vcxproj>] [-Platforms Win32,x64]`: isolated Release `ClCompile`. The script always exits 0: grep its output for `exit=|error C|warning C`.
- `eol.py <files>`: counts CRLF and bare LF per file (`python workspace/cpp-migration/eol.py $(git diff --name-only) < /dev/null`).
- `disasm_fn.ps1 <files>`: Release `/GL-` disassembly of HEAD and the working tree per function, ignoring offsets (files without `.cpp`, e.g. `Config\Config Notepad3`; it copies `src` into `build\fn` while it runs, so `Test-Docs.ps1` reports copied `AGENTS.md` files until it finishes). To explain a difference: `python workspace\cpp-migration\disasm_fndiff.py <name> <x64|x86> <function-substring>` prints the instruction diff (`<name>` as in the log, e.g. `Config_Config`), `disasm_mnem.py` the same arguments counts instruction kinds, `disasm_sizes.py` lists instruction-count deltas of all changed functions. Known benign differences: `std::min`/`max`/`clamp` return a reference, so MSVC may store literal bounds to the stack (or bind them to `inline constexpr` storage) and select an address; `constexpr` functions replacing macros change register allocation and block order. Prove value equality separately (a Python model of old and new expressions). `casts\` and `vafix_apply.py` hold the clang-tidy export/apply tooling of the cast and Visual Assist batches (`casts_tidy.py <outdir> <x64|x86|x64d|x86d> <header-regex> <files>` exports any check set given in `CASTS_CHECKS`; `vafix_apply.py [--write] [--only checks] <yamldir>` applies the YAML).

Steps:

1. **Select runners:** grep `test\test_unit` for every changed signature and newly called PathLib function. `src\EditRTF.cpp` has no runner; only the `minipath` suite of `test\test_unit` compiles MiniPath code (`Helpers.cpp`, `Config.cpp` and `src\PathLib.cpp`, with `MiniPathFaults.h` faking `GetModuleFileNameW` and `SHGetKnownFolderPath`); `minipath.cpp`, `Dlapi.cpp` and `Dialogs.cpp` have no runner (`TestPathPersistence` and `TestRunDialog` mention `minipath.exe` only as a string Notepad3 handles).
2. **Run in parallel** (one message, separate calls): `pwsh -NoProfile -File test\RunTests.ps1 -Tests <names> -Architecture x86,x64`, `np3symcheck.ps1` and `mpcompile.ps1`.
3. **Full sweep** after those pass: `pwsh -NoProfile -File test\RunTests.ps1 -Suite all -Architecture x86,x64`, then again with `-Sanitize`. Baseline at HEAD: 2 passed (`RunUnitTests` on x86 and x64), both ways.
4. **Code size** (fatal out-of-memory style batches): compile the changed `.cpp` files from HEAD and from the working tree with the Release flags plus `/GL-`, sum the `.text*` lines of `dumpbin /summary` per object, compute the deltas in Python. Put copies under `workspace\cpp-migration\build\size\` and delete them afterwards: copied `AGENTS.md` files make the docs check fail.

Harness patterns and traps:

- `test\test_unit`'s `notepad3_tests` links the real `src\PathLib.cpp`; its suites redirect calls in forced includes (`HelpersFaults.h`, `MuiLanguageFaults.h`).
- Fault injection: no first-party domain catches `std::bad_alloc` any more, so a harness must not inject it through `operator new` (the process dies with `0xC0000409` and no failed-check output). `AllocMem` failures are injected through per-harness `AllocMem` fakes. `/WX` turns an unused static stub into error C4505.
- ASan: with `-Sanitize`, `HeapAlloc` with flags 0, `HEAP_ZERO_MEMORY` or `HEAP_NO_SERIALIZE` is served by ASan's allocator and ignores a `HeapCreate` cap; a capped-heap check goes under `#ifndef __SANITIZE_ADDRESS__` (as in `TestResample.cpp`).
- Error mapping: `std::bad_alloc` and `std::length_error` reach `FatalTerminateHandler`; Win32-reported out-of-memory (`E_OUTOFMEMORY`, `ERROR_NOT_ENOUGH_MEMORY`) still maps to `ERROR_OUTOFMEMORY`. No exception may escape a Win32 callback, C ABI boundary or worker entry point (they are `noexcept`).
- Files are CRLF: edit with the Edit tool (it keeps CRLF); a Python bytes rewrite (`open(p, 'rb')` / `'wb'`, asserting each old string occurs exactly as often as expected) works for mechanical multi-file edits; `unix2dos -q <file>` for a file the Write tool created (it writes LF). Never `sed -i` on tracked files. Write scripts to the scratchpad with the Write tool (a Bash heredoc dropped backslashes from a regex; no `python -`), pass `< /dev/null` to Python, and do not write `L'\0'` through a Python string (it becomes a NUL byte). `git check-attr eol <file>` shows the expected ending.

## PathLib state

- Failure tiers are in the plan's "Next" paragraph. `Path_QueryAttributesPath` returns `ERROR_SUCCESS` for an existing or missing path (missing sets `INVALID_FILE_ATTRIBUTES`) and any other error for a failed query; a failed query must not be read as "missing". The plan lists the 14 calls that stay unchecked on purpose.
- `Path_StrgComparePathText(first, second, base, true, resolveUNC)` is the normalized comparison; `Path_CopyFilePath(source, destination, failIfExists)` prefixes both paths. Canonicalization trims surrounding quotes (`_PathCanonicalizeExText`), so a quoted command-line file name loads.
- `Path_GetCurrentDirectoryText` caches the first captured process directory until `Path_ReleaseCaches()`. Open With falls back to the module directory, Favorites to the original working directory, selection canonicalization to the current file's directory; preserve these distinct bases.
- Display rule (user decision): with `ResolveToUNCPaths=false` (default) displayed paths stay as the user gave them, a mapped drive stays a drive letter; with `true`, paths are resolved to the UNC path. Identity checks (`Path_IsSameFileText`) are internal and may resolve.

## Commit-history notes

- `7b84c9b90` has a misleading Run Browse subject: it migrates `RelaunchElevated`; `f7b9784ac` is the Run Browse batch. The reserved-snapshot ownership race is closed in `1e99a9d34` (the snapshot is held by handle until the child confirms).
- `3285df77d` and `c205dd63a` share a subject but are different batches; `8d5ea1b62` and `f137edd6e` share one and both are needed.
- The unused `BackgroundWorker` (kept behind `BACKGROUND_WORKER` since `228d3b291`) is removed with its declarations; its cancellation waited indefinitely, so it was never a substitute for the watcher or icon workers.
- For regex work the user chose the existing Scintilla/PCRE2 interface, not `std::regex`.
- Open gates: stage-7 linked builds (Notepad3, MiniPath, resampler `8000b27f0`), linked and UI integration of find/replace, Dlapi's hidden-window mode (declined on the shared desktop).

## Worktree and safety

- Git warns that it cannot open a very long directory under `test\test_files`; that is expected test data. No fetch or remote-freshness check was performed.
- An earlier mistyped MSBuild isolation import regenerated shared `Bin\Release_x86_v145` artifacts. Verify the exact import file and per-project output and post-build destinations before any build; see `agent-trail\build-and-test\windows-build-and-test.md`.
- The optional `.venv` may not exist; if used, activate and deactivate it in the same shell call. Dependency installs are the user's.
- Do not assume approval for GUI tests, shared outputs, other build configurations, vendored patches or the out-of-scope `other_sln\Notepad3DLL` project.
- The user declined trail proposals on normalized comparison, PathLib whitespace/unexpansion, the INI reader and Scintilla range termination; do not re-propose them unchanged. Unwritten, still open for a harvest: the ASan heap-cap finding (now in this handoff) and the `/analyze:stacksize` measurement recipe. The `SHGetNewLinkInfo` and `Style_StrGetColor` traps are in the trail (`long-paths.md`, `lexer-development.md`); the open question on invalid UTF-8 was dropped.
