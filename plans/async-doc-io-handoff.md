# LAN freeze / asynchronous document I/O handoff

## Resume here

This is an intermediate handoff, not a declaration that the LAN-freeze issue is fixed. Continue the work in larger coherent batches, with focused tests and an updated `plans\impl-audit-concerns.md`. The user wants the full staged document-I/O design, not just autosave.

Read `AGENTS.md`, `agent-trail\index.md`, the relevant maintenance and file-I/O guidance, then `plans\async-document-io.md` and `plans\impl-audit-concerns.md`. The plan records the agreed behavior and remaining stages; the audit records detailed risks and verification limits. Check current code and worktree rather than trusting old line numbers or this handoff. `plans\async-document-io.prompt` is an old draft, not an instruction to perform a separate review.

At handoff, the existing work was staged on `dev_master` atop `3c860d493`; the handoff itself was newly created and unstaged. The user intends an intermediate commit. A fresh workstation must check which commit and files actually arrived; do not assume the staged state or local build outputs transferred. Preserve all work and follow the repository's read-only Git rule.

## Current status

- The earlier watcher and INI-eligibility phase is implemented: watcher observations and atomic/log-rotation decisions use workers, while INI eligibility checks are bounded and automatic settings saves are conservatively gated. Normal-close and session-end handling were added. Simulated failures are not real SMB validation, and actual settings I/O after a successful check can still block.
- **Document load, save, reload, periodic autosave, suspend and shutdown saves remain synchronous in the application.** Production save completion, continuations and worker-based writes are not wired up. Do not equate prototype tests with user-visible responsiveness or claim the issue is fully fixed.
- `DocumentSaveQueue`, `DocumentSaveWorker`, `DocumentSaveCoordinator`, `DocumentSaveNotification` and `DocumentSaveRecovery` are prototypes with focused tests. They provide bounded queueing, an explicitly shared UI-thread write gate, ticket-scoped completion, a notifier and timer-recovery seams. The gate and notifier slot are independent by default; production integration must explicitly share and retain appropriate owners through actual worker exit.
- Document identity/revision tracking and an owned raw Scintilla snapshot with partial input validation exist in `src\Notepad3.cpp` / `src\Notepad3Internal.h`. Capture does not establish a safe production completion: target and operation identity, encryption material, complete output policy, and window lifetime remain unresolved. Snapshot bytes are internal document bytes, not final encoded or encrypted output.
- `EditPrepareFileSave`, `EditEncodeSaveUtf16`, `EditEncodeSaveCodePage`, and `WriteFileXLWithResult` expose partial boundaries. Synchronous saving still performs its existing prompts, encryption and file operations. Test-only workers exercise prepared or converted snapshots, but do not implement a production save.
- The most recent estimate for the **full document-I/O plan** was roughly 75–85% effort remaining; this is subjective and excludes the earlier watcher/INI phase. Stage 1 is in progress; stages 2–6 remain substantially open.

## Decisions and safety constraints

- Users may edit during an in-flight save; a completion may clear dirty state only for the matching document, revision and complete output policy. Save Copy must not clear the current document's dirty state.
- Serialize real application writes, including aliases, Save As/Copy, autosave and relevant legacy/elevation routes. Logical cancellation or a timeout does not mean a blocked write has stopped. Retain its slot and owned resources until the thread actually exits.
- Coalesce automatic saves and at most one latest ordinary Save; prioritize explicit Save. If an explicit save supersedes an autosave and fails, defer that autosave until another edit or explicit retry. Do not silently coalesce different targets or continuations.
- Open/reload results must not overwrite edits made during the read. Normal close waits asynchronously or can be canceled; newer edits require a fresh confirmed save or explicit discard. Shutdown/suspend is best effort, not a guarantee of completion or cancellation.
- If an external conflict is detected before committing, ask before overwriting. If required metadata is unavailable, do not write; offer retry/cancel. Metadata checks are not an atomic compare-and-swap.
- `FileSave`, `FileLoad` and their callers currently expect a final synchronous outcome, sometimes before close, open, tool launch or elevation. `FileSave(FSF_Ask)` may return true when the user chose not to save. Never reinterpret “started” or every true return as a completed durable write; migrate dependent actions to explicit continuations.
- `EditLoadFile` / `EditSaveFile` mix UI, Scintilla, mutable globals, dialogs, conversion, encryption and I/O. Do not move them wholesale to a worker. Snapshot UI inputs and keep prompts and live editor access on the UI thread; audit each helper and allocation's lifetime.

## Immediate continuation

1. Establish a linked application build and smoke test **after the latest legacy-code-page extraction** on the new workstation, using safe isolated outputs and the repository's build/desktop approval rules. The last user-confirmed linked build and smoke test was after the preceding UTF-16 extraction, not this latest change.
2. Read the audit's complete data-integrity and verification sections before selecting the next batch. Resolve the real shared write-gate/notifier lifetime and window/timer routing; operation/target and full output-policy validation; reentrant preprocessing; encoding/encryption boundaries; and legacy/elevation writers before connecting a production asynchronous save.
3. Inventory and migrate synchronous save-dependent continuations and path probes without reporting an in-flight save as successful. Then proceed through ordinary save/autosave, Save As/Copy, load/reload, shutdown/suspend and rollout per the plan. Ask for decisions where busy UX, conflict details or other behavior remain unspecified.
4. Add focused regression cases for each batch, update the audit with verified facts and unverified risks, and run the applicable checks. Do not treat compile-only or test-harness success as a linked application or real SMB result.

Important specific traps already identified:

- The shared write gate is UI-thread-owned, not a cross-thread mutex. Destroying its last owner while a worker is blocked loses serialization. Completion messages are generic wakeups, not save tickets; validate the full ticket and all relevant state.
- A simulated reentrant document switch during EOL preprocessing can let later preprocessing reach the replacement document. The fake does not establish real Scintilla reachability; safe boundaries and lifetime checks are needed before reuse.
- The legacy save path compares code-page numbers with `CPI_UTF7`/`CPI_UTF8` encoding indices. Normal initialization marks UTF-7 as MBCS, suppressing the default-character pointer independently. Whether missing initialization is reachable in the application is unverified; the extraction deliberately preserved existing behavior.
- `WriteFileXLWithResult` reports separate write/flush outcomes, but legacy `WriteFileXL` callers retain their previous success and last-error behavior. The user has not authorized treating that concern as fixed.
- Simulated disconnects did not determine real disconnected SMB/mapped-drive error codes. `Path_QueryAttributesPath` maps `ERROR_PATH_NOT_FOUND` to missing; measure raw and wrapped results on isolated infrastructure before changing its shared contract.

## Verification already performed

- After the legacy conversion extraction, `save,documentsave,editnotify` passed in Debug x64, Debug x86, Release x64 and Debug x64 with AddressSanitizer. These are unit-harness tests using fakes; they do not prove application integration or real SMB behavior. The UTF-7 characterization needed production-like flags because the test encoding table differs from the production table.
- C++ idioms and docs checks passed after that extraction; the docs checker emitted pre-existing warnings. No linked application build or GUI smoke test after that extraction was confirmed.
- Earlier linked builds and smoke tests were user-confirmed at several milestones, most recently after the UTF-16 extraction. File-watch and log-monitor GUI fixtures passed on an earlier Release x64 build. These checks do not establish async document I/O or actual SMB disconnect behavior.
- One earlier Debug x86 combined run reported an empty file after a successful binary UTF-8 save; subsequent focused and combined runs passed. Its cause is unresolved; investigate any recurrence rather than assuming a fixture collision.

Relevant focused commands, subject to the repository's current prerequisites and approval rules:

```powershell
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x64 -Configuration Debug -Suites save,documentsave,editnotify
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x86 -Configuration Debug -Suites save,documentsave,editnotify
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x64 -Configuration Release -Suites save,documentsave,editnotify
pwsh -NoProfile -File test\test_unit\RunUnitTests.ps1 -Architecture x64 -Configuration Debug -Suites save,documentsave,editnotify -Sanitize
pwsh -NoProfile -File Build\scripts\Test-CppIdioms.ps1
pwsh -NoProfile -File Build\scripts\Test-Docs.ps1
```

Use an approved safe desktop for GUI tests and separately controlled infrastructure for real SMB disconnect/reconnect checks. Do not install dependencies, dispatch CI, change Git state or run GUI tests without the approvals required by the current repository instructions.

## Documentation decisions

The user declined prior agent-trail proposals concerning EOL failure-state clearing, invalid UTF-8 replacement on UTF-16 save, `FileSave(FSF_Ask)`, elevation ordering, `WriteFileXL`, canceled conversion leaving an empty file, Save Copy preprocessing, and the UTF-7 fake-table discrepancy. Do not add those proposals to the agent trail without renewed approval. The existing implementation audit may still record these as project risks; keep its verified and unverified claims distinct.
