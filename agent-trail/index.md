# Notepad3 Agent Trail

This directory holds repository-specific guidance for contributors and coding agents. [`AGENTS.md`](../AGENTS.md) is the session entry point; use this index to find relevant details without scanning the repository.

Scoped signposts live in [`src\AGENTS.md`](../src/AGENTS.md) and [`src\Config\AGENTS.md`](../src/Config/AGENTS.md). They link to canonical topics rather than importing them all. This tree is agent reference knowledge, separate from human guides in `readme`.

## Layout and loading contract

The checker reads these declarations; change them with the approved layout, not a second folder list in the script.

- Topic folders: `architecture`, `build-and-test`, `domain`, `playbooks`.
- Instruction files: `AGENTS.md`, `src/AGENTS.md`, `src/Config/AGENTS.md`.
- Forbidden adapters: `CLAUDE.md`, `.claude/CLAUDE.md`, `CLAUDE.local.md`.
- Skill roots: `.claude/skills`, `.github/skills`, `.agents/skills`.

Forbidden adapters are checked in each declared instruction scope. The only IDE adapter is [Copilot instructions](../.github/copilot-instructions.md), a pointer to the canonical root, not an import; its restated rules are listed in the [root documentation policy](../AGENTS.md#documentation). No project `CLAUDE.md` adapters are used.

Claude Code must support native `AGENTS.md` loading (v2.1.277 or later, with support enabled). Parent or personal project `CLAUDE.md`/`CLAUDE.local.md` files can suppress the default fallback; check user/managed settings rather than adding project adapters. See the [official loading contract](https://code.claude.com/docs/en/memory.md#agents-md).

After loading-related changes, verify in fresh sessions: Copilot `/instructions`, Claude `/context all` for startup files, then sequential reads in `src` and `src/Config` for on-demand scopes. Check transcripts for retained root rules and duplicate content. Verify `/trail-review` and `/trail-harvest` discovery separately; their wrappers live under `.claude/skills`, with no duplicate wrapper for another client. VS Code skill discovery in that location remains unverified; use the playbook link if unavailable. File existence or this already-loaded session cannot prove runtime loading.

## Writing a page

- Follow the [root documentation policy](../AGENTS.md#documentation) for proposals, evidence, uncertainty, and validation.
- Keep one coherent topic per page, with actionable constraints before background and exact source/test paths or symbols.
- Link canonical guidance instead of copying it; add any new page to the routing table below.
- Put a plain `When to read: <trigger>` line on each page; repeat its trigger verbatim in that page's routing row.
- Mark schematic paths with `<placeholder>` segments or globs so the checker does not mistake examples for literal files. A code span whose first segment is a top-level repository entry is checked as a repository path, so name files that live outside the repository (a parent folder's adapter, for example) in prose.
- The docs checker warns above 8 KB. Split only when it improves retrieval; short pages do not need expansion.

### Verification metadata pilot

See [Verification metadata pilot](playbooks/verification-metadata.md) for metadata rules, checker coverage and limitations.

### Maintenance and pruning

- @RaiKoHoff is the human documentation approver. No CODEOWNERS-based review routing is configured by this policy.
- When a task changes documented behavior, review the affected guidance, not the entire tree. Correct/remove directly affected false claims; propose new knowledge only when useful.
- Quarterly, the approver reviews possibly stale evidence, unresolved observations, and redundant prose. This is a lightweight human review, not an automated rewrite or expansion job.
- Remove demonstrably wrong or duplicated entries. Do not delete a page solely because it is old, short, cold, or absent from a small task sample; rare high-risk invariants can still matter.
- Keep historical plans in place with status labels and off the default task route. Promote observations only with evidence; delete disproven ones. Archival/deletion beyond an approved change needs owner review.
- Benchmark agent runs and advanced code-intelligence/sanitizer setup are deferred and require separate scope/budget approval. No access telemetry or scheduled agent work is introduced.

## Where to look

| If you are changing... | Read |
|---|---|
| Bug fix, small feature, characterization test, focused check, or doc proposal | [Maintenance playbooks](playbooks/maintenance.md) (read only the relevant procedure) |
| Instructions, routing, adapters, skills, or the docs checker | [Review the agent docs](playbooks/docs-review.md) |
| Harvest session insights into the agent trail | [Trail harvest](playbooks/trail-harvest.md) |
| Adding or reviewing agent-trail verification metadata | [Verification metadata pilot](playbooks/verification-metadata.md) |
| Menus, commands, source layout, coding conventions, buffers | [Codebase and conventions](architecture/codebase-and-conventions.md) |
| Heap buffers, Win32 text results, handle and GDI ownership, C linkage, exception boundaries | [Buffers, ownership and boundaries](architecture/buffers-and-boundaries.md) |
| Main source layout, MiniPath, menu dispatch, or bundled external tools | [Source layout and external tools](architecture/source-layout.md) |
| Scintilla message replacements, zoom call-tip positioning, or Scintilla upgrades | [Scintilla API usage](architecture/scintilla-api-usage.md) |
| Build, MSBuild, platforms, Python scripting | [Windows build and test](build-and-test/windows-build-and-test.md) |
| Test scripts, CI, GUI tests, static analysis | [Tests, CI and static analysis](build-and-test/tests-ci-and-analysis.md) |
| Selecting and running native regression runners | [Focused native tests](build-and-test/focused-native-tests.md) |
| Interpreting what a native regression runner covers and does not cover | [Native test coverage](build-and-test/native-test-coverage.md) |
| `Edit.cpp` load/save, atomic save, file watching, Open/MRU dialogs | [File I/O](domain/file-io.md) |
| Any Win32 or `<filesystem>` file/path call on path text | [Long paths and Win32 wrappers](domain/long-paths.md) |
| Comparing, canonicalizing, normalizing or appending path text, or the cached directories | [PathLib path text](domain/pathlib.md) |
| Encoding selection precedence and UCHARDET confidence | [Encoding detection](domain/encoding-detection.md) |
| UTF-8 with NUL bytes, BOM-less UTF-16/32 detection, UTF-32 conversion, or UCHARDET sampling | [Encoding structural checks](domain/encoding-structural-checks.md) |
| Encoding diagnostics, detector regression tests, or coverage boundaries | [Encoding diagnostics and tests](domain/encoding-diagnostics-and-tests.md) |
| Lexers, styles, themes | [Lexer development](domain/lexer-development.md) |
| UI strings, locale resources | [Localization](domain/localization.md) |
| Search/replace, PCRE2, URL hotspots | [Regular expressions](domain/regular-expressions.md) |
| INI settings, persistence | [Configuration and INI](domain/configuration-and-ini.md) |
| Dark mode, rendering, theme-change redraw | [Dark mode and rendering](domain/ui-rendering.md) |
| Startup, activation, AppID, new-window reuse | [Startup and window lifecycle](domain/startup-and-window-lifecycle.md) |
| Expression evaluation (`=?`, Go To, line numbering), `np3tinyexpr` | [TinyExpr++ wrapper](domain/tinyexpr-wrapper.md) |
| Unverified findings / what would verify them | [Open questions](open-questions.md) |
