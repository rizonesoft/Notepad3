# Notepad3 C++ modernization: continuation plan

## Goal and scope

Follow-up to the [C++ migration plan](cpp-migration.md) and the only active plan: it holds the accepted items and the migration's [post-plan open points](#post-plan-open-points). Step 1 of the [order](#order) changes no product behavior and may run before the migration plan's stage 9 completion gates; everything else starts after they pass. The migration made first-party code compile and link as C++20 and replaced DynStrg with `std::wstring`; this plan holds the modern C++ and standard-library changes the user accepted in a triage of 16 candidates, and records the rejected ones so they are not proposed again.

The migration plan's rules carry over unchanged: vendored code is outside (same list and exceptions), behavior is preserved by default, every material change needs individual approval, each batch stays buildable with focused tests, and linked builds, GUI tests and commits are the user's. Static CRT and portable deployment stay; no new dependency without approval. The language standard stays C++20.

Evidence was collected at `0dd8f4c4a` over the 113 first-party files of Notepad3 and MiniPath, mostly as regular-expression counts with comments stripped. The counts of items 6, 7 and 8 and the cited sites of items 4, 6 and 15 were confirmed again at `2f57cc3c3`, which converted 130 `#define` constants to `constexpr`, removed `__forceinline` and applied const-correctness. Counts are approximate and only the cited sites were read; recount and re-locate by symbol before a batch, since line numbers move.

## Status

| Item | Decision | State |
|---|---|---|
| 1 Win32 buffer helpers | Accepted: helpers for the commonest families, no sweep | Done: three families, their sites converted |
| 2 Worker state | Accepted: `std::atomic` only | Done; GUI check open |
| 3 Enumerations | Accepted: constants and closed sets; flag enumerations stay | Done |
| 4 Byte-wise operation guard | Accepted | Done |
| 5 `constinit` | Trial compile only | Dropped: Debug builds reject three of the seven objects |
| 6 Macros to functions | Accepted in full, four groups | Done, MiniPath's with item 15's phase M1 |
| 7 `std::min`/`max`/`clamp` | Accepted in full | Done |
| 8 `[[nodiscard]]` | Accepted; `UNREFERENCED_PARAMETER` stays | Done |
| 9 Result structs | Accepted for two functions | Done |
| 10 Conversion range check | Accepted; `std::span` for new functions only | Done, all five decisions as recommended; GUI checks open |
| 14 Designated initializers | Convention for new and touched code | Done |
| 15 MiniPath | Separate plan after a read-only inventory | [Plan](cpp-migration-minipath.md) approved; phases M1 to M6 done in code (M5 with `TestMiniPath` and long-path phases 2 to 6), done in code; GUI checks open, phase 6's manual long-path check most important |
| 17 Comparison rule | Added after the triage: finish the ordinal switch, one rule per intent; linguistic order follows the selected Notepad3 language | Done; the autocomplete GUI check is open |
| 12 Settings drift | Table rejected; drift check instead | Done |
| 16 clang-tidy report | Run once | Done, with its [follow-ups](#follow-ups-from-the-clang-tidy-report) |
| C++23, 11, 13 | Deferred or rejected | See [Decided against](#decided-against) |

Done and committed ahead of stage 9, at the user's request: `Build\scripts\Test-SettingsDrift.ps1` and the deletion of the unused `SAVE_VALUE2_IF_NOT_EQ_DEFAULT2` macro in `src\Config\Config.cpp`.

**Minimum set.** If the rest is dropped, these are worth doing for a defect or a guard, not for style: item 4, item 10, the [report follow-ups](#follow-ups-from-the-clang-tidy-report), and item 8 for `PathLib.h`. Items 3, 6 and 7 and the rest of item 8 touch several hundred sites for readability and type safety without a known defect; item 2 and item 9 are small and optional.

## Order

Following the triage, and placed against the [post-plan open points](#post-plan-open-points) where both touch the same code:

1. **Safety nets, no dependency:** item 4, item 5, item 10, and the [report follow-ups](#follow-ups-from-the-clang-tidy-report).
2. **Independent foundations:** item 17, item 7, item 3, item 6 groups 1 and 2, item 1. Item 1 goes before the former open point "Inspect remaining legacy string code", which adds Win32 buffer sites that should use the helpers.
3. **After the former open points "Review custom StringCch helpers" and "Review wide-string API consistency":** item 6 groups 3 and 4, which rewrite the same parts of `src\Helpers.h`.
4. **After the former open point "Standard text parameters after DynStrg":** item 8 for every header except `PathLib.h`, and item 9. That track changes the signatures these two items annotate or replace; `PathLib.h` is stable and goes first.
5. **After the former open point "Watcher attribute-query failures":** item 2, so the worker code is changed once.
6. **Item 15**, the [GUI-test failures open point](#open-point-gui-test-failures-against-the-baseline), then the [final step](#final-step-overall-code-review-simplification-and-cross-cutting-audit).

Steps 3 to 5 wait for open-point tracks whose scope and order are undecided. If such a track is not scheduled when steps 1 and 2 are done, ask the user whether to run the waiting item first and accept the later rework, or to drop it; do not leave it waiting.

Most changes of items 3, 6, 7 and 8 land in `src\Dialogs.cpp`, `src\Notepad3.cpp` and `src\Styles.cpp`, which the focused runners cover only where a harness extracts a function. For those files the disassembly comparison and the user's GUI check are the safety net, so keep each batch small enough to compare.

Per batch: focused runners for the touched boundaries (`test\RunTests.ps1`, plain and `-Sanitize` where the change touches buffers), `Build\scripts\Test-CppIdioms.ps1`, Debug Win32 and x64 `ClCompile` with the symbol check, and a Release `/GL-` per-function disassembly comparison where an item claims identical code generation. Linked builds and GUI checks follow the migration plan's stage 9 checklist.

## Accepted items

### 1. Helpers for the Win32 writable-buffer contract

- **Scope:** tested helpers for the two or three commonest Win32 families; new and touched code uses them. The 59 existing `resize(` sites are not swept.
- **Evidence:** the sites hand-write the stage 6 rule (resize, call, reconcile, retry) in differing variants: `Path_ExpandEnvStringsText` loops on the returned length, other PathLib sites cut with `wcslen(c_str())`.
- **Steps:** inventory which Win32 functions the 59 sites call and pick the families by count. Per family, write one function template that takes a lambda `(wchar_t* buffer, size_t capacity)`, in the shape of `_CallWithLongPath` (`src\PathLib.cpp`). The families differ in whether the returned length counts the terminator and in how truncation is signalled (`GetModuleFileNameW`, `ExpandEnvironmentStringsW`, `GetWindowTextW`), so each gets its own policy; no single generic loop.
- **Done when:** each helper has harness cases for an exact fit, one retry, a failure and an empty result, and the coding conventions name the helpers as the form for new code.
- **Result:** `src\Win32Buffer.h` holds `ReadRequiredSizeText`, `ReadTruncatingText` and `ReadConvertedText` (code-page conversion has no retry case: its size query is exact); the sites of these families are converted. The remaining sites stay hand-written: about 20 `wcslen` reconciliations after in-place C helpers and single sites of other contracts (`GetModuleFileNameW`, `DragQueryFileW`, `AssocQueryStringW`, `IShellLinkW::GetPath`, the INI readers). Fixed `std::wstring` buffers of the covered families that use no `resize(` (`GetCurrentDirectoryW` in `_EnsureCurrentDirectory`, `SearchPathW` in path normalization, `GetEnvironmentVariableW` in `Path_UnExpandEnvStringsText`) convert when a batch touches them.

### 2. `std::atomic` for the worker state

- **Scope:** `std::atomic` for the flags and counters of `ListIconTask` (`src\Dlapi.cpp`) and the reference count of `FileWatchRun` (`src\Notepad3.cpp`). Manual reference counting, `_beginthreadex` and the event handles stay; no `std::shared_ptr`, `std::jthread` or `std::stop_token`.
- **Evidence:** four `volatile LONG` fields driven by 13 `Interlocked*` calls, some as `InterlockedCompareExchange(&x, 0, 0)` used as a read, with `TRUE`/`FALSE` stored in `LONG`.
- **Caution:** a `std::atomic` member ends aggregate initialization and copying: `s_fileWatch = { SRWLOCK_INIT }` and `new (std::nothrow) FileWatchRun{}` need a second look. This code works and is harness-tested; the gain is readability only.
- **Done when:** no `volatile` or `Interlocked*` remains on these fields, the watcher and list-icon harnesses pass plain and with `-Sanitize`, and the user's GUI check of file-change notification and the list-icon dialogs passes.
- **Result:** `ListIconTask` holds `std::atomic<LONG> refs`, `std::atomic<bool> cancelled` and `posted`, and `std::atomic<int> ready`; the task id counter is `std::atomic<ULONG>`; `FileWatchRun::refs` is `std::atomic<LONG>`. The sequentially consistent defaults match the full barriers of the `Interlocked*` calls. Value-initialization (`new (std::nothrow) ...{}`) still compiles; `s_fileWatch` holds only a pointer to the run, so its initializer is unaffected.

### 3. Scoped enumerations and constants

- **Scope:** `BUFFER_SIZES` and `CFG_VERSION` become `inline constexpr` constants. Closed-set enumerations become `enum class` with an explicit underlying type, one per commit. Flag enumerations (`HYPERLINK_OPS`, `FileLoadFlags`, `FileSaveFlags`, `SciEventMask`) and the C26812 suppression in `src\TypeDefs.h` stay.
- **Evidence:** 41 unscoped enumerations against 3 `enum class`; `performance-enum-size` reports 64 enumerations without a sized underlying type, 38 in `TypeDefs.h`.
- **Steps:** first list the 41 enumerations with their kind (closed set, flags, constants) and whether the value reaches the INI, Scintilla or Win32 as an integer; that list decides which closed sets are worth converting. An enumeration whose every use needs a cast stays unscoped.
- **Caution:** values stored in the INI are a file format; numeric values and ranges must not change.
- **Done when:** the list exists with a decision per enumeration, each converted one compiles on Debug and Release x86/x64 with unchanged enumerator values, and `Test-SettingsDrift.ps1` passes.
- **Constants: done.** `CFG_VERSION` and `BUFFER_SIZES` are `inline constexpr int` constants (see the [done log](cpp-migration-done.md)).
- **Inventory: decided and done** (user approved the proposals as listed; see the [done log](cpp-migration-done.md)). "Reach" is where the value crosses as an integer. Converted enumerations use `: int`, so sizes and layouts are unchanged.

  | Enumeration | Where | Kind | Reach | Decision |
  |---|---|---|---|---|
  | `FOLD_ACTION` (`FOLD`, `EXPAND`, `SNIFF`) | `src\Edit.h` | Closed set, typed parameter | Scintilla (`SciCall_FoldAll`, values are `SC_FOLDACTION_*`) | `enum class`: the global names `FOLD`/`EXPAND` collide easily; casts at the 4 `SciCall_FoldAll` calls |
  | `FOLD_MOVE` (`UP`, `NONE`, `DOWN`) | `src\Edit.h` | Closed set, typed parameter | none | `enum class` (same naming reason) |
  | `LnCmtMode_t` | `src\Edit.h` | Closed set, typed parameter | none | `enum class` |
  | `RSZ_DLG_DIR` | `src\Dialogs.h` | Closed set, typed parameter | none (one cast from `int` in `ResizeDlg_Init*`) | `enum class` |
  | `SCREEN_MODE` | `src\TypeDefs.h` | Closed set, typed parameter | none | `enum class` |
  | `COLOR_LAYER` | `src\TypeDefs.h` | Closed set, typed parameter | none | `enum class` (66 references to qualify) |
  | `DEFAULT_FONT_STYLES` | `src\TypeDefs.h` | Closed set, typed parameter, `switch` | none | `enum class` |
  | `FR_STATES` | `src\TypeDefs.h` | Closed set, `Globals` field | array index (`FR_StatusW`, one cast) | `enum class` |
  | `FR_UPD_MODES`, `RegExResult_t` | `src\FindReplace.cpp` | Closed sets, file-local | none | `enum class` (`MATCH`/`INVALID` are generic global names) |
  | `FILE_WATCHING_MODE` | `src\TypeDefs.h` | Closed set, typed `Settings` field | INI (the load macro casts; `SAVE_VALUE_IF_NOT_EQ_DEFAULT(Int, ...)` needs a cast) | `enum class : int`, values unchanged |
  | `WIN_DISPL_MODE` | `src\TypeDefs.h` | Closed set, typed `Settings` field | INI (same) | `enum class : int`, values unchanged |
  | `TE_OUT_MODE_T` | `src\Notepad3.cpp` | Closed set, cycled with `(x + 1) % COUNT` | none | Keep: the cycling needs casts either way |
  | `mnu_t` | `src\Notepad3.cpp` (function-local) | Closed set | none | Keep: local, no gain |
  | `FILE_WATCHING_METHOD`, `ZOOM_TOOLTIP_POSITION` | `src\TypeDefs.h` | Closed sets compared with `int` `Settings2` fields | INI | Keep: every use compares with an `int` |
  | `INDENT_TYPE`, `STATUS_SECTOR_T`, `LexDefaultStyles`, `FW_IDX`, `FONTSTRETCH_IDX`, `FE_IDX`, `CS_IDX` | `src\TypeDefs.h`, `src\StyleLexers\EditLexer.h`, `src\Styles.cpp` | Array indices | arrays, INI (status bar sections) | Keep: every use is an index |
  | `FQ_IDX` | `src\Styles.cpp` | Array index | none | Delete: no reference |
  | `MARKER_ID`, `INDIC_ID` | `src\TypeDefs.h` | Scintilla marker and indicator numbers | Scintilla | Keep: every use passes an `int` |
  | `HYPERLINK_OPS`, `FileLoadFlags`, `FileSaveFlags`, `SciEventMask`, `AlignMask`, `SortOrderMask`, `AutoSaveBackupOptions`, `FOCUSVIEW_MARKER_MODE` | `src\TypeDefs.h`, `src\Edit.cpp` | Flags | INI (the last two), Scintilla (`SciEventMask`) | Keep (the item's scope) |
  | Anonymous `INFOBOX_MSG_BUFFER` (`src\Dialogs.cpp`), `UTF8_ACCEPT`/`UTF8_REJECT` (`src\Encoding.cpp`) | function-local | Constants | none | `constexpr` locals |
  | `WINDOWCOMPOSITIONATTRIB` | `src\DarkMode\DarkMode.cpp` | Undocumented Windows ABI | Win32 | Keep |
  | `AES_MODES`, `AES_ERROR_CODES`, `AES_CONSTANTS` | `src\crypto\rijndael-api-fst.h` | Shared with the C sources | C | Keep: the header is C |

### 4. Guard against byte-wise operations on non-trivial types

- **Scope:** enforce `bugprone-undefined-memory-manipulation` and `bugprone-suspicious-memory-comparison` in the idiom gate; enforce `modernize-use-starts-ends-with` with them.
- **Evidence:** a positive control (a struct owning a `std::wstring`, zeroed and copied four ways) showed that clang-tidy reports `memset` and `memcpy` but not `ZeroMemory` and `CopyMemory`: both are Windows SDK macros, and findings inside system-header macros are suppressed unless `--system-headers` is given. First-party code has 47 `ZeroMemory` and 16 `CopyMemory` calls against 12 `memset` and 21 `memcpy`, so the check without the flag misses most of them.
- **Current result:** with `--system-headers`, the 166 runs report no undefined memory manipulation and one memory comparison (`StyleDefinition` in `src\EditRTF.cpp`). The flag also surfaces 9 `modernize-use-auto` findings inside SDK headers.
- **Steps:** give `StyleDefinition` a defaulted `operator==` and use it. Add a second clang-tidy pass to `Test-CppIdioms.ps1` that runs only the two memory checks with `--system-headers` (`--checks=-*,...` on the command line replaces the configured set, so the SDK noise of the other checks stays out). Add `modernize-use-starts-ends-with` to both `.clang-tidy` files.
- **Done when:** the gate passes on the sources, and fails on a fixture that calls `ZeroMemory` on a struct owning a `std::wstring`. `Test-CppIdioms.ps1` has no test script; the fixture goes into a `Build\scripts\tests\Test-CppIdioms.Tests.ps1` beside `Test-Docs.Tests.ps1`, which is new test tooling and needs the user's approval with the batch.
- **Done** (user-approved test script): see the batch entry in the done list.

### 5. `constinit` trial

- **Scope:** one attempt to declare the global state objects (`Globals`, `Settings`, `Settings2`, `Flags`, `Paths`, `FocusedView`, `FileWatching`) `constinit`.
- **Unverified:** whether MSVC can constant-initialize a struct with `std::wstring` members in Debug builds (iterator debugging). No initialization-order defect is known, so the item only adds a compile-time proof.
- **Done when:** it compiles unchanged on Debug and Release x86/x64 and is kept, or it does not and the item is dropped. No member is changed to make it compile.
- **Result: dropped** (user decision). Release compiles all seven; Debug rejects `Settings`, `Settings2` and `Paths` with C2127, because a `std::wstring` member allocates its iterator-debugging proxy in the constructor. Keeping it on the other four was rejected: the three it cannot cover are the ones whose initialization is dynamic in Debug, so a partial set proves nothing about initialization order.

### 6. Function-like macros to functions

- **Scope:** all four groups. 222 function-like macros exist; 44 are the `DeclareSciCall*` family in `src\SciCall.h`, which stays, and 32 are MiniPath's, which wait for item 15. The rest is mostly `src\Helpers.h` (54) and `src\TypeDefs.h` (29).
  1. `SET_FCT_GUARD`/`RESET_FCT_GUARD` (`src\TypeDefs.h`, two users in `src\Notepad3.cpp`): an RAII reentrancy guard like `NotifyEventsGuard` (`src\Notepad3.h`). Neither guarded body contains a `return`, so the stuck flag is a latent hazard only.
  2. Color arithmetic (`ARGB`, `AxRGB`, `RGBA_TO_COLREF`, `GetAValue`) and bit masks (`BITMASK_GEN`, `TEST_BIT`) in `src\TypeDefs.h`: `constexpr` functions.
  3. `#if defined(UNICODE)` pairs that select an `A` or `W` function (`StrIsEmpty`, `StringCchLen`, `StrEnd`, `StringCchStartsWith`): overloads on `LPCSTR` and `LPCWSTR`.
  4. Win32 conveniences (`SendWMCommand`, `EnableCmd`, `CheckTool`, `SetBtn`) and setting predicates (`IsSettingDarkMode`, `GET_WRAP_MODE`): `inline` functions.
- **Keep as macros:** stringizing and token pasting (`_W`, `_STRG`), `COUNTOF`, `DeclareSciCall*`, `DbgLog`, the INI load and save macros, and anything a resource script reads.
- **Caution:** a macro accepts any argument type; a function fixes one. Each conversion is reviewed at its call sites for an argument that changes type. Fix the 17 `bugprone-macro-parentheses` findings in the macros that stay.
- **Done when:** per group, the listed macros are gone, the units compile on Debug and Release x86/x64, and for group 2 the Release disassembly of the callers is unchanged.
- **Result:** groups 3 and 4 cover every first-party function-like macro outside the keep list: `StrIsEmpty`/`StrIsNotEmpty` are overloads (the other three pairs went with the custom `StringCch` helpers), the Win32 conveniences, setting predicates, `SciCall.h`'s `Sci_*` helpers and the `Dialogs.h`, `MuiLanguage.h`, `Encoding.h` and `EditLexer.h` helpers are `inline` or `constexpr` functions, and function-local macros are lambdas. They also stay macros: the scope pairs in `src\Notepad3.h` (`LimitNotifyEvents`/`RestoreNotifyEvents`, `UndoTransActionBegin`/`EndUndoTransAction`, `BeginWaitCursor`/`EndWaitCursor`), which open and close a block around an RAII guard; `SciCall`, `SciCallEx` and `SciCall_SendMsg`/`PostMsg`, which the `DeclareSciCall*` family expands to; `GET_X_LPARAM`/`GET_Y_LPARAM`, which `windowsx.h` defines; `MULTI_STYLE` and `_STYLE_GETSTYLEID`, because a function call in the lexer tables' initializers makes MSVC initialize them at run time; and `src\crypto\crypto.h`, which C sources include. `bugprone-macro-parentheses` reports nothing in the first-party sources; the last four findings, in `GET_ENC_VALUE_FROM_INISECTION`, are fixed with `static_cast`.

### 7. Standard `min`, `max` and `clamp`

- **Scope:** replace all calls and delete the typed helpers.
- **Evidence:** 26 helpers in `src\Helpers.h` with 208 calls: `clampi` 85 (48 in `src\Config\Config.cpp`, where the INI load macros also use it), `max_i` 16, `min_i` 15, `max_l` 13, `min_s` 12. Six helpers have no caller (`min_cr`, `max_cr`, `min_u`, `min_ll`, `min_dw`, `min_f`). `min_dw` and `max_dw` take `DWORD` and return `long`; the one `max_dw` caller is `SciCall_SetLayoutThreads(max_dw(2, GetNumberOfProcessors()))`.
- **Steps:** delete the six unused helpers and correct `max_dw` first, as their own change. Then replace per file. `std::min`, `std::max` and `std::clamp` need identical argument types and return a reference: a mixed-type call gets an explicit cast, and no result is bound to `auto&`. The 231 `bugprone-narrowing-conversions` findings (92 in `src\Edit.cpp`) mark where the casts need review.
- **Trap: `std::clamp` is not a drop-in.** The typed clamps are defined for any bounds (`(x < lower) ? lower : ((x > upper) ? upper : x)`); `std::clamp` has undefined behavior when the upper bound is below the lower one. At least 17 calls pass computed bounds, and some can invert in normal use: dialog placement when the window is larger than the work area (`clampi(x, xMin, xMax)` in `src\Dialogs.cpp`), the theme index for an empty list (`ThemeItems_CountOf() - 1` in `src\Styles.cpp`), the column clamp against the line end (`src\Edit.cpp`), and `clampi(iValue, iMin, iMax)` with caller-supplied bounds (`src\Helpers.cpp`). Rule: a call whose bounds are both compile-time constants moves to `std::clamp`; a call with a computed bound keeps one first-party function template with the defined behavior above, unless `lower <= upper` is proven at the call. MSVC's `std::clamp` reports inverted bounds only at `_ITERATOR_DEBUG_LEVEL == 2` (Debug) and returns the value unchanged there; Release has no check.
- **Done when:** the typed `min`/`max` helpers and the constant-bound clamps are gone, at most one clamp template remains for computed bounds, the coding convention names the standard functions and that template, the focused runners pass, and the Release disassembly of each touched function is unchanged or its difference explained.

### 8. `[[nodiscard]]`

- **Scope:** first-party functions whose result is their only failure report. `UNREFERENCED_PARAMETER` stays, except in functions touched anyway.
- **Evidence:** 7 declarations in `src\PathLib.h` have the attribute. A further 261 declarations in first-party headers return `bool`, `DWORD` or `HRESULT` without it (`Config.h` 41, `Encoding.h` 32, `Helpers.h` 31, `Styles.h` 31, `Dialogs.h` 27, `PathLib.h` 26, `Edit.h` 25); how many report a failure, and how many callers ignore one, is not counted.
- **Steps:** per header, add the attribute to the failure-reporting functions and compile: with `/WX` every ignoring caller is an error, which is the count. Each one is either a missed check to handle or a deliberate ignore written as `(void)`, as for the migration plan's fourteen deliberately unchecked calls. `PathLib.h` first.
- **Done when:** per header, every failure-reporting function is attributed, all configurations compile, and each `(void)` at a call is justified in the review.
- **Result for the other headers:** of 74 functions whose result reports a failure, 47 have callers that ignore it (154 sites), each with a defined fallback: commands that report their own failure (`FileSave`, `FileLoad`, `SaveAllSettings`), best-effort INI, MRU, clipboard and cache writes, and queries that leave defaults on failure (`GetMonitorInfoFromRect` zeroes its output, `OpenSettingsFile` and `CopyToTmpCache` leave readers on defaults). They stay unattributed; the 25 whose callers all check carry the attribute. `crypto.h` stays unattributed because vendored C sources include it.
- **Result for `PathLib.h`:** all 29 failure-reporting functions carry the attribute; the pure queries (comparisons, `Path_Is*`, `Path_Find*`, the views) do not. Of 13 ignoring callers, the INI search checks the module and application paths and reads a failed expansion as missing; the delete, attribute and link calls are best effort and say why at the `(void)`.

### 9. Result structs for the two-result functions

- **Scope:** `ResolveSelectionToPath(token, output, bool* isDir)` and `Path_RelativePathToText(..., bool* relative)` only. The stage 7 three-tier contract and the other `std::wstring&` output parameters stay.
- **Caution:** `Path_RelativePathToText` is `[[nodiscard]] DWORD` today, so its struct carries the error code as well as the flag, and the path stays an in/out parameter. `test\test_harness\TestPathLib.cpp` pins the signature.
- **Done when:** neither function takes a `bool*`, their harness cases pass unchanged in meaning, and no caller reads a flag after a failed call.
- **Result:** `Path_RelativePathToText` returns `RelativePathResult { error, relative }`, with `relative` false on an error; `ResolveSelectionToPath` returns `SelectionPathKind` (`None`, `File`, `Directory`), so a failure cannot carry a directory flag.

### 10. Conversion range check

- **Scope:** `WideCharToMultiByteEx` and `MultiByteToWideCharEx` (`src\Helpers.h`) check that their `ptrdiff_t` lengths fit `int` before the cast. `std::span` is the form for new functions that take a buffer and its size; no existing signature changes.
- **Evidence:** the inline wrappers cast both the input length and the output capacity to `int` without a check; 46 calls use them, 38 in `src\Edit.cpp`. Traced, not reproduced: the code-page load path allocates `cbDataWide * 3 + 16` bytes and passes that size as the output capacity, so from about 716 million characters the cast wraps negative and `WideCharToMultiByte` rejects a conversion whose result would fit.
- **State:** done; the user approved all five decisions as recommended. The callers have no harness, so their checks are GUI tests.
- **Caller inventory** (42 live calls: 38 in `src\Edit.cpp`, 2 in `src\Encoding.cpp`, 1 each in `src\Notepad3.cpp` and `src\Styles.cpp`; the four in `src\crypto\crypto.cpp` are commented out). Bounds: `EditLoadFile` refuses files of `INT32_MAX` bytes or more, and `EditSaveFile` forces UTF-8 at that size, so load and save inputs fit `int`; selections and documents grown by editing on x64 do not.
  - **Output capacity above `INT_MAX` while the result fits** (reachable with files that load today): the 8-bit, DBCS and ANSI-fallback load in `ConvertToSciCPAndSetText` (`cbDataWide * 3 + 16`, from about 683 MiB of input), the UTF-16 load (`cbData * 3 + 2`, 683 MiB to about 1.6 GiB), the UTF-32 load (from about 1.33 GiB), and the re-encoding of selections of about 683 MiB in `EditTabsToSpaces`, `EditSpacesToTabs` and `EditWrapToColumnEx`.
  - **Input length above `INT_MAX`:** the selection conversions of `EditTabsToSpaces`, `EditSpacesToTabs` and `EditWrapToColumnEx` (the whole document without a selection). From 2^31 the `int` is negative and the call fails; from 2^32 it wraps to a smaller positive length, the call succeeds on a prefix, and the command replaces the whole range with that prefix (data loss). Both directions are reachable only with a document over 2 GiB. `EditConvertText` passes -1 over the whole document. `EditGetClipboardText` truncates the clipboard length with its own `static_cast<int>` before the wrapper.
  - **Callers that mishandle 0** (any failed conversion, not only an oversized one): `EditTabsToSpaces`, `EditSpacesToTabs` and `EditWrapToColumnEx` replace the selection or document with empty text (undoable) when the conversion back to the document encoding returns 0; a 0 from the first conversion leaves the loop empty and changes nothing; the UTF-16 load's `CP_ACP` retry is unchecked and two of `ConvertToSciCPAndSetText`'s four call sites (both ANSI-default conversions in `EditLoadFile`) load an empty document without an error; `EditAlignText` inserts the reused line buffer as NUL-terminated text when `cch` becomes -1; `EditConvertText` allocates 0 bytes after a failed size query, reads it with -1, and passes `SIZE_MAX` to `EditSetNewText` after a failed final query (inferred: the document is cleared with its undo history). The other calls use fixed buffers or short ranges and cannot exceed `int`.
  - **Counters that overflow without the wrapper:** `EditTabsToSpaces` counts with `int` (`cchConvW`, `i`, `iTextW`), and its output grows to `cchTextW * nTabWidth`, so an input that fits `int` (about 270 million tabs at width 8) overflows `cchConvW`: undefined behavior, then a write at a negative index. `EditSpacesToTabs` has the same `int` counters, but its output never exceeds its input, so decision 1 covers it; `EditWrapToColumnEx` counts with `DocPosU`.
- **Code points:** a too-small output buffer makes the API fail as a whole (0, `ERROR_INSUFFICIENT_BUFFER`), so clamping the output capacity cannot yield a successful result that ends inside a split UTF-8 sequence or surrogate pair. Unverified: what the API leaves in the buffer on failure (no documentation was read); no caller may use it. A split code point comes only from a cut input length: today's wrap above 2^32, or chunking.
- **Decisions (approved as recommended):**
  1. **Oversized input (recommended: fail).** Return 0 with `ERROR_INVALID_PARAMETER` and assert in Debug; -1 and other negative lengths pass through unchanged. Chunking, the alternative, must cut only at a boundary: UTF-8 input before a lead byte, UTF-16 input not between surrogate halves, DBCS input after a forward scan with `IsDBCSLeadByteEx`; stateful code pages (UTF-7, ISO-2022 `5022x`, `52936`) cannot be chunked at all. That is a second conversion engine for documents over 2 GiB.
  2. **Oversized output capacity (recommended: clamp to `INT_MAX`).** By the point above it cannot split a code point, and it turns the 683 MiB to 2 GiB load failures listed above into successful loads.
  3. **Callers on 0 (recommended: no change to the document).** The selection commands return without replacing the target; the loads report a conversion error instead of an empty document; `EditConvertText` stops before allocating; `EditAlignText` skips the line. Whether the commands show a message is a separate choice; recommended: no new string resource, a status-bar or `InfoBoxLastError` report with the existing error code.
  4. **Disabled chunking code (recommended: delete).** `src\Helpers.h` `#undef`s `WC2MB_EX`/`MB2WC_EX` right before testing them, so the implementations in `src\Helpers.cpp` never compile; one of them carries a `TODO` about code-point splitting. Keep it only if decision 1 picks chunking.
  5. **`EditTabsToSpaces` counters (recommended: widen to `ptrdiff_t`).** The alternative is rejecting inputs whose `cchTextW * nTabWidth` exceeds `INT_MAX`; with widened counters an oversized result reaches the clamped output conversion, fails there, and decision 3 leaves the document unchanged.
- **Order:** the wrapper check and clamp with harness cases first; then the callers by group (selection commands, loads, `EditConvertText`, `EditAlignText`), each with a fault-injected 0 in the harness where one exists (`TestEdit`, `TestNotepad3` extractions) and a GUI check otherwise. The loads group edits the UTF-16 branch of `EditLoadFile`, which also holds the migration plan's open point on its unchecked `AllocMem`: do both in one batch. Its header comment on `ConvertToSciCPAndSetText` says a failure sets `*ppData` to NULL; the code leaves it untouched, as the comment inside the function says.
- **Out of scope:** the 42 direct `MultiByteToWideChar`/`WideCharToMultiByte` calls in `src\Edit.cpp` with `int` lengths (for example `EditGetSelectedText`); they need their own inventory.
- **Done when:** both wrappers have the check and the clamp with harness cases for an oversized input and an oversized capacity, every caller listed under "mishandle 0" leaves the document unchanged or reports an error on 0, `EditTabsToSpaces` cannot overflow its counters, and the decisions are recorded here.

### 14. Designated initializers

- **Scope:** a coding-convention line: new and touched code initializes a Win32 structure as `T x = { .cbSize = sizeof(T), .hwnd = hwnd };` where the members are known at the definition. Members must appear in declaration order. No sweep of the 123 `= { 0 }` sites, no clang-tidy enforcement.
- **Done when:** the convention is in `agent-trail\architecture\codebase-and-conventions.md`.

### 15. MiniPath

- **Scope:** a separate plan, written after a read-only inventory in the style of the migration plan's stage 1.
- **Evidence and plan:** [MiniPath C++ migration](cpp-migration-minipath.md), with the inventory, six decisions and the phases.
- **Caution:** MiniPath has no harness, so each batch depends on the user's GUI testing. Long-path support is a behavior change and needs approval.
- **Done when:** the inventory and the plan exist and the user has approved the plan's scope.

### 17. One comparison rule per intent

- **Scope:** finish the switch from linguistic to ordinal identifier comparisons (`395b922ae`) by replacing the leftovers below, and record the rule in the coding conventions. Added after the triage of items 1 to 16, at the user's request.
- **Rule:**

  | Intent | Use | Not |
  |---|---|---|
  | Identity, case-sensitive (keys, change detection) | `==`, `starts_with`, `ends_with` on `std::wstring` or `std::wstring_view`; `wcscmp` for two C strings | `StrCmpW`, `lstrcmp`: linguistic, they ignore soft hyphens and equate composed with decomposed text |
  | Identifier, case-insensitive (extensions, names, switches) | `StrEqualsOrdinalI`, `StrStartsWithOrdinalI` (`src\Helpers.h`) | `StrCmpI*`, `lstrcmpi`, `_wcsicmp`, `towupper` |
  | Order shown to the user (sorted lines and lists) | `StrCompareLinguistic` (`src\Helpers.h`): `CompareStringEx` with the locale of the selected Notepad3 language | `wcscoll`, `StrCmpIW`, `StrCmpLogicalW`, `lstrcmpi` |

  The standard library covers only the first row: it has no usable case-insensitive Unicode comparison (`std::towlower` works per code unit in the C runtime locale), and `std::collate` is `wcscoll` behind the locale machinery. A `std::wstring_view` must not be built from a NULL pointer.
- **Ordinal part: done** (see the [done log](cpp-migration-done.md)). Identifiers use `StrEqualsOrdinalI`/`StrStartsWithOrdinalI` and a `std::wstring_view` overload of `StrEqualsOrdinalI`; PathLib uses its own `_ComparePathTextOrdinal`/`_PathTextEqualOrdinal`; ASCII keywords in document bytes use `StrEqualsAsciiI` (`src\Helpers.h`), case-sensitive narrow tests `strcmp`/`strncmp`. Kept: the two calls inside PathLib's primitives and the one in `src\DarkMode\DarkMode.cpp`, which does not include `Helpers.h`. A `std::wstring_view` overload of `StrStartsWithOrdinalI` had no caller and was not added.
- **Linguistic part: done** (user decision: the lexer list, logical mode and encoding list follow the selected language). `StrCompareLinguistic(s1, s2, flags)` (`src\Helpers.h`) calls `CompareStringEx` with `Globals.CurrentLngLocaleName`: Sort Lines with `SORT_STRINGSORT` (plus `NORM_IGNORECASE`), logical mode with `SORT_DIGITSASNUMBERS | NORM_IGNORECASE`, the lexer and encoding lists with `NORM_IGNORECASE`. Measured before replacing (81 to 111 samples, all 26 UI languages): `wcscoll`/`_wcsicoll` equal the `SORT_STRINGSORT` calls in every language and `_wsetlocale` accepts all 26; `StrCmpIW` equals word sort and `StrCmpLogicalW` equals `SORT_DIGITSASNUMBERS | NORM_IGNORECASE` in the user locale. The case-insensitive lexicographical duplicate test, unreachable from the dialog, is ordinal.
- **Leftovers:**
  - Autocomplete list, done in code, GUI check open: Scintilla sorts it (`SC_ORDER_PERFORMSORT`) and `_InsertAutoCWord` in `src\Edit.cpp` only drops exact duplicates, so the order and `AutoComplete::Select` share one comparison. Entries are ordered by ASCII upper-case bytes after the typed root. Known limitation, concluded from the code: a root that differs from a document word only in non-ASCII case (`Ä` against `ähnlich`) gets no popup, since the document search folds Unicode case and Scintilla's list search folds ASCII only; closing it needs a vendored patch.
- **Out of scope:** the directory lists sort through the Shell's `IShellFolder::CompareIDs`, and `_wsetlocale(LC_ALL, ...)` stays, because it also governs number formatting and expression parsing.
- **Trade-off, recorded:** Sort Lines orders document text, whose language need not be the UI language; the Windows convention would be the user locale. The selected language is kept because it is what Sort Lines did through the C runtime locale and gives one rule for the whole application.
- **Done when:** the autocomplete list order has passed its GUI check; the rule is in `agent-trail\architecture\codebase-and-conventions.md`. MiniPath's `lstrcmp`/`lstrcmpi` calls follow with item 15.

## Follow-ups from the clang-tidy report

Small, independent of the items above, and unowned until scheduled:

All done: the unread findings, the resampler offsets, the value parameter, the branch clones (read, no copy-paste error) and the ranges (fixed, both checks enforced). The [done log](cpp-migration-done.md) records which findings were dismissed.

## Decided against

- **C++23 (deferred):** toolset 14.52 has `/std:c++23`, 14.50 does not, and the CI compiler was not checked. No accepted item needs it. Reopen only when one does; then compile all configurations, including the vendored TinyExpr++, uchardet and SimpleIni in the same projects, and run the idiom gate with the switch.
- **Item 11, number parsing (deferred):** 15 `scanf`-family and 17 `wcsto*`/`_wtoi`/`StrToIntEx` calls follow four different contracts, but `std::from_chars` has no `wchar_t` overload and INI and command-line parsing are compatibility surfaces. Characterize it with the migration plan's configuration and INI open points, not as its own batch.
- **Item 12, settings table (rejected):** an audit found no drift between `LoadSettings()` and `_SaveSettings()` in the `[Settings]` section, and the load and save orders differ for 82 of the 107 common settings, so a single table would need two orders or would change the written key order. `Test-SettingsDrift.ps1` guards against drift instead. Not examined: `MultiEdgeLines` and `ToolbarButtons` are read with `IniSectionGetStringNoQuotes` and written with `IniSectionSetString`.
- **Item 13, formatting (rejected):** `std::format` pulls formatting and locale code into the statically linked executable, and localized format strings from resources would need `std::vformat`, which throws on a bad format string. An array-reference overload that drops the `COUNTOF` argument would add a second calling style for cosmetics. The 247 `StringCchPrintf*` calls stay.
- **Narrowed out of accepted items:** a sweep of the 59 buffer sites (item 1), `std::shared_ptr`, `std::jthread` and `std::stop_token` for the workers (item 2), flag enumerations as `enum class` (item 3), a sweep of the 156 `UNREFERENCED_PARAMETER` lines (item 8), `std::optional` or `std::expected` returns for pure producers (item 9), and `std::span` in existing signatures (item 10).
- **Smart pointers (inventoried after the triage, done where accepted):** the coding conventions hold the rule for function-local heap buffers and the `HeapMemPtr` alias, and the [done log](cpp-migration-done.md) the converted functions. Rejected: a `std::unique_ptr` wrapper for file handles (`EditLoadFile` closes its handle at 6 sites, but has no harness and must close before its decoding stages), for the temporary `MRULIST` in `MRU_MergeSave` and for `DLDATA` (two release sites and one); a COM smart pointer (61 of 63 interface variables have a single `Release()`); RAII for GDI objects (dialog-lifetime handles released in several messages, and `EditPrint`'s order against the device context); and `std::shared_ptr` anywhere (`FileWatchRun` and `ListIconTask` cross a `void*` boundary at `_beginthreadex` and `SetWindowSubclass`, and their manual counts are harness-tested).
- **Never proposed, with reasons:** `std::chrono` (nine tick-count sites that feed Win32 timers or file names), `std::source_location` in `DiagLog` (embeds names in the Release executable), wrappers for the 727 `reinterpret_cast`s (the Win32 API requires the conversions), `std::size` for the 1385 `COUNTOF`s (`ARRAYSIZE` already rejects a pointer in C++), and a ranges sweep.
- **Stays with the migration plan:** `std::wstring_view` text parameters, remaining legacy string code, wide-string API consistency, the custom `StringCch` helpers and the allocation strategy. Its earlier decisions also stand: no modules, PathLib instead of `std::filesystem` paths, RAII only for function-local heap buffers with several exits, `/EHs`, RTTI, the `EDITLEXER` flexible array member, `SciCall.h`, and fatal out-of-memory handling.

## Reference: clang-tidy report

Historical: the table is a snapshot of `0dd8f4c4a`, taken before `2f57cc3c3` converted 130 `#define` constants and applied const-correctness, so the macro and enumeration rows are too high; run the report again before sizing a batch from it. It also ran without `--system-headers`, so every check, not only the memory checks of item 4, may have missed findings inside Windows SDK macros.

Run once at `0dd8f4c4a` with the flags of `Test-CppIdioms.ps1` and `bugprone-*`, `performance-*`, `modernize-use-starts-ends-with`, `modernize-use-ranges`, `modernize-use-designated-initializers`, `modernize-macro-to-enum`, `readability-use-anyofallof`, `cppcoreguidelines-macro-usage` and `modernize-use-nodiscard`: 166 runs, no compile error, 3285 unique findings, none in a vendored file. `resource.h` is included in the counts.
| Findings | Check | Mostly in | Disposition |
|---|---|---|---|
| 808 | `cppcoreguidelines-macro-usage` | `TypeDefs.h` 120, `resource.h` 94, `Helpers.h` 90, `EncodingDetection.cpp` 90 | Counts value macros too; never enforce |
| 692 | `modernize-use-designated-initializers` | `Notepad3.cpp` 140, `Styles.cpp` 123, `Dialogs.cpp` 90 | Item 14; never enforce |
| 417 | `bugprone-reserved-identifier` | `Notepad3.cpp` 139, `PathLib.cpp` 44 | The `_Name` convention for file-local functions; ignore |
| 309 | `performance-no-int-to-ptr` | `Dialogs.cpp` 98 | `LPARAM` and window-data casts; ignore |
| 266 | `bugprone-easily-swappable-parameters` | `Dialogs.cpp` 58, `Notepad3.cpp` 50 | Ignore |
| 260 | `modernize-macro-to-enum` | `TypeDefs.h` 66, `resource.h` 52, `Encoding.h` 23, `Notepad3.h` 23 | Value macros; the migration plan's territory |
| 231 | `bugprone-narrowing-conversions` | `Edit.cpp` 92, `Dialogs.cpp` 39 | Item 7; `/W4` does not report these |
| 116 | `bugprone-switch-missing-default-case` | `Dialogs.cpp` 40, MiniPath's `Dialogs.cpp` 32 | Message switches; ignore |
| 64 | `performance-enum-size` | `TypeDefs.h` 38 | Item 3 |
| 27 | `bugprone-branch-clone` | `Styles.cpp` 16 | Follow-up |
| 17 | `bugprone-macro-parentheses` | `Config.cpp` 4 | Item 6 |
| 13 | `bugprone-exception-escape` | 11 `noexcept` window, dialog, timer and enumeration procedures, 2 guard destructors in `Notepad3.h` | By design: an escaping exception terminates. Never enforce |
| 9 | `bugprone-implicit-widening-of-multiplication-result` | `Resample.cpp` 8 | Follow-up |
| 6, 1 | `modernize-use-ranges`, `readability-use-anyofallof` | `Edit.cpp` 3 | Follow-up |
| 4 | `modernize-use-nodiscard` | `np3tinyexpr.h`, `EncodingDetection.cpp` | Reports only `const` member functions; does not size item 8 |
| 3 | `bugprone-throwing-static-initialization` | the static SimpleIni objects in both `Config.cpp` files | Relevant to item 5 |
| 1 | `bugprone-suspicious-memory-comparison` | `EditRTF.cpp` | Item 4 |
| 0 | `bugprone-undefined-memory-manipulation`, `modernize-use-starts-ends-with` | | Item 4 |

Read and found benign: the 10 `bugprone-sizeof-expression` findings (`ZeroMemory` sizes), `bugprone-not-null-terminated-result` in `src\Notepad3.cpp` (the terminator is checked on the next line), the two `string_view::data()` calls (the length is passed), and the four widening casts.

## Open point: GUI-test failures against the baseline

Fixes land per batch after the user's decision. `test\test_gui\RunGuiTests.ps1 -Baseline` compares each fixture with the build in `test\test_gui\_baseline_exe`. The README's "Known failures" lists failing checks of product bugs; none is open. The load chain (modeline and tab settings, Mark Occurrences after a document swap), the Windows-1252 fixture defect the file-watch pair (the silent indicator regression, the save prompt for an unreported change), the Select Font foreground in dark mode, the Find status symbols, the stroke-width clamp, the Toggle View toolbar state, the zoom limits, the zoom calltip placement, the dark-mode print default, the administration tool box, `%ENVVAR%` in `%s` web templates and the ARGB colour swap are fixed.

Later migration steps and new fixtures may add baseline problems. Before the final step, decide per failure: fix it in the product, mark it as a test bug and fix the fixture, or accept it; a fix of a bug the baseline has gets a line in `test\test_gui\_baseline_exe\baseline.md` until the baseline exe is replaced.

Manual to-dos: the parts the fixtures cannot automate are listed in [Manual remainders of the automated GUI tests](gui-tests-pending.md#manual-remainders-of-the-automated-gui-tests-testtest_gui); they belong to the same decision and are done before the final step.

Unverified test infrastructure: the runner's timeout and AutoHotkey-dialog kill path through `taskkill`, and the first GitHub Actions run of `ci-smoke` (desktop guards on the hosted runner, `de-DE` language pack in the CI build).

### Proposed bug fixes

Causes read from the code, not yet approved; each fix needs the user's decision. The fixture named first fails until the fix lands (`baseline.md` then lists the check if the baseline has the bug).


Unexplained, not characterized: started from `Bin\Release_x64_v145` (its INI, default Mark Occurrences settings), the build sets the marks (the status bar counts them) but draws no in-text highlight, in the Sombra and the default theme; with "Use bookmarks too" on, the margin arrows and the highlight appear. The bookmark option only redefines `MARKER_NP3_OCCURRENCE` (`src\Styles.cpp`, `IDM_VIEW_MARKOCCUR_BOOKMARKS` in `src\Notepad3.cpp`), and the menu command defines it as `SC_MARK_BACKGROUND` when turned off, the style setup as `SC_MARK_EMPTY`. The baseline exe draws the highlight; whether the current build does with the same copied INI was not settled. Ruled out from the code: the fill in `EditMarkAll` (`src\FindReplace.cpp`; indicator selected once, `IndicatorFillRange` per match) and the `LimitNotifyEvents` guard (`src\Notepad3.h`; event mask, `WM_SETREDRAW`, `InvalidateRect`) behave as on `master`; that INI has no style overrides, so the indicator gets the default `fore:#3399FF; alpha:60; alpha2:60; indic_roundbox` (`Style_SetLexer`, `src\Styles.cpp`); `INDIC_NP3_MARK_OCCURANCE` (`INDICATOR_CONTAINER`) collides with no other indicator. The marker definitions only touch the margin and line background (transparent), so they do not explain the difference either. Settled by the GUI check in `gui-tests-pending.md`.

## Post-plan open points

Grouped by domain. Characterize before changing behavior, and obtain approval for each material change.

### Launch, relaunch and Shell integration

- **Elevated relaunch argument rewriting.** `RelaunchElevated` removes `/u` and `-u` in place and detects the INI-file option (`f`, `f0`, `fo`, `fx` after any run of `/` and `-`) as unquoted whole arguments (`_StripElevationArgument`); the other text keeps its blanks. Accepted (user): an unquoted switch argument or an unquoted file-name part that is exactly `/u` or `-u` is removed (`notes -u draft.txt` loses its `-u`); quoting the name avoids it. Accepted (user): `ExtractFirstArgument` and `_StripElevationArgument` read a backslash before a quote as an escaped quote, as `CommandLineToArgvW` does for a single one; producers quote through `Path_AppendQuotedSpaces`, which emits no trailing backslash before a closing quote. Covering it means filtering only before the parser's file list or mirroring the switch rules of `ParseCmdLnOption`, which then have to be kept in step.
- **Elevated snapshot ownership.** The snapshot reservation, the atomic-save replacement and the child's read and delete are all by path in the user-writable `%TEMP%`, so a same-user process could swap the content between write and load (plausible, needs a runtime check; a handle-based write needs an `EditSaveFile` overload).

### File UI, dialogs and watcher


### Find, regex and URLs

- **Review programmatic find/replace text limits.** Dialog initialization and the selection/clipboard fallback can set combo text derived from directly supplied patterns, which have no new length limit; `CB_LIMITTEXT` does not constrain `WM_SETTEXT`. Characterize oversized values in a safe desktop session and reconcile dialog usability with direct-pattern compatibility before proposing a limit. A freeze through these particular paths has not been reproduced. Kept by decision after layer 5; the GUI check in the layer 5 section decides whether programmatic box text is cut to `FNDRPL_BUFFER`.

### Cross-cutting audits

Layer 9 of the [final step](#final-step-overall-code-review-simplification-and-cross-cutting-audit), after the domain layers, which already touch most of their sites.

- **Deleted most-recent file at start (from the disruptive-error survey).** `AutoLoadMRUFile` with a deleted most-recent file asks to create it at every start; a GUI check of the current behavior comes before a change. `IDS_MUI_SELRECT` has no caller either (it predates the selection-mode beep); the user decides whether it goes.

### Triage: Notepad4 comparison findings

Differences from Notepad4's completed migration and enhancements the stages above do not cover. Triage each item (accept into a stage or track, defer, or reject) before tackling it; each change needs its own approval and focused checks. All items are triaged: `[x]` marks done or ignored items, and every open `[ ]` item is confirmed and scheduled below.

- [x] **Tackle every open item at its scheduled point.** Done: every item below is done or rejected.

- [x] **`/Zc:__cplusplus` missing (independent defect).** Without the switch, MSVC reports `__cplusplus` as `199711L`, so `src\tinyexprcpp\tinyexpr.cpp`'s `__cplusplus >= 202002L` gates disabled the rotate functions and the documented `<<<`/`>>>` operators. Done: the switch is in all `src\Notepad3.vcxproj` configurations and the `test\test_regression\TestTinyExpr.ps1` flags; `TestTinyExpr.cpp` covers `<<<`, `>>>` (32-bit, as `supports_64bit()` is false for `double`) and `bitlrotate8`.
- [x] **`noexcept` on Win32 callbacks.** Done: Notepad3's and MiniPath's window, dialog, subclass and hook procedures, timer, enumeration and sort callbacks, thread entries, the `EM_STREAMIN` and DDE callbacks are `noexcept`, as in Notepad4, so an escaping exception calls `std::terminate` instead of unwinding through foreign frames. Both `ThemedDialogBoxParam` (and Notepad3's `CreateThemedDialogParam`) take a `noexcept` `ThemedDlgProc`, so a dialog procedure without it does not compile. Not marked: COM methods (they return an `HRESULT`), `wWinMain`, and the `DeclareSciCall*` wrappers (user decision).
- [x] **`/EHs` to `/EHsc` after stage 8.** Ignored: `/EHs` stays correct for any remaining `extern "C"` path, while `/EHsc` saves only unwind data for those calls and makes an exception through one undefined (`SyncCThrow`, `src\Notepad3.vcxproj:261`).
- [x] **Standard C++ for `EDITLEXER`.** Ignored: MSVC and clang-cl, the only compilers Notepad3 targets, accept the flexible array member; converting every lexer definition gains no behavior. `Styles[]` in `src\StyleLexers\EditLexer.h:46` is a flexible array member, an MSVC extension in C++ (warning C4200 is suppressed at `:36`). Notepad4 uses a reference to an array of unknown bound (`..\Notepad4\src\EditLexer.h:115`). Not a clang-cl blocker: clang-cl compiled the lexers without a diagnostic for it.
- [x] **clang-cl compile check.** Notepad4 builds with clang-cl and llvm-mingw. Done once: isolated Release x64 `ClCompile` of `src\Notepad3.vcxproj` with `/p:PlatformToolset=ClangCL` and `_CL_=-Wno-error -Wno-unused-command-line-argument` (clang-cl ignores `/GT`, which `/WX` turns into an error). Adding it to the regular builds is new tooling and needs approval. Follow-ups:
  - [x] **Two compile errors.** Done: `FileWatching` is value-initialized with `{}`, and the dotted `VERSION_*` strings in `src\Version.h` no longer token-paste `v` to the version number.
  - [x] **Small warnings.** Done: unused and set-but-unused variables removed, the `const` qualifiers on return types dropped (`src\SciCall.h`, `src\Encoding.h`), `&&` within `||` parenthesized, and a `default` added to the `RSZ_*` switch. One was a bug: the lines-selected status field ignored a change to multi-selection (`s_bIsMultiSelection` was set but never compared); it refreshes now.
  - [x] **Sign-compare and missing-braces warnings.** Done: 89 index loops over `COUNTOF` arrays are range-based `for` loops; the other `-Wsign-compare` sites use `size_t` indices or a `size_t` cast that keeps negative values out of range; the 12 `-Wmissing-braces` initializers use `= {}`.
  - [x] **Remaining warnings** (182 unique). Ignored: the 169 `-Wmissing-field-initializers` come from `= { 0 }`, which is valid zero-initialization; MSVC does not warn, and changing 169 sites would collide with the parallel migration work. The always-false `length > max_size()` checks on a `DWORD` (`_GetDefaultBrowserClass` and `_ExpandWebTemplateEnvironment` in `src\Notepad3.cpp`, always false on x64 only) are confirmed as part of the out-of-memory plan. The comma (`UnlockResource` macro), trigraph (`<???>` in `src\Edit.cpp`) and vendored hits (`rijndael-api-fst.c`, DarkMode's function cast) need no change.
- [x] **AddressSanitizer for focused harnesses.** Done as a trial: scratch copies of the `TestMuiLanguage`, `TestHelpers` and `TestPathLib` runners built with `/fsanitize=address /Zi` (x64; the test executables must run inside the vcvars shell, where the ASan runtime DLL is on `PATH`). The `operator new` fault injection (`TestFailNew`/`TestFailNewAt`) works under ASan, and all three passed. ASan found the unknown-locale read past `MUI_LanguageDLLs` in `LoadLanguageResources` (`global-buffer-overflow`), which a plain build cannot detect; it is fixed, and `TestMuiLanguage.cpp` covers the fallback. Follow-up:
  - [x] **ASan option in the runners.** Done: `test\RunTests.ps1 -Sanitize` builds every runner with AddressSanitizer on both architectures. Its first full sweep found the `StrCutIW` read past the terminator (fixed; covered in `TestHelpers.cpp`).
- [x] **Code analysis (`/analyze`).** Done once: isolated Release x64 `ClCompile` with `/p:RunCodeAnalysis=true` (default native rule set); 29 unique defects, reported in the per-unit `*.nativecodeanalysis.xml` files, not the build log. Checked false positives: the use-after-move at `src\FindReplace.cpp:281-282` (the moved-from members are reassigned), and the null dereferences at `src\Notepad3.cpp:15212` and `src\Styles.cpp:922` (null is checked first). Follow-ups:
  - [x] **Unannotated `switch` fallthroughs (C26819).** Done: the intended first-party ones carry `[[fallthrough]];`. Two were not intended: `_HandleDeleteCheck` (`src\Notepad3.cpp`) lacked a `break` after `case '{'`, so with AutoCloseBrackets deleting `{` before `)` also deleted the `)` (fixed; `TestDeleteCheck.cpp` in the `TestNotepad3` runner), and the toolbar custom-draw case fell into `default: break;` (harmless; `break` added). uchardet's (`nsUniversalDetector.cpp`) is vendored.
  - [x] **Resampler guard.** Done: `_resample`'s horizontal guard (`src\Resample.cpp`) continued after a partial allocation failure; it requires all four buffers, as the vertical guard does. `TestResample.cpp` covers it with a size-capped heap.
  - [x] **Remaining hits.** Done: `DisplayHelpDlgLng` (`src\Dialogs.cpp`) builds the help body in a `std::wstring` instead of a 16 KB stack buffer, and `_Win32ErrorFromHResult` (`src\PathLib.cpp`) tests and returns the code explicitly. Checked as benign: `data` in the MRU dialog's `WM_INITDIALOG` (its only caller passes a non-null pointer), `hwndLV` in its `WM_SIZE` (a null window only fails the message) and `hmenu` in `IsCmdEnabled` (`GetMenuState(NULL, …)` returns `0xFFFFFFFF`, read as enabled). TimSort's `_alloca` left with TimSort; uchardet's uninitialized members (vendored) need no first-party change.
- [x] **`STRICT_TYPED_ITEMIDS` with the C-style COM batch.** Done: both projects define it in every configuration, as Notepad4 does; the PIDLs in `Dlapi.h`, `Dlapi.cpp` and MiniPath's `Helpers.cpp` carry their absolute or child kind (`PIDLIST_ABSOLUTE`, `PITEMID_CHILD`).
- [x] **`/GR-` (no RTTI).** Ignored: first-party code has few polymorphic classes (MiniPath's `CDropSource`, the vendored SimpleIni), so the RTTI data is small, and `_HAS_STATIC_RTTI=0` would change the STL configuration for the vendored TinyExpr++ as well. No first-party code uses `dynamic_cast` or `typeid`; the `std::function` uses in `src\tinyexprcpp\tinyexpr.h` need `_HAS_STATIC_RTTI=0`.
- [x] **Close the `ScintillaCall` evaluation.** Done: `src\SciCall.h` stays (user decision, based on the comparison in `agent-trail\architecture\scintilla-api-usage.md`); the deferred evaluation is removed, and stage 9 runs `Build\scripts\check_scicall.py` when the wrappers or the iface change.
- [x] **DLL search-path hardening (outside the migration).** Done for Notepad3, as in Notepad4 (`..\Notepad4\src\Notepad4.cpp:515-520`, `..\Notepad4\build\VisualStudio\Notepad4.vcxproj:172`): `wWinMain` calls `SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32)` first, every link configuration of `src\Notepad3.vcxproj` passes `/DEPENDENTLOADFLAG:0x800`, and `LoadLanguageResources` passes the language container to `LoadMUILibrary` as an absolute path from the application directory, the only relative load. Unverified until a linked build: switching to a DLL language at runtime. MiniPath has the same hardening ([MiniPath plan](cpp-migration-minipath.md#phases), phase M6).
- [x] **`std::filesystem` follow-ups S3, S4 and S5.** From the [`std::filesystem` review](cpp-migration-stage8-assessment.md#stdfilesystem-review). S3 done: `Path_IsSameFileText` (`std::filesystem::equivalent`) lets the normalizing `Path_StrgComparePathText` and the single-instance lookup treat two names of one existing file as the same file; the MRU lookup keeps text comparison. S4 done: `Path_IsRelativePath` is true for drive-relative and root-relative paths, and `Path_AppendText` joins them like `operator/`. S5 rejected: MSVC's `weakly_canonical` resolves a DFS-mapped drive to the physical file server instead of the namespace path that `FILE_NAME_OPENED` gives, and leaves a missing file on a mapped drive unresolved.

## Final step: overall code review, simplification and cross-cutting audit

The migration and this plan touch most first-party units (about 80,000 lines), so the review runs in layers. Scope, layers and order are decided (planning session, user's choices):

- **Open points fold in.** Each layer starts from its [post-plan open points](#post-plan-open-points): characterize them, then review the layer; approved fixes for both land in that layer's batches, so no domain is read twice.
- **Layers, foundations first:** each consumer is reviewed after what it builds on.
  1. **Foundations (done in code; its GUI checks are open):** `src\PathLib.cpp`, `src\Helpers.cpp`/`.h`, `src\Encoding.cpp`, `src\TypeDefs.h`. Left as is: `Path_RelativePathToText` returns an empty path for identical directories where Win32 gives `.` (no caller found to depend on either).
  2. **Configuration and INI (done in code; its GUI checks are open):** `src\Config\Config.cpp`, MRU load and save; open points of "Configuration and INI". The three left (failed redirects, in-place save, MRU limits) went to layer 9 and are done there.
  3. **File I/O and watcher (done in code; its GUI checks are open):** load and save in `src\Edit.cpp`, the file paths of `src\Notepad3.cpp` (`_FileLoad`, `FileSave`, `FileIO`, watcher). Left as is (user's decision): a file whose attribute query fails persistently is not reported, as a failed query is no evidence of a change and a save on that path reports its own error.
  4. **Dialogs (done in code; its GUI checks are open):** `src\Dialogs.cpp`, `src\Dlapi.cpp`; the other open points of "File UI, dialogs and watcher". Closed by characterization: open-directory resolution (a failed canonicalization only changes the queried path, which falls back to Documents) and the directory-list `StrRetToBuf` truncation (its buffer holds the maximum path length). The theme open point moves to layer 6.
  5. **Find, regex and URLs (done in code; its GUI checks are open):** `src\FindReplace.cpp`, the hotspot handlers; open points of "Find, regex and URLs". Closed by characterization: the PCRE2 interface (editor search goes through Scintilla's target search; `RegExFind` has one caller, URL Decode, on the UI thread with valid UTF-8 as `PCRE2_NO_UTF_CHECK` requires) and `FindReplacePrepare`'s shared result (it points to static objects, and callers read only flags after a modal box).
  6. **Styles and lexers (done in code; its GUI checks are open):** `src\Styles.cpp`, `src\StyleLexers`. Closed by characterization: the export half of the theme open point (a failed create fails the INI load, which `Style_Export` reports); its switch half is fixed.
  7. **Startup, window lifecycle and Shell (done in code; its GUI checks are open):** the rest of `src\Notepad3.cpp`; open points of "Launch, relaunch and Shell integration". Its remaining open points need runtime characterization and stay open.
  8. **MiniPath (done in code; its GUI checks are open):** `minipath\src`.
  9. **Cross-cutting audits (batches A and B done in code: fixes, failure reports, dark-mode helper; the shared INI module `src\Config\IniFile.cpp`; next: batch C, the modern C++ idioms, C1 to C4 done in code, batch C complete; the three INI open points done: in-place save with reserve and restore, load-only redirecting INI, `MRU_Save` all or nothing)** over the reviewed code, each concern separately: error and diagnostic handling (with "Audit disruptive error handling" and the three INI open points marked layer 9), exception policy, memory allocation, string and path contracts (with the two string entries), threading and reentry, security-sensitive boundaries, test coverage, simplification across layers (helpers duplicated between domains, parallel ways to do the same thing that per-layer reviews cannot see). A cross-cutting issue a domain layer finds (one cause or pattern across several layers) is recorded here, with the layer and sites that found it, and fixed in this layer.
- **Per layer:** Claude reviews at high effort and reports verified findings ranked by severity, with the simplification candidates (duplicate helpers, dead bridges and shims, redundant copies) listed separately; no subagents. The user approves which to fix; fixes follow the batch workflow.
- **Gate:** each layer needs focused tests and the user's approval of findings before behavior changes.
