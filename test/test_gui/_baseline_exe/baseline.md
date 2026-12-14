# Baseline exceptions

`RunGuiTests.ps1 -Baseline` runs each fixture on the current build and on the
`Notepad3.exe` in this folder and compares the checks by name: a check that
fails only in the current build is a regression, one that fails in both is
pre-existing.

List a check here when the baseline build has a bug that the current build
fixes. The baseline result of a listed check is ignored and the current build
must pass it. Replace the exe here when the baseline itself gets the fix, and
remove its lines.

One line per check: `- <fixture> | <check name> | <reason or fixing commit>`.
The check name is the text after `PASS`/`FAIL` up to the first `": "` of the
output line; a trailing `*` matches every check name with that prefix. Lines in
every section below count alike.

## Fixed in the current build

- autocomplete-order | order by upper-case bytes | the baseline lists AL_X first; one comparison rule per intent
- autocomplete-order | no word twice | the baseline lists "alpha" twice; one comparison rule per intent
- ci-smoke | exit with SaveSettings=0 leaves Notepad3_distrib.ini unchanged | the baseline rewrites SaveSettings and the styles on exit with saving off
- error-msgbox-no-checkbox | box layout - no gap where the check box would be | the baseline leaves two blank lines above the buttons of a Yes/No/Cancel box with a hidden check box
- file-watch-modes | message box - switched to a new document | the baseline counts a detected change that is still to be posted as unsaved and asks to save an unmodified buffer on File > New
- mark-occurrences-large | mark occurrences* | the baseline swaps in a new document inside the load's undo transaction, which leaves change notifications off; FileLoadWarningMB=0 does it on every load
- modelines-encoding | vim modeline* | the baseline applies the file variables before it swaps in a new document, which drops them
- modelines-encoding | emacs file variables* | the baseline applies the file variables before it swaps in a new document, which drops them
- run-dialog | env - dialog closes after the launch | the baseline keeps the closing quote of a quoted command in the file name and launches nothing
- run-dialog | command with %ENVVAR% runs | the baseline keeps the closing quote of a quoted command in the file name and launches nothing
- run-dialog | long - dialog closes after the launch | the baseline keeps the closing quote of a quoted command in the file name and launches nothing
- run-dialog | command of 440 characters is read whole | the baseline keeps the closing quote of a quoted command in the file name and launches nothing

## Features the baseline lacks

- web-actions-envvar | web action 1 runs the expanded template | ${SEL} templates
- web-actions-envvar | web action 2 runs the expanded template | ${SEL} templates
