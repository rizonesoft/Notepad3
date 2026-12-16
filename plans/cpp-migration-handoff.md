# C++ migration handoff

The only plan is [cpp-migration.md](cpp-migration.md): scope, rules, stage 9's completion gates (the user's linked builds and GUI tests) and the [open points](cpp-migration.md#open-points). Finished work, including the records of the continuation plan, the MiniPath plan and the stage 8 assessment, is in [cpp-migration-done.md](cpp-migration-done.md); the GUI checks are in [gui-tests-pending.md](gui-tests-pending.md). Read `AGENTS.md` and the relevant agent-trail guidance before continuing. This handoff is a snapshot, not permission to bypass decision gates; it is written so that a fresh session can continue from it alone.

Snapshot: `cpp_dev_master`, 2026-12-16 end of day, HEAD `51a231c05` (merge of `upstream/master`, tree identical to the last batch `1e99a9d34`), worktree clean apart from the plans cleanup (the continuation plan, the MiniPath plan and the stage 8 assessment folded into the done list, the open points into `cpp-migration.md`) and the user's staged moves of `TODO.md` and `to_be_reviewed\` into `plans\`. All migration work is complete in code: stages 6 to 8, the continuation plan's steps 1 to 6 and the [final step](cpp-migration-done.md#final-step-overall-code-review-simplification-and-cross-cutting-audit) (layers 1 to 9 and the survey follow-ups); the batches are in the [done list](cpp-migration-done.md#string-migration-progress). The last full sweep passed on x86 and x64, plain and with `-Sanitize` (46 passed, 2 skipped). Open in code only by decision: the plan's remaining open points (relaunch argument rewriting accepted as is, find/replace text limits and `AutoLoadMRUFile` waiting for GUI checks). What remains is the [close-out](#close-out).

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
3. Linked builds, manual GUI tests, launching Notepad3 or MiniPath, and hidden-window tests are the user's. Do not run them without approval (the user declined a reproduction launch in the last session). Dlapi runs only with `-Windowless`.
4. Text parameters follow the [NULL/empty rule](../agent-trail/architecture/codebase-and-conventions.md#coding-conventions): C++ text parameters are non-null (assert in Debug, convert NULL to `L""` once at the boundary). Never construct a `std::wstring`/`std::wstring_view` from a possibly-NULL pointer, and never report NULL or empty as out of memory. Linguistic `StrCmpW`/`lstrcmp` accept NULL; `wcscmp` and `StrStartsWithOrdinalI` crash on it.
5. Heap buffers follow the size-source rule in the coding conventions (`agent-trail\architecture\codebase-and-conventions.md`): a size from a constant, a Win32 limit, the selection or a line takes a `std` container (allocation failure is fatal through `FatalTerminateHandler`); a size from a file, the clipboard or the whole document stays on `AllocMem` with a checked `NULL`, held in `HeapMemPtr<T>` (`src\Helpers.h`) where it is freed on several exits. Moving a buffer from `AllocMem` to a container removes a checked failure path: that is a behavior change and needs approval.
6. Ask before material behavior changes; when recommending one, say why keeping the old behavior makes no sense. Record broader findings as plan open points.
7. A batch that touches many runners can split harness work across parallel agents, one per runner group with disjoint files. Give each the working rules (read-only Git, CRLF, its own scratch subfolder, no edits under `src` or to shared runner files, both architectures green before reporting), keep production and shared files yourself, then review each report and rerun the sweep.
8. Another session may edit the plans and the trail with the user's approval. Re-read a file before editing it. New open points go into [cpp-migration.md](cpp-migration.md#open-points)'s "Open points" under their domain. Remove an open point when it is fully done and record it in the done list.
9. `[[nodiscard]]` rule (item 8, user-approved): attribute a failure-reporting function only when all its callers check the result; functions whose callers ignore it by design (commands that report their own failure, best-effort writes, queries that leave defaults) stay unattributed instead of collecting `(void)` casts. A `(void)` at a call carries its reason. `crypto.h` takes no attribute (vendored C sources include it). `SciCall.h` wrappers take none either, and unused wrappers stay because the list mirrors the Scintilla API (in the trail).
10. Rendering default: `Defaults.RenderingTechnology` stays a D2D mode (`SC_TECHNOLOGY_DIRECTWRITE` or `DIRECTWRITERETAIN`; ARM64 uses `DIRECTWRITERETAIN`). Never make GDI (0) or `DIRECTWRITEDC` (3) the default without approval.

## Next candidates

None in code: the continuation plan's items, MiniPath's phases, the GUI-test failures, the [final step](cpp-migration-done.md#final-step-overall-code-review-simplification-and-cross-cutting-audit) and the survey follow-ups are done in code ([record](cpp-migration-done.md#continuation-plan-modernization-after-the-migration)). The remaining [open points](cpp-migration.md#open-points) wait for GUI results or are accepted. Next is the [close-out](#close-out).

The remaining Visual Assist findings in `workspace\_inbox` are accepted nits: `modernize-use-auto` on short type names and `ListView_*` macros below clang-tidy's `MinTypeNameLength`, `readability-redundant-string-cstr` where `.c_str()` cuts at the first NUL on purpose, and `misc-include-cleaner` on headers that later headers or SDK umbrella headers need.

## Close-out

Stage 9's gates are listed in the [migration plan](cpp-migration.md) (step 9, "Run completion gates and review"); the user runs them, and each result decides the next step.

1. **Linked builds (the user's):** Release Win32, x64, x64_AVX2 and ARM64, Debug Win32 and x64, with Notepad3, MiniPath and the language DLLs. Report warnings and errors per configuration.
2. **Automated GUI suite (the user's):** `test\test_gui\RunGuiTests.ps1 -Baseline` on the linked Release x64 build; failures are compared with `test\test_gui\_baseline_exe\baseline.md`.
3. **Manual checks (the user's):** [gui-tests-pending.md](gui-tests-pending.md), 265 open checks in 61 sections (2026-12-16), by group:
   - continuation items and plan open points (12 sections, 29 checks);
   - MiniPath, item 15 (12 sections, 74 checks; the phase 6 long-folder checks and the M6 language switch first);
   - GUI-test failures open point (11 sections, 30 checks, including the unexplained Mark Occurrences highlight);
   - final review layers 1 to 8 (9 sections, 52 numbered checks) and layer 9 (6 sections, 25 checks);
   - batches since the final review (11 sections, 55 checks; relaunch, autosave, INI, PCRE2 backward search).
   Report failures by section title; a section whose checks all pass is removed.
4. **Fixes (Claude, per the user's decision):** each failure becomes a batch: fix the product, fix the fixture, or accept; fixes of baseline bugs get a line in `baseline.md`.
5. **Closing the plans (Claude, after the user's confirmation):** mark stage 9 done in the plan, the done list and this handoff, remove the finished open points, keep the accepted ones listed, and move the remaining manual checks that the user accepts as unrun into the plan's record.

## Open GUI tests (the user's)

The checklist of the last batches (items 17, 7, 6, 3, 1, 8 and 9 for PathLib, 2) is [gui-tests-pending.md](gui-tests-pending.md); the user ticks it. Item 2's status in the continuation record stays "GUI check open" until the user confirms its section. Older, unconfirmed: the recovery copy's terminate path; find/replace history, the recent-files dialog, MiniPath history and Copy/Move list (MRU as `std::wstring`); the converted `src\Edit.cpp` text commands (URL encode/decode, char/hex, tabs/spaces, align, pad, merge duplicates, wrap, join, find-dialog excerpt) and the item 18 functions (load/save in UTF-32 and 8-bit, encoding conversion, Base64, replace, clipboard append, TinyExpr); Copy as RTF; the autocomplete list order; stage 9's GUI smoke list.

MiniPath intermezzo (`75bf3aeb9`): with no Notepad3 window, MiniPath started one Notepad3 per blank-separated part of a selected file name. `LaunchTarget` passed the name unquoted after `GetShortPathName`, which returns the long name on a volume without 8.3 names; it quotes the name since. Not explained: Notepad3 starts an instance per part only in `RelaunchMultiInst`, gated by `MultiFileArg`, which is off in `Bin\Release_x64_v145\Notepad3.ini`. If the user's GUI test still splits, ask for the instances' window titles or command lines. MiniPath's quick-view and Open With launches quote the name as well (phase M2); `minipath\src` has no `GetShortPathName` call left.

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

1. **Select runners:** grep both `test\test_harness` and `test\test_regression` for every changed signature, newly called PathLib function and old source text used in `$source.Contains(...)` markers or extraction anchors. `src\EditRTF.cpp` has no runner; only `TestMiniPath` compiles MiniPath code (`Helpers.cpp`, `Config.cpp` and `src\PathLib.cpp`, with `TestMiniPathFaults.h` faking `GetModuleFileNameW` and `SHGetKnownFolderPath`); `minipath.cpp`, `Dlapi.cpp` and `Dialogs.cpp` have no runner (`TestPathPersistence` and `TestRunDialog` mention `minipath.exe` only as a string Notepad3 handles).
2. **Run in parallel** (one message, separate calls): `pwsh -NoProfile -File test\RunTests.ps1 -Tests <names> -Architecture x86,x64`, `np3symcheck.ps1` and `mpcompile.ps1`.
3. **Full sweep** after those pass: `pwsh -NoProfile -File test\RunTests.ps1 -Suite all -Architecture x86,x64`, then again with `-Sanitize`. Baseline at HEAD: 46 passed, 2 skipped (the two window runners), both ways. A single runner script can also be run directly, e.g. `pwsh -NoProfile -File test\test_harness\TestDialogs.ps1 [-Architecture x86]`.
4. **Code size** (fatal out-of-memory style batches): compile the changed `.cpp` files from HEAD and from the working tree with the Release flags plus `/GL-`, sum the `.text*` lines of `dumpbin /summary` per object, compute the deltas in Python. Put copies under `workspace\cpp-migration\build\size\` and delete them afterwards: copied `AGENTS.md` files make the docs check fail.

Harness patterns and traps:

- Harnesses that compile a whole production file need a stub or redirect for each newly called PathLib function, or they fail to link: `TestHelpersFaults.h` (forced include), the link-level stubs in `TestMuiLanguageIni.cpp`, and `test\test_regression\TestCreateDirectory.cpp`.
- Extraction runners build `.inc` files from production source and fail on a missing signature; update a harness together with the interface it tests. Macro redirection before the include is the usual seam.
- Harnesses that copy production declarations: `TestFindReplace.ps1` extracts `enum class FR_UPD_MODES : int` by regex; `TestFileWatcherSupport.h` declares a scoped `FILE_WATCHING_MODE` stub; `TestEditSupport.h` and `TestLexerDialogSorting.cpp` carry an `en-US` `StrCompareLinguistic`. Changing such a declaration breaks the runner's build, not its checks.
- Fault injection: no first-party domain catches `std::bad_alloc` any more, so a harness must not inject it through `operator new` (the process dies with `0xC0000409` and no failed-check output). `AllocMem` failures are injected through per-harness `AllocMem` fakes. `/WX` turns an unused static stub into error C4505.
- ASan: with `-Sanitize`, `HeapAlloc` with flags 0, `HEAP_ZERO_MEMORY` or `HEAP_NO_SERIALIZE` is served by ASan's allocator and ignores a `HeapCreate` cap; a capped-heap check goes under `#ifndef __SANITIZE_ADDRESS__` (as in `TestResample.cpp`).
- Error mapping: `std::bad_alloc` and `std::length_error` reach `FatalTerminateHandler`; Win32-reported out-of-memory (`E_OUTOFMEMORY`, `ERROR_NOT_ENOUGH_MEMORY`) still maps to `ERROR_OUTOFMEMORY`. No exception may escape a Win32 callback, C ABI boundary or worker entry point (they are `noexcept`).
- Files are CRLF: edit with the Edit tool (it keeps CRLF); a Python bytes rewrite (`open(p, 'rb')` / `'wb'`, asserting each old string occurs exactly as often as expected) works for mechanical multi-file edits; `unix2dos -q <file>` for a file the Write tool created (it writes LF). Never `sed -i` on tracked files. Write scripts to the scratchpad with the Write tool (a Bash heredoc dropped backslashes from a regex; no `python -`), pass `< /dev/null` to Python, and do not write `L'\0'` through a Python string (it becomes a NUL byte). `git check-attr eol <file>` shows the expected ending.

## PathLib state

- Failure tiers are in the plan's "Next" paragraph. `Path_QueryAttributesPath` returns `ERROR_SUCCESS` for an existing or missing path (missing sets `INVALID_FILE_ATTRIBUTES`) and any other error for a failed query; a failed query must not be read as "missing". The plan lists the 14 calls that stay unchecked on purpose.
- `Path_StrgComparePathText(first, second, base, true, resolveUNC)` is the normalized comparison; `Path_CopyFilePath(source, destination, failIfExists)` prefixes both paths. Canonicalization trims surrounding quotes (`_PathCanonicalizeExText`), so a quoted command-line file name loads.
- `Path_GetCurrentDirectoryText` caches the first captured process directory until `Path_ReleaseCaches()`. Open With falls back to the module directory, Favorites to the original working directory, selection canonicalization to the current file's directory; preserve these distinct bases.
- Display rule (user decision): with `ResolveToUNCPaths=false` (default) displayed paths stay as the user gave them, a mapped drive stays a drive letter; with `true`, paths are resolved to the UNC path. Identity checks (`Path_IsSameFileText`) are internal and may resolve.
- Deferred quirks (do not change during an unrelated batch): `Path_IsValidUNCPath` rejects a bare `\\server\share`; `RelaunchMultiInst` ignores `CreateProcessW` results.

## Commit-history notes

- `7b84c9b90` has a misleading Run Browse subject: it migrates `RelaunchElevated`; `f7b9784ac` is the Run Browse batch. The reserved-snapshot ownership race is closed in `1e99a9d34` (the snapshot is held by handle until the child confirms).
- `3285df77d` and `c205dd63a` share a subject but are different batches; `8d5ea1b62` and `f137edd6e` share one and both are needed.
- The unused `BackgroundWorker` (kept behind `BACKGROUND_WORKER` since `228d3b291`) is removed with its declarations; its cancellation waited indefinitely, so it was never a substitute for the watcher or icon workers.
- For regex work the user chose the existing Scintilla/PCRE2 interface, not `std::regex`.
- Open gates: stage-7 linked builds (Notepad3, MiniPath, resampler `8000b27f0`), linked and UI integration of find/replace, Dlapi's hidden-window mode (declined on the shared desktop).

## Worktree and safety

- Upstream leftovers from the `1edc8c5e7` merge, reported to the user and not fixed (outside the migration): `readme\KeyboardShortcuts.md:534` is stale, and `src\Version.h` has a duplicate `>= 195136260` branch.
- Git warns that it cannot open a very long directory under `test\test_files`; that is expected test data. No fetch or remote-freshness check was performed.
- An earlier mistyped MSBuild isolation import regenerated shared `Bin\Release_x86_v145` artifacts. Verify the exact import file and per-project output and post-build destinations before any build; see `agent-trail\build-and-test\windows-build-and-test.md`.
- The optional `.venv` may not exist; if used, activate and deactivate it in the same shell call. Dependency installs are the user's.
- Do not assume approval for GUI tests, shared outputs, other build configurations, vendored patches or the out-of-scope `other_sln\Notepad3DLL` project.
- The user declined trail proposals on normalized comparison, PathLib whitespace/unexpansion, the INI reader and Scintilla range termination; do not re-propose them unchanged. Unwritten, still open for a harvest: the ASan heap-cap finding (now in this handoff) and the `/analyze:stacksize` measurement recipe. Proposed and unanswered (ask once at the next harvest; do not re-propose if declined):
  - `agent-trail/domain/long-paths.md`: in a long-path-aware process `SHGetNewLinkInfo` with a directory over `MAX_PATH` returns TRUE but only a bare name (also with `SHGNLI_NOUNIQUE`); `SHGetPathFromIDListW` fails while `SHGetPathFromIDListEx` works. Evidence: decision 2 in `minipath/plans/minipath-longpath-migration.md`.
  - `agent-trail/open-questions.md`: how a document comes to hold invalid UTF-8.
  - `agent-trail/architecture/codebase-and-conventions.md`: `Style_StrGetColor` returns the dark-mode contrasted foreground in `rgba` and the stored one only in `rgbaOrig`; code that writes a color back into a style string must use `rgbaOrig`. Evidence: `src/Styles.cpp:3980-3985`, `src/Styles.cpp:4610`.
