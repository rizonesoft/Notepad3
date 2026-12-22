# Native Test Coverage

When to read: Interpreting what a native test suite covers and does not cover

Commands, runner selection and safety boundaries: [Focused native tests](focused-native-tests.md).

Every suite links production code with faked neighbours. None exercises visible dialogs, real Scintilla rendering or a linked Notepad3 build. The limits that are easy to over-read:

| Suite | Not covered |
|---|---|
| Encoding detection | The editor load path and the real UCHARDET models; see [Encoding diagnostics and tests](../domain/encoding-diagnostics-and-tests.md#regression-coverage) |
| Create directory | Failures other than a file in the way, such as access denied: the tests use the real file system |
| Open directory | The real file system: directory queries, the Documents folder and the MRU list are fakes |
| Directory-list dialog | Its controls and layout: the dialog has none, and the directory list, the folder browser and the dialog's end are fakes |
| Resampler | The dialog, and allocation failures other than the horizontal buffers |
| Lexer layout, EditLexer, Styles | Scintilla calls are stubbed |
| PathLib | Real INI round trips, shell-link and folder-dialog UI: Shell and INI are mocked, and `Config.cpp` creates and queries files only in a temporary directory |
| Helpers | Explorer integration of the AppID logic |
| Dlapi | Live dialogs and destruction during reentry |
| FindReplace | Real search, PCRE2, file I/O and TinyExpr: Scintilla calls are scripted stubs; the dialog runs hidden on an empty document with empty histories |
| Edit | Real search, replace-all and file I/O: replace-all calls are recorded, and a Scintilla fake holds one view's text, selection, target and bookmarks |
| Dialogs | Explorer, launches, path searches, the clipboard, shell file dialogs and grepWin execution: they are recorded or faked; modal dialogs run hidden, driven by messages |
| Notepad3 | Expression parsing, full startup and editor UI. Encryption with a real key: `notepad3\TestEncryption.cpp` checks the file image with the all-zero key, and no case opens the passphrase prompt of `DecryptBuffer`; passphrase and master key round trips are in the GUI test `test\test_gui\encryption-iv-compat` |
| File job | A share that does not answer: a blocked local pipe stands in for it (`filejob\TestFileJob.cpp`) |
| Zoom call-tip | The clear after the timeout: `ShowZoomCallTip` queues it where only the main window's timer counts it down |
| MiniPath | `minipath.cpp`, `Dlapi.cpp`, `Dialogs.cpp` and UI: it compiles MiniPath's `Helpers.cpp` and `Config.cpp` and the shared `src\Config\IniFile.cpp` with faked module and known-folder paths (PathLib's as well), and real INI files, links and `SearchPath` |
| TinyExpr | See [TinyExpr++ and the Notepad3 interface](../domain/tinyexpr-wrapper.md#test) |

New-window behavior is split: `DialogNewWindow` in the Dialogs suite (`test\test_unit\dialogs\TestLaunch.cpp`), `LaunchNewInstance` in the Notepad3 suite (`test\test_unit\notepad3\TestNewInstance.cpp`), and File > New Window with a selected path or `file:line` only in the GUI test `test\test_gui\new-window-folder-line`.
