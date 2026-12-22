# Baseline exceptions

`RunGuiTests.ps1 -Baseline` reruns each failed fixture (of a suite, its failed
cases) on the `Notepad3.exe` in this folder and compares the checks by name: a
check that fails only in the current build is a regression, one that fails in
both is pre-existing. Only `-BaselineAll`, which runs every fixture on both
builds, finds the passing `IMPROVED` checks that belong in this list.

List a check here when the baseline build has a bug that the current build
fixes. The baseline result of a listed check is ignored and the current build
must pass it. Replace the exe here when the baseline itself gets the fix, and
remove its lines.

One line per check: `- <fixture> | <check name> | <reason or fixing commit>`.
The check name is the text after `PASS`/`FAIL` up to the first `": "` of the
output line; a trailing `*` matches every check name with that prefix. Lines in
every section below count alike.

## Fixed in the current build

- admin-tool | name on PATH - no website box | the baseline offers the website after every launch, also a successful one
- admin-tool | name in the program directory - no website box | the baseline offers the website after every launch, also a successful one
- autocomplete-order | order by upper-case bytes | the baseline lists AL_X first; one comparison rule per intent
- autocomplete-order | no word twice | the baseline lists "alpha" twice; one comparison rule per intent
- ci-smoke | exit with SaveSettings=0 leaves Notepad3_distrib.ini unchanged | the baseline rewrites SaveSettings and the styles on exit with saving off
- cmdline-line-suffix | at caret file.txt:99999999999 - no window, no dialog | the baseline reads an 11-digit suffix at the caret as a line number and opens file.txt
- cmdline-line-suffix | reuse, at caret file.txt:99999999999 - document unchanged | the baseline reads an 11-digit suffix at the caret as a line number and opens file.txt
- cmdline-line-suffix | reuse, at caret file.txt:12:3 - caret on line 12 | follows from file.txt already loaded by the 11-digit suffix
- cmdline-line-suffix | at caret file.txt:12:3 - caret in column 3 | the baseline drops the column of a `:line:col` suffix at the caret
- cmdline-line-suffix | reuse, at caret file.txt:12:3 - caret in column 3 | the baseline drops the column of a `:line:col` suffix at the caret
- colordef-hotspot | mode 1 - #80112233 opens the dialog with R,G,B | the baseline reads #AARRGGBB as a COLORREF with red and blue swapped and writes the swapped colour back
- colordef-hotspot | mode 1 - OK without a change keeps the text | the baseline reads #AARRGGBB as a COLORREF with red and blue swapped and writes the swapped colour back
- suite-dialogs | customize-schemes-clamp - mark occurrences - size 999 -> stroke 1000 | the baseline clamps the stroke width to 64000; Scintilla ignores widths above 1000
- suite-dialogs | customize-schemes-font - lexer default - colors in the style | the baseline writes the dark-mode contrasted foreground back into the style on a background pick
- suite-dialogs | customize-schemes-font - editor default foreground | the baseline writes the dark-mode contrasted foreground back into the style on a background pick
- dark-mode-print-default | restart dark - print color mode default | the baseline computes the print colour default before dark mode is probed
- error-msgbox-no-checkbox | box layout - no gap where the check box would be | the baseline leaves two blank lines above the buttons of a Yes/No/Cancel box with a hidden check box
- suite-file-watch | file-watch-modes - message box - switched to a new document | the baseline counts a detected change that is still to be posted as unsaved and asks to save an unmodified buffer on File > New
- suite-file-watch | file-watch-recreate - auto-reload - document reloads after delete and re-create | the baseline does not reload a file that is deleted and re-created in auto-reload mode and shows a box instead
- suite-file-watch | file-watch-modes - silent indicator - File New asks nothing | the baseline asks to save an unmodified buffer after a silently kept file change; Yes overwrites the external change
- suite-file-watch | file-watch-recreate - auto-reload - no dialog | follows from the missed reload
- suite-find | find-statusbar - next 1 - status* | the baseline lets every mark-occurrences pass set the find state to not found
- suite-find | find-statusbar - next wraps to the start - status* | the baseline lets every mark-occurrences pass set the find state to not found
- suite-find | find-statusbar - previous wraps to the end - status* | the baseline lets every mark-occurrences pass set the find state to not found
- suite-find | find-statusbar - not found (wrap on) - status* | the baseline lets every mark-occurrences pass set the find state to not found
- suite-find | regex-backward - plain adjacent* | the baseline starts Find Previous one character before the selection and skips a match ending at its start
- suite-find | mark-occurrences-large - mark occurrences* | the baseline swaps in a new document inside the load's undo transaction, which leaves change notifications off; FileLoadWarningMB=0 does it on every load
- menu-toolbar-states | toggle view on - toolbar | the baseline does not refresh the toolbar after Toggle View or Mark Occurrences on/off
- menu-toolbar-states | toggle view - toolbar disabled without mark occurrences | the baseline does not refresh the toolbar after Toggle View or Mark Occurrences on/off
- mru-long-path | exit - Recent Files entry 01 holds the whole path | the baseline cuts a Recent Files path at 4,098 characters
- mru-long-path | restart - dialog entry holds the whole path | follows from the cut path
- mru-long-path | restart - OK opens the entry | follows from the cut path
- mru-long-path | restart - title shows the file name | follows from the cut path
- mru-long-path | restart - text loaded | follows from the cut path
- suite-load | encrypted-load - passphrase, Open dialog canceled - saved encrypted | the baseline drops the encryption when the Open dialog is canceled and saves plain text
- suite-load | encrypted-load - passphrase, Open dialog canceled (reopened) - passphrase prompt | follows from the file saved as plain text
- suite-load | encrypted-load - master key, Open dialog canceled - saved encrypted | the baseline drops the encryption when the Open dialog is canceled and saves plain text
- suite-load | encrypted-load - master key, Open dialog canceled (reopened) - passphrase prompt | follows from the file saved as plain text
- suite-load | encoding-load - BOM-only file - no message box | the baseline shows "Error converting this Unicode file" for an empty UTF-16 file with a BOM
- suite-load | modelines-encoding - vim modeline* | the baseline applies the file variables before it swaps in a new document, which drops them
- suite-load | modelines-encoding - emacs file variables* | the baseline applies the file variables before it swaps in a new document, which drops them
- suite-dialogs | run-dialog - env - dialog closes after the launch | the baseline keeps the closing quote of a quoted command in the file name and launches nothing
- suite-dialogs | run-dialog - command with %ENVVAR% runs | the baseline keeps the closing quote of a quoted command in the file name and launches nothing
- suite-dialogs | run-dialog - long - dialog closes after the launch | the baseline keeps the closing quote of a quoted command in the file name and launches nothing
- suite-dialogs | run-dialog - command of 440 characters is read whole | the baseline keeps the closing quote of a quoted command in the file name and launches nothing
- web-actions-envvar | web action 3 runs the expanded percent template | the baseline formats a %s template with printf before expanding it, so %NP3_GUI_DIR% is an invalid conversion and an error box appears
- web-actions-envvar | no error box | the baseline formats a %s template with printf before expanding it, so %NP3_GUI_DIR% is an invalid conversion and an error box appears
- zoom-tooltip-limits | mode 0 - zoom level stays* | the baseline steps the Scintilla zoom one level past the 10 % and 1000 % limits
- zoom-tooltip-limits | mode 1 - zoom level stays* | the baseline steps the Scintilla zoom one level past the 10 % and 1000 % limits
- zoom-tooltip-limits | mode 2 - zoom level stays* | the baseline steps the Scintilla zoom one level past the 10 % and 1000 % limits
- zoom-tooltip-limits | mode 3 - zoom level stays* | the baseline steps the Scintilla zoom one level past the 10 % and 1000 % limits
- zoom-tooltip-limits | mode 0 at 1000 % - calltip* | the baseline leaves the calltip at Scintilla's text anchor beyond the editor when the margins are wider than the client
- zoom-tooltip-limits | mode 1 at 1000 % - calltip* | the baseline leaves the calltip at Scintilla's text anchor beyond the editor when the margins are wider than the client
- zoom-tooltip-limits | mode 2 at 1000 % - calltip* | the baseline leaves the calltip at Scintilla's text anchor beyond the editor when the margins are wider than the client
- zoom-tooltip-limits | mode 3 at 1000 % - calltip* | the baseline leaves the calltip at Scintilla's text anchor beyond the editor when the margins are wider than the client
- suite-load | binary-extension-warnings - mixed.iso - no warning | the baseline never matches its binary extension list and warns about line endings and indentation
- suite-load | binary-extension-warnings - mixed.pdb - no warning | the baseline never matches its binary extension list and warns about line endings and indentation
- cmdline-scheme-flags | /h - lexer | the baseline ignores the /h and /x scheme flags
- cmdline-scheme-flags | /x - lexer | the baseline ignores the /h and /x scheme flags
- suite-find | find-box-patterns - wildcard *.txt - box after three reopens | the baseline shows the escaped pattern again and escapes it once more on each reopen
- suite-find | find-box-patterns - Ctrl+F3 after a wildcard search finds the literal selection | the baseline searches the selection as a wildcard pattern
- suite-find | replace-statusbar - replace without a match (wrap on) - status* | the baseline lets the dialog's reactivation after the box replace the find state
- suite-dialogs | settings-dialog-limits - long lines - 40 columns shown again | the baseline reads at most 127 characters of a column list
- suite-dialogs | settings-dialog-limits - tab settings* | the baseline stores the tab width and the indentation size unclamped
- suite-editing | codec-commands - base64 decode QUJDQ (no padding) | the baseline drops the last byte of unpadded input
- suite-editing | codec-commands - url encode* | the baseline encodes into a fixed buffer and ends without a result
- suite-editing | codec-commands - url decode* | follows from the failed encode
- suite-editing | sort-lines-invalid-utf8 - saved bytes | the baseline replaces invalid UTF-8 bytes by U+FFFD when it sorts

## Features the baseline lacks

- web-actions-envvar | web action 1 runs the expanded template | ${SEL} templates
- web-actions-envvar | web action 2 runs the expanded template | ${SEL} templates
