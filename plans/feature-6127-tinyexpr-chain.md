# Feature #6127: chained `=?` calculations (single `=` ends the previous result)

Self-contained implementation plan; written 2026-12-19 in a planning-only session. Nothing is implemented yet.

## Context

- Issue: rizonesoft/Notepad3#6127 (open, by King-of-Kings-980), "Chained calculations via =? no longer work since TinyExpr++ switch (single = parsed as comparison)". Follow-up of #5910 (closed; maintainer answer: "intentional new behavior").
- Users type `1+2=?` → `1+2=3`, then append `*2=?` and expect `1+2=3*2=6`. Since the switch from TinyExpr to TinyExpr++, the vendored lexer maps a lone `=` to `te_equal` (`src/tinyexprcpp/tinyexpr.cpp:2639-2643`), so the whole line parses as `(1+2)==(3*2)` and the result is `false` (older builds showed `0`). Old TinyExpr failed at `=`, and Notepad3's scan moved on to `3*2`.
- Workaround today: insert a blank after the first result (`1+2=3 *2=?`), which breaks typing flow.
- Reporter's options: (preferred) a single `=` ends the previous result inside `=?` evaluation, `==` stays the comparison; (alternative) INI key `EvalSingleEqualIsComparison`.
- **Decision (user, 2026-12-19):** implement the preferred option as the default, **without an INI key**. Inside the `=?` / `=`+Enter evaluation, a lone `=` at parenthesis depth 0 is a chain boundary; `==`, `!=`, `<=`, `>=` stay operators. Status-bar evaluation of a selection keeps comparison semantics (the user selected the whole text deliberately).
- Accepted behavior change: `1=1=?` gives `1` (was `true`), `1+1=2=?` gives `2` (was `true`). Comparisons in `=?` need `==`, which the user docs already recommend.

## How the trigger works today (facts needed to implement)

- `_EvalTinyExpr(bool qmark)` in `src/Notepad3.cpp` (~line 3269) runs on `?` typed after `=` (qmark) or on Enter after a trailing `=`; gated by `Settings.EvalTinyExprOnSelection`.
- It copies the current line up to the caret, cuts it before the trigger `=` (`lineBuf[iLnCaretPos - (posSelStart - posBefore)] = '\0'`), converts it to codepage 1252 (`np3::tinyexpr::codepage`, `#` = `np3::tinyexpr::invalid_character` for unmappable chars), deletes currency chars (`StrDelChrA(lineBuf, chr_currency)`), skips leading blanks.
- Loop: `np3::tinyexpr::evaluate(p)` from the current position; on error advance `p` until `np3::tinyexpr::is_expression_start(p)` (`src/tinyexprcpp/np3tinyexpr.h`; `=` counts as a start only as `==`). The **first** successful parse wins, scanning left to right; that is why the full line `1+2=3*2` wins. (The #5910 maintainer comment says "scanned right-to-left"; the code scans left to right. Either way the full line is a valid comparison, so a boundary rule is needed.)
- On success only the `?` (nothing, for Enter) is replaced by `TinyExprToStringA(...)` output; the LHS text stays, so chaining keeps the whole history on the line.
- Wrapper rules (`agent-trail/domain/tinyexpr-wrapper.md`): callers use `np3tinyexpr.h` only; never edit vendored `tinyexpr.cpp/.h` for Notepad3 behavior; `te_cif_preprocess()` must preserve length; interface functions are `noexcept` and never let exceptions escape (`std::bad_alloc` → `std::terminate`).
- Other `evaluate`/`compile` callers (must stay unaffected): status-bar selection (`Notepad3.cpp` ~12337) and `_InterpMultiSelectionTinyExpr`, `Notepad3.cpp` ~12021, `Edit.cpp` `EditModifyNumber` (~2879), `EditModifyLinesDlg` (~3600), Go To (~6703), `Dialogs.cpp` autosave interval (~4639), `Styles.cpp` dark-mode contrast (~4992).

## Brainstorm: options considered

| Option | Verdict |
|---|---|
| A. Boundary only in `_EvalTinyExpr`, via a wrapper helper | **Chosen.** Smallest blast radius, unit-testable, matches pre-TinyExpr++ behavior. |
| B. INI key (opt-in or opt-out) | Rejected by user: no new setting. Revisit only if users complain about `1=1=?`. |
| C. Patch the vendored lexer to reject lone `=` | Rejected: wrapper rule forbids vendored edits; changes every caller and the library's documented semantics. |
| D. Rewrite lone `=` in `te_cif_preprocess()` (e.g. to a blank or `;`) | Rejected: global, affects status bar / Go To / line numbering; length-preserving but semantics-changing for all callers. |
| E. Try the segment after the last `=` first, fall back to the whole line | Rejected: an invalid segment would silently return a comparison of something else; unpredictable. |
| F. Apply the boundary to status-bar selection too | Rejected: a selection is explicit; `1+1=2` selected should still show the comparison. |
| G. Decline (keep #5910 stance) | Rejected by user. |
| H. A TinyExpr++ compile option or runtime setting | None exists. Vendored 1.2.0 is the latest release (2026-09-13; upstream master checked 2026-12-19). Lone `=` → `te_equal` is unconditional in the tokenizer. Compile options: `TE_FLOAT`, `TE_LONG_DOUBLE`, `TE_BITWISE_OPERATORS`, `TE_BRACKETS_AS_PARENS`, `TE_POW_FROM_RIGHT`, `TE_NO_BOOKKEEPING`, `TE_RAND_SEED`, `TE_RAND_SEED_TIME`, `TE_MAX_DEPTH`; Notepad3 defines none of them. Runtime setters cover only the decimal and list separators, constants, variables/functions and an unknown-symbol resolver. None changes `=`, and all of them are global to every caller. |

## Implementation

### 1. Helper in the wrapper (choke point, unit-testable)

`src/tinyexprcpp/np3tinyexpr.h` (declaration) / `np3tinyexpr.cpp` (definition), inside `namespace np3::tinyexpr`:

```cpp
// Start of the last chained segment: just past the last lone '=' at parenthesis depth 0, else `text`.
const char* chain_segment_start(const char* text) noexcept;
```

Scan rules (raw text, single forward pass, remember the last boundary):
- Skip `"..."` string literals (no escapes; next `"` ends them, same rule as `te_strip_outer_parens`).
- Track `(` / `)` depth, clamped at 0 (unbalanced `)` in leading prose must not hide later boundaries). Boundaries only at depth 0, so `if(a=b,1,2)=?` keeps its comparison.
- A `=` is lone if the previous char is not one of `= ! < >` and the next char is not `=`. So `==`, `!=`, `<=`, `>=` never form boundaries; `<>` contains no `=`; `=>` is not a TinyExpr++ operator, so its `=` is lone.
- Null input returns null; no allocation, so trivially `noexcept`.

Notes:
- Scan raw text, not `te_cif_preprocess()` output: preprocess blanks a `//` comment to line end, which would hide a boundary in `note // 1+2=3*2=?`; raw scan also avoids an allocation. Cost: an `=` inside `/* ... */` counts as a boundary; rare in an inline calculation line, accepted.
- A leading `=` (spreadsheet prefix) becomes a boundary at position 0 → same result as today's preprocess stripping.

### 2. Use it in `_EvalTinyExpr`

`src/Notepad3.cpp`, replace the start pointer after canonicalization (`const char *p = lineBuf; while (IsBlankCharA(*p)) ++p;`) with:

```cpp
const char *p = np3::tinyexpr::chain_segment_start(lineBuf);
while (IsBlankCharA(*p)) {
    ++p;
}
```

Keep the existing forward-skip loop unchanged on the segment, so prose inside the segment still works (`x=Total 3*2=?` → segment `Total 3*2` → skips to `3*2`). No fallback to the whole line when the segment fails (option E).

Target behavior:

| Line before trigger | Today | After |
|---|---|---|
| `1+2=3*2=?` | `false` | `6` |
| `1+1=2+2=?` | `false` | `4` |
| `1=1=?` | `true` | `1` |
| `1==1=?` | `true` | `true` |
| `5<=5=?`, `1!=2=?`, `1<>2=?` | `true` | `true` |
| `if(1=1,5,6)=?` | `5` | `5` (depth 1) |
| `(1+2)=3*2=?` | `false` | `6` |
| `=SUM(1,2)=?` | `3` | `3` |
| `Total=3*2=?` | `6` | `6` |
| `1+2=-3*2=?` | `false` | `-6` |

Enter trigger (`1+2=3*2=` then Enter) goes through the same function (`qmark == false`), so it is covered.

### 3. Not changed

- Status-bar selection evaluation, `_InterpMultiSelectionTinyExpr`, Go To, `EditModifyNumber`, `EditModifyLinesDlg`, autosave interval, `Styles.cpp`.
- Vendored `src/tinyexprcpp/tinyexpr.cpp` / `tinyexpr.h`.
- No INI key, no `Settings` field (no `Test-SettingsDrift.ps1` needed).

## Tests

`test/test_unit/tinyexpr/TestTinyExpr.cpp` (Catch2, tag `[tinyexpr]`; the target already compiles `np3tinyexpr.cpp`, see `test/test_unit/CMakeLists.txt` ~line 82). Add one `TEST_CASE("A chained line evaluates the segment after the last lone '='", "[tinyexpr]")`, styled like the existing `is_expression_start` case; check the offset `chain_segment_start(s) - s`:
- no `=` → 0; `1+2=3*2` → 4; two boundaries `1=2=3` → 4;
- `1==1`, `1!=2`, `5<=5`, `5>=5` → 0;
- `if(1=1,5,6)` → 0; `(1+2)=3` → 6;
- `"a=b"` → 0; leading `=1` → 1; unbalanced `)1=2` → 3;
- `nullptr` → `nullptr`.

`_EvalTinyExpr` drives Scintilla directly and has no unit coverage; do not add test infrastructure for it.

Manual test file `test/test_files/calculation/tiny_expr.cpp`, section 11 (~lines 198-218): update expected comments `1=1=?` → `1`, `1=2=?` → `2`, `1+1=2+2=?` → `4`, `1+1=2=?` → `2` (with a note "lone '=' separates chained results"), and add a "chained results" block: `1+2=3*2=?  // 6`, `(1+2)=3*2=?  // 6`, `if(1=1,5,6)=?  // 5`, `1+2=-3*2=?  // -6`.

## Documentation

- `readme/tinyexprcpp/TinyExprPP.md` ~lines 151-165 (note "a single `=` inside an expression means equality"): rewrite it so it says that in `=?` / Enter evaluation a lone top-level `=` separates chained results (`1+2=3*2=?` → `6`), comparisons there need `==`, and a selection shown in the status bar still reads a lone `=` as equality. Optionally add `1+2=3*2=?` to the section 1 examples (~lines 7-19).
- `agent-trail/domain/tinyexpr-wrapper.md`: one row for `chain_segment_start` in the interface table; in "Callers", state that `_EvalTinyExpr` evaluates only the segment after the last lone top-level `=`. Then run `pwsh -NoProfile -File Build\scripts\Test-Docs.ps1`.

## Verification

1. Build and run the `tinyexpr` unit suite per `test/test_unit/README.md` (x64 and x86).
2. `pwsh -NoProfile -File Build\scripts\Test-CppIdioms.ps1`.
3. `pwsh -NoProfile -File Build\scripts\Test-Docs.ps1`.
4. Release x64 application build (compile-only is not enough).
5. Manual GUI check by the user (add to `plans/gui-tests-pending.md`): open `test/test_files/calculation/tiny_expr.cpp`, run section 11 and the chained block with `?` and with Enter; type `1+2=?` then `*2=?` live; select `1+2=3*2` and confirm the status bar still shows `false`.

## Follow-up after merge

- Reply on #6127 (user posts): chaining restored by default; use `==` for comparisons in `=?`; status-bar selection unchanged; reference #5910.

## Review angles (checked 2026-12-19)

- **Chaining from formatted results:** `TinyExprToStringA` (`src/Notepad3.cpp` ~835) writes `true`/`false` for logical results, `0x…` or `0b…` in hex/binary output mode, `%.21g` for integers. All of them parse again as a segment: `true`/`false` are built-in functions, hex is native, binary goes through `te_cif_preprocess`. So `1<2=true*2=?` gives `2`, and in hex mode `3=0x3*2=?` gives `0x6`.
- **Comma-decimal locales:** the list separator becomes `;` and `=` plays no part in it, so the boundary rule doesn't depend on the locale.
- **`:=` or `=>` written as prose:** the `=` is lone, so the segment starts after it. That is the intended behavior.
- **Status bar vs. `=?`:** selecting `1+2=3*2` shows `false`, while `=?` on the same text gives `6`. This inconsistency is accepted (a selection is explicit) and must be documented in `TinyExprPP.md`.
- **Out of scope, report only:** the comment on `~5=?` in `test/test_files/calculation/tiny_expr.cpp` (line ~63) says it "requires TE_BITWISE_OPERATORS", but the tokenizer handles `~` whenever `TE_FLOAT` is not defined. Without `TE_BITWISE_OPERATORS`, a single `&` / `|` is logical AND/OR, yet `te_expression_is_logical` only classifies `&&` / `||`, so `1&1=?` shows `1`, not `true`.

## Workflow notes

- AGENTS.md top rule: read-only Git only; the user stages and commits. Provide a commit message (subject + bullets, `Co-Authored-By` line).
- End with a trail harvest (recommended items only).
