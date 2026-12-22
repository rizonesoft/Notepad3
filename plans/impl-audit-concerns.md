# Async document I/O: open concerns

Risks and evidence for [async-document-io.md](archive/async-document-io.md) and [ini-file-io.md](ini-file-io.md). The audit of the discarded prototype design is in the Git history of this file.

## Open, not planned

- A file handed over by a second instance is dropped if the request arrives during a wait's first half second, before the dialog disables the window; its line jump and search then run on the current document.
- `EditToggleView`, `Style_SetLexer`, `Style_SetNonPrintCharRepresentations`, `_SetWrapIndentMode` and `SaveAllSettings` change no text but raise `Globals.documentRevision` through `LimitNotifyEvents()`. One of them during a wait (a theme, color or DPI change restyles; the Find/Replace dialog toggles the focused view) counts as an edit: the save leaves the document marked as changed, a save that precedes a close or a load fails, and a load or an automatic reload of a changed document is refused. Only the two mark-occurrences regions use `LimitNotifyEventsKeepText()`.
- An automatic save without memory for a copy of the text falls back to `FileSave(FSF_AutoSave)`, which does not get the caller's `report`: at shutdown its failure shows the warning that the save question replaces. No unit test reaches the fallback.
- The Read-Only command, the web-template launch, the recent-files and Favorites dialogs, dropped files and the startup path query files or normalize paths on the window's thread.
- `EditEnsureConsistentLineEndings` clears `Globals.bDocHasInconsistentEOLs` even if Scintilla fails to convert.
- Invalid UTF-8 becomes U+FFFD in a UTF-16 save, which reports success.
- The legacy conversion compares a code-page number with the encoding indices `CPI_UTF7`/`CPI_UTF8`; normal initialization makes this harmless.
- A UTF-8 document of about 2 GB or more is written unencrypted although encryption is on.
- An autosave of text that its encoding cannot represent asks again on every interval.
- One Debug x86 run once reported an empty file after a successful binary UTF-8 save. Cause unknown; it has not recurred.

## Unverified

- Win32 errors, cancel latency and process exit on a dead SMB share. Only a blocked local pipe is tested: `CancelSynchronousIo` ends its read, and a cancel before the read starts is lost, so it is repeated.
- Time stamps that a network share reports late could look like an external change and cause a needless overwrite question.
- An encrypted save read back by the program: the unit test decrypts with a zero key and does not cover the passphrase and master key; use the GUI fixture `encryption-iv-compat`. The same applies to loading (`DecryptBuffer`), whose passphrase dialog no unit test opens.
