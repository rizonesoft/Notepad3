param(
    [string]$FindReplaceSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$FindReplaceSource) { $FindReplaceSource = Join-Path $root 'src\FindReplace.cpp' }
$FindReplaceSource = (Resolve-Path -LiteralPath $FindReplaceSource).Path
$options = '/std:c++20 /EHa'
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-findreplace-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $source = Get-Content -LiteralPath $FindReplaceSource -Raw
    $mode = [regex]::Match($source, '(?m)^enum class FR_UPD_MODES : int \{ FRMOD_IGNORE[^\r\n]+')
    if (!$mode.Success) { throw 'Missing search update modes' }
    $functions = foreach ($name in @('_FindInTarget', '_UnSlashLowOctalA', '_CheckRegExReplTargetA', '_TransformReplaceBackslashes', '_EscapeWildcards')) {
        $start = [regex]::Match($source, "(?m)^static\s+(?:DocPos|void|bool|int)\s+$name\([^;]*?\)\s*\{")
        if (!$start.Success) { throw "Missing $name" }
        $body = $source.IndexOf('{', $start.Index)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing $name end" }
        $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
    }
    $selection = Join-Path $temp ('FindReplaceSelection' + [IO.Path]::GetExtension($FindReplaceSource))
    $selectionSource = @(
        '#include "TestFindReplaceSupport.h"',
        '#define NOT_FOUND ((DocPos)(-1LL))', $mode.Value, ($functions -join "`n"),
        'DocPos TestFindInTarget(LPCWSTR text, int flags, DocPos* begin, DocPos* end, bool force, int mode) { return _FindInTarget(text, flags, begin, end, force, (FR_UPD_MODES)mode); }',
        'void TestTransformReplacement(LPSTR text, bool regex, int* message) { _TransformReplaceBackslashes(text, regex, message); }',
        'void TestEscapeWildcards(LPWSTR text, size_t capacity, UINT* flags) { EDITFINDREPLACE data = INIT_EFR_DATA; data.fuFlags = *flags; _EscapeWildcards(text, capacity, &data); *flags = data.fuFlags; }'
    )
    Set-Content -LiteralPath $selection -Value $selectionSource -Encoding utf8
    $patternState = [regex]::Match($source, '(?m)^static std::wstring s_currentFindPattern;')
    if (!$patternState.Success) { throw 'Missing current find pattern state' }
    if ($patternState.Success) {
        $patternFunctions = foreach ($name in @('FindReplaceInit', 'FindReplaceRelease', 'IsFindPatternEmpty', 'GetFindPattern', 'SetFindPattern', 'SetFindPatternMB', 'LengthOfFindPattern', 'FindReplaceUseSelection', '_EditGetFindStrg')) {
            $start = [regex]::Match($source, "(?m)^(?:static )?(?:void|bool|size_t|LPCWSTR|LPEDITFINDREPLACE|std::wstring|const std::wstring&)\s+$name\([^\r\n]*\)\s*(?=\{)")
            if (!$start.Success) { throw "Missing $name" }
            $body = $source.IndexOf('{', $start.Index)
            $end = [regex]::Match($source.Substring($body), '(?m)^}')
            if (!$end.Success) { throw "Missing $name end" }
            $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
        }
        $syncFunctions = foreach ($name in @('_SyncBoolOpt', '_SyncFlagOpt', '_ReadFindReplaceText', '_SetFindComboTextMB', '_SetSearchFlags')) {
            $start = [regex]::Match($source, "(?m)^static\s+(?:void|bool)\s+$name\([^\r\n]*\)\s*(?=\{)")
            if (!$start.Success) { throw "Missing $name" }
            $body = $source.IndexOf('{', $start.Index)
            $end = [regex]::Match($source.Substring($body), '(?m)^}')
            if (!$end.Success) { throw "Missing $name end" }
            $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
        }
        $patternTest = Join-Path $temp 'TestFindPattern.cpp'
        $replaceStart = $source.IndexOf('static char* _GetReplaceString(', [StringComparison]::Ordinal)
        if ($replaceStart -lt 0) { throw 'Missing _GetReplaceString' }
        $replaceBody = $source.IndexOf('{', $replaceStart)
        $replaceEnd = [regex]::Match($source.Substring($replaceBody), '(?m)^}')
        if (!$replaceEnd.Success) { throw 'Missing _GetReplaceString end' }
        $replaceFunction = $source.Substring($replaceStart, $replaceBody + $replaceEnd.Index + 1 - $replaceStart)
        Set-Content -LiteralPath $patternTest -Encoding utf8 -Value @(
            '#include "TestFindPatternSupport.h"',
            $patternState.Value,
            'static EDITFINDREPLACE s_FindReplaceData = INIT_EFR_DATA;',
            ($functions | Where-Object { $_ -match '(?s)^static\s+(?:void|bool)\s+_EscapeWildcards\(' }),
            ($functions | Where-Object { $_ -match '(?s)^static\s+(?:void|int)\s+_(?:UnSlashLowOctalA|CheckRegExReplTargetA|TransformReplaceBackslashes)\(' }),
            '#define WideCharToMultiByte TestReplacementWideCharToMultiByte',
            $replaceFunction,
            '#undef WideCharToMultiByte',
            ($patternFunctions -join "`n"),
            ($syncFunctions -join "`n"),
            '#include "TestFindPatternCases.h"'
        )
        $prepareFunctions = foreach ($name in @('ReleaseEFR', '_PersistFindReplaceData', 'FindReplacePrepare', 'FindReplaceShowDialog')) {
            $start = [regex]::Match($source, "(?m)^(?:static )?(?:void|bool|LPEDITFINDREPLACE)\s+$name\([^\r\n]*\)\s*(?=\{)")
            if (!$start.Success) { throw "Missing $name" }
            $body = $source.IndexOf('{', $start.Index)
            $end = [regex]::Match($source.Substring($body), '(?m)^}')
            if (!$end.Success) { throw "Missing $name end" }
            $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
        }
        $prepareTest = Join-Path $temp 'TestFindPrepare.cpp'
        $saveFind = [regex]::Match($source, '(?ms)^\s*case IDACC_SAVEFIND: \{\s*(.*?)^\s*\}\s*(?=case IDACC_VIEWSCHEMECONFIG:)')
        if (!$saveFind.Success) { throw 'Missing save-find command' }
        $saveFindBody = $saveFind.Groups[1].Value -replace '\bbreak;', 'return;'
        $markCommand = [regex]::Match($source, '(?ms)^\s*case IDC_ALL_OCCURRENCES: \{\s*(.*?)^\s*\}\s*break;\s*(?=case IDC_INST_INCR_SEARCH:)')
        if (!$markCommand.Success) { throw 'Missing all-occurrences command' }
        $markCommandBody = $markCommand.Groups[1].Value -replace '\bbreak;', 'return;'
        $copySelection = [regex]::Match($source, '(?ms)^\s*if \(Globals\.bFindReplCopySelOrClip\) \{(.*?)^\s*\} // Globals\.bFindReplCopySelOrClip')
        if (!$copySelection.Success) { throw 'Missing selection-copy preparation' }
        $copySelectionBody = $copySelection.Groups[1].Value -replace '\bbreak;', 'return false;'
        Set-Content -LiteralPath $prepareTest -Encoding utf8 -Value @(
            '#define TEST_FIND_PREPARE 1',
            '#include "TestFindPatternSupport.h"',
            $patternState.Value,
            'static EDITFINDREPLACE s_FindReplaceData = INIT_EFR_DATA;',
            'static bool _SetSearchFlags(HWND, LPEDITFINDREPLACE);',
            ($functions | Where-Object { $_ -match '(?s)^static\s+(?:void|bool)\s+_EscapeWildcards\(' }),
            ($syncFunctions -join "`n"),
            ($prepareFunctions | Select-Object -First 2),
            ($patternFunctions -join "`n"),
            ($prepareFunctions | Select-Object -Last 2),
            "static void TestSaveFindCommand(HWND hwnd, LPEDITFINDREPLACE s_pEfrData) {`n$saveFindBody`n}",
            "static void TestAllOccurrencesCommand(HWND hwnd, LPEDITFINDREPLACE s_pEfrData) {`n$markCommandBody`n}",
            "static bool TestCopySelection(HWND hwnd, WPARAM wParam, LPEDITFINDREPLACE s_pEfrData) { bool bFndPatternChanged = false; DocLn s_InitialTopLine = 0; if (Globals.bFindReplCopySelOrClip) {`n$copySelectionBody`n} (void)bFndPatternChanged; (void)s_InitialTopLine; return true; }",
            '#include "TestFindPrepareCases.h"'
        )
    }
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $includes = "/I`"$root\src`" /I`"$PSScriptRoot`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $flags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DTEST_DEFINE_PATHS /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $includes"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags $options `"$selection`" /Fo:FindReplace.obj && cl /c $flags /std:c++20 /EHa `"$root\src\Helpers.cpp`" /Fo:Helpers.obj && cl /c $flags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl /c $flags /std:c++20 /EHsc `"$PSScriptRoot\TestSettings.cpp`" /Fo:TestSettings.obj && cl $flags /std:c++20 /EHsc `"$PSScriptRoot\TestFindReplace.cpp`" FindReplace.obj Helpers.obj PathLib.obj TestSettings.obj /Fe:TestFindReplace.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'FindReplace test build failed' }
    & (Join-Path $temp 'TestFindReplace.exe')
    if ($LASTEXITCODE -ne 0) { throw 'FindReplace tests failed' }
    if ($patternState.Success) {
        & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHs `"$patternTest`" Helpers.obj PathLib.obj /Fe:TestFindPattern.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
        if ($LASTEXITCODE -ne 0) { throw 'Find pattern test build failed' }
        & (Join-Path $temp 'TestFindPattern.exe')
        if ($LASTEXITCODE -ne 0) { throw 'Find pattern tests failed' }
        & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHs `"$prepareTest`" Helpers.obj PathLib.obj /Fe:TestFindPrepare.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
        if ($LASTEXITCODE -ne 0) { throw 'Find preparation test build failed' }
        & (Join-Path $temp 'TestFindPrepare.exe')
        if ($LASTEXITCODE -ne 0) { throw 'Find preparation tests failed' }
    }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
