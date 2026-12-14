# Baseline exceptions

`RunGuiTests.ps1 -Baseline` runs each fixture on the current build and on the
`minipath.exe` in this folder and compares the checks by name, as described in
Notepad3's [baseline exceptions](../../../../test/test_gui/_baseline_exe/baseline.md).

One line per check: `- <fixture> | <check name> | <reason or fixing commit>`.

## Fixed in the current build

- launch-target | target - name with a blank is quoted | the baseline passes a path with a blank unquoted to the target application
- settings-roundtrip | save settings - QuikviewParams | the baseline writes the Quick View parameters to Quikview.exe
- settings-roundtrip | save settings - Quikview.exe application-relative | the baseline writes the Quick View parameters to Quikview.exe
- settings-roundtrip | restart - Quick View with parameters | the baseline writes the Quick View parameters to Quikview.exe
- settings-roundtrip | restart - Quick View runs with its parameters | the baseline writes the Quick View parameters to Quikview.exe
- settings-roundtrip | no parameters - Quikview.exe kept | the baseline deletes Quikview.exe for empty parameters
- settings-roundtrip | no parameters - restart keeps the program | the baseline deletes Quikview.exe for empty parameters

## Changed behaviour

- settings-roundtrip | save settings - Favorites application-relative | the baseline saves MiniPath's own relative form (.\fav2); PathLib's is fav2\
- settings-roundtrip | save settings - OpenWithDir application-relative | the baseline saves MiniPath's own relative form (.\owdir); PathLib's is owdir\
