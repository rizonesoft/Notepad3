# Async document I/O: open concerns

Risks and evidence for [async-document-io.md](async-document-io.md). The audit of the discarded prototype design is in the Git history of this file.

## Open, handled by a later step

- **Load and reload** (step 3) read on the window's thread. `FileLoad` calls `ResetEncryption` before the Open dialog and the target queries, so a canceled Open leaves an encrypted document without its key (`TestFileCommands.cpp`: "A non-reload resets encryption before Open has resolved its target").
- **Shutdown and suspend** (step 4) write on the window's thread without a time limit; only the wait for a running autosave is bounded.
- **After a save** (step 4) path normalization (Save As), the recent-documents call, the exclusive lock and the elevated relaunch's queries still run on the window's thread.

## Open, not planned

- `EditEnsureConsistentLineEndings` clears `Globals.bDocHasInconsistentEOLs` even if Scintilla fails to convert.
- Invalid UTF-8 becomes U+FFFD in a UTF-16 save, which reports success.
- The legacy conversion compares a code-page number with the encoding indices `CPI_UTF7`/`CPI_UTF8`; normal initialization makes this harmless.
- A UTF-8 document of about 2 GB or more is written unencrypted although encryption is on.
- An autosave of text that its encoding cannot represent asks again on every interval.
- One Debug x86 run once reported an empty file after a successful binary UTF-8 save. Cause unknown; it has not recurred.

## Unverified

- Win32 errors, cancel latency and process exit on a dead SMB share. Only a blocked local pipe is tested: `CancelSynchronousIo` ends its read, and a cancel before the read starts is lost, so it is repeated.
- Time stamps that a network share reports late could look like an external change and cause a needless overwrite question.
- An encrypted save read back by the program: the unit test decrypts with a zero key and does not cover the passphrase and master key; use the GUI fixture `encryption-iv-compat`.
