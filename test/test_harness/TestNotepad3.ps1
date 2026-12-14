param(
    [string]$Notepad3Source,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$Notepad3Source) { $Notepad3Source = Join-Path $root 'src\Notepad3.cpp' }
$Notepad3Source = (Resolve-Path -LiteralPath $Notepad3Source).Path
$options = '/std:c++20 /EHs'
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-main-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $source = Get-Content -LiteralPath $Notepad3Source -Raw
    $mode = [regex]::Match($source, '(?ms)^enum TE_OUT_MODE_T \{.*?^\};')
    if (!$mode.Success) { throw 'Missing TinyExpr output mode' }
    $constants = foreach ($name in @('TE_ZERO', 'TE_FMTA', 'TE_FMTW', 'TE_INT64_DBL_MAX', 'TE_INT32_DBL_MAX')) {
        $definition = [regex]::Match($source, "(?m)^#define $name\s+[^\r\n]+")
        if (!$definition.Success) { throw "Missing $name" }
        $definition.Value
    }
    $functions = foreach ($name in @('_TinyExprBitWidth', '_TinyExprIntBound', '_FormatBinA', '_FormatBinW', 'TinyExprToStringA', 'TinyExprToString')) {
        $start = [regex]::Match($source, "(?m)^(?:static\s+)?(?:int|double|void)\s+$name\(")
        if (!$start.Success) { throw "Missing $name" }
        $body = $source.IndexOf('{', $start.Index)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing $name end" }
        $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
    }
    $extracted = Join-Path $temp ('Notepad3Formatting' + [IO.Path]::GetExtension($Notepad3Source))
    Set-Content -LiteralPath $extracted -Encoding utf8 -Value @(
        '#include "TestNotepad3Support.h"',
        $mode.Value,
        'static TE_OUT_MODE_T s_iTinyExprOutMode = TE_OUT_DEC;',
        ($constants -join "`n"),
        ($functions -join "`n"),
        'void TestSetTinyExprMode(int mode) { s_iTinyExprOutMode = (TE_OUT_MODE_T)mode; }'
    )
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $flags = "/nologo /utf-8 /O2 /MT /W4 /WX /DNDEBUG /DUNICODE /D_UNICODE /I`"$PSScriptRoot`""
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags $options `"$extracted`" /Fo:Notepad3.obj && cl $flags /std:c++20 /EHsc `"$PSScriptRoot\TestNotepad3.cpp`" Notepad3.obj /Fe:TestNotepad3.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Notepad3 test build failed' }
    & (Join-Path $temp 'TestNotepad3.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Notepad3 tests failed' }

    $start = $source.IndexOf('bool RelaunchElevated(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing RelaunchElevated' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing RelaunchElevated end' }
    $relaunch = $source.Substring($start, $body + $end.Index + 1 - $start)
    Set-Content -LiteralPath (Join-Path $temp 'RelaunchElevated.inc') -Encoding utf8 -Value $relaunch
    $start = $source.IndexOf('bool DoElevatedRelaunch(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing DoElevatedRelaunch' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing DoElevatedRelaunch end' }
    $snapshot = $source.Substring($start, $body + $end.Index + 1 - $start)
    Set-Content -LiteralPath (Join-Path $temp 'DoElevatedRelaunch.inc') -Encoding utf8 -Value $snapshot
    $helperSource = Get-Content -LiteralPath (Join-Path $root 'src\Helpers.cpp') -Raw
    $helpers = foreach ($signature in @('WCHAR* StrCutIW(', 'size_t UnSlashCharW(', 'bool ExtractFirstArgument(')) {
        $start = $helperSource.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $helperSource.IndexOf('{', $start)
        $end = [regex]::Match($helperSource.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $helperSource.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'RelaunchHelpers.inc') -Encoding utf8 -Value ($helpers -join "`n")
    $includes = "/I`"$root\src`" /I`"$PSScriptRoot`" /I`"$temp`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $nativeFlags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $includes"
    $startupFunctions = foreach ($signature in @('DWORD ParseCommandLine(', 'bool CheckAutoLoadMostRecent(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $startupPathHelpers = foreach ($signature in @('static DWORD _PrepareStartupArgument(', 'static void _NormalizeStartupPath(', 'static void _PrepareElevatedStartupPath(', 'static void _PrepareIniFileArgument(', 'static LPnp3params _AllocateStartupParams(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $startupHelpers = foreach ($signature in @('bool StrLTrimI(', 'void StrTab2Space(')) {
        $start = $helperSource.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $helperSource.IndexOf('{', $start)
        $end = [regex]::Match($helperSource.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $helperSource.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'StartupPaths.inc') -Encoding utf8 -Value @($startupPathHelpers, $startupFunctions)
    Set-Content -LiteralPath (Join-Path $temp 'StartupHelpers.inc') -Encoding utf8 -Value ($startupHelpers -join "`n")
    $directoryStart = $source.IndexOf('static bool _InitializeStartupDirectories(', [StringComparison]::Ordinal)
    if ($directoryStart -lt 0) { throw 'Missing startup-directory helper' }
    $directoryBody = $source.IndexOf('{', $directoryStart)
    $directoryEnd = [regex]::Match($source.Substring($directoryBody), '(?m)^}')
    if (!$directoryEnd.Success) { throw 'Missing startup-directory helper end' }
    $directoryCall = $source.IndexOf('    if (!_InitializeStartupDirectories()) {', [StringComparison]::Ordinal)
    $directoryCallEnd = $source.IndexOf('    SetErrorMode(', $directoryCall, [StringComparison]::Ordinal)
    if ($directoryCall -lt 0 -or $directoryCallEnd -lt 0) { throw 'Missing startup-directory error handling' }
    Set-Content -LiteralPath (Join-Path $temp 'StartupDirectories.inc') -Encoding utf8 -Value @(
        $source.Substring($directoryStart, $directoryBody + $directoryEnd.Index + 1 - $directoryStart),
        'static int TestDirectoryStart() {',
        $source.Substring($directoryCall, $directoryCallEnd - $directoryCall),
        'return 0; }'
    )
    $header = Get-Content -LiteralPath (Join-Path $root 'src\Notepad3.h') -Raw
    $paramsType = [regex]::Match($header, '(?ms)^struct np3params \{.*?^using LPnp3params = np3params\*;')
    if (!$paramsType.Success) { throw 'Missing startup COPYDATA type' }
    Set-Content -LiteralPath (Join-Path $temp 'StartupParams.inc') -Encoding utf8 -Value $paramsType.Value
    $lookupStart = $source.IndexOf('    if (Flags.bSingleFileInstance && !s_argFilePath.empty()) {', [StringComparison]::Ordinal)
    $lookupEnd = $source.IndexOf('        if (lookup == InstanceLookupResult::Found) {', $lookupStart, [StringComparison]::Ordinal)
    $optionStart = $source.IndexOf('    else if (StrStartsWithOrdinalI(lp1, RELAUNCH_ELEVATED_BUF_ARG)) {', [StringComparison]::Ordinal)
    $optionEnd = $source.IndexOf("`n    else {", $optionStart, [StringComparison]::Ordinal)
    $multiStart = $source.IndexOf('bool RelaunchMultiInst(', [StringComparison]::Ordinal)
    $multiBody = $source.IndexOf('{', $multiStart)
    $multiEnd = [regex]::Match($source.Substring($multiBody), '(?m)^}')
    $reportStart = $source.IndexOf('static void _ReportEarlyStartupError(', [StringComparison]::Ordinal)
    $reportBody = $source.IndexOf('{', $reportStart)
    $reportEnd = [regex]::Match($source.Substring($reportBody), '(?m)^}')
    $earlyStart = $source.IndexOf('    DWORD const commandLineError = ParseCommandLine();', [StringComparison]::Ordinal)
    $earlyEnd = $source.IndexOf('    // Adapt window class name', $earlyStart, [StringComparison]::Ordinal)
    $iniOptionStart = $source.IndexOf("        case L'F':", [StringComparison]::Ordinal)
    $iniOptionEnd = $source.IndexOf('            break;', $iniOptionStart, [StringComparison]::Ordinal)
    if ($iniOptionStart -lt 0 -or $iniOptionEnd -lt 0) { throw 'Missing INI option caller' }
    $handoffFirst = $source.IndexOf('                LPnp3params params = _AllocateStartupParams(cb, bSetForground);', $lookupEnd, [StringComparison]::Ordinal)
    $handoffFirstEnd = $source.IndexOf('                params->flagChangeNotify', $handoffFirst, [StringComparison]::Ordinal)
    $handoffSecond = $source.IndexOf('                LPnp3params params = _AllocateStartupParams(cb, bSetForground);', $handoffFirstEnd, [StringComparison]::Ordinal)
    $handoffSecondEnd = $source.IndexOf('                params->flagChangeNotify', $handoffSecond, [StringComparison]::Ordinal)
    if ($lookupStart -lt 0 -or $lookupEnd -lt 0 -or
        $optionStart -lt 0 -or $optionEnd -lt 0 -or $multiStart -lt 0 -or !$multiEnd.Success -or
        $reportStart -lt 0 -or !$reportEnd.Success -or $earlyStart -lt 0 -or $earlyEnd -lt 0 -or
        $handoffFirst -lt 0 -or $handoffFirstEnd -lt 0 -or $handoffSecond -lt 0 -or $handoffSecondEnd -lt 0) { throw 'Missing startup caller' }
    Set-Content -LiteralPath (Join-Path $temp 'StartupCallers.inc') -Encoding utf8 -Value @(
        $source.Substring($reportStart, $reportBody + $reportEnd.Index + 1 - $reportStart),
        'static int TestEarlyParse() {',
        $source.Substring($earlyStart, $earlyEnd - $earlyStart),
        'return 0; }',
        'static void TestElevatedOption(LPWSTR lp1) { if (false) {}',
        $source.Substring($optionStart, $optionEnd - $optionStart),
        '}',
        'static void TestIniFileOption(LPWSTR lp1, LPWSTR lp2, size_t len) { switch (*CharUpper(lp1)) {',
        $source.Substring($iniOptionStart, $iniOptionEnd - $iniOptionStart),
        'break; } }',
        'static bool TestStartupNormalize() { HWND hwnd = nullptr;',
        $source.Substring($lookupStart, $lookupEnd - $lookupStart),
        '} return false; }',
        'static bool TestHandoffWithoutFile(bool bSetForground) { size_t cb = sizeof(np3params);',
        $source.Substring($handoffFirst, $handoffFirstEnd - $handoffFirst),
        'FreeMem(params); return false; }',
        'static bool TestHandoffWithFile(bool bSetForground, LPWSTR output, size_t capacity) { size_t cb = sizeof(np3params) + (s_argFilePath.size() + 1) * sizeof(WCHAR);',
        $source.Substring($handoffSecond, $handoffSecondEnd - $handoffSecond),
        'StringCchCopyW(output, capacity, &params->wchData); FreeMem(params); return false; }'
    )
    Set-Content -LiteralPath (Join-Path $temp 'StartupMulti.inc') -Encoding utf8 -Value $source.Substring($multiStart, $multiBody + $multiEnd.Index + 1 - $multiStart)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $nativeFlags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestRelaunch.cpp`" PathLib.obj /Fe:TestRelaunch.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Elevated relaunch test build failed' }
    & (Join-Path $temp 'TestRelaunch.exe')
    if ($LASTEXITCODE -ne 0) { throw "Elevated relaunch tests failed: $LASTEXITCODE" }
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestStartupPaths.cpp`" PathLib.obj /Fe:TestStartupPaths.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Startup paths test build failed' }
    & (Join-Path $temp 'TestStartupPaths.exe')
    if ($LASTEXITCODE -ne 0) { throw "Startup paths tests failed: $LASTEXITCODE" }

    $splitFunctions = foreach ($signature in @('static inline bool _IsAllDigitsW(', 'bool SplitFilePathLineNum(')) {
        $start = $helperSource.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $helperSource.IndexOf('{', $start)
        $end = [regex]::Match($helperSource.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $helperSource.Substring($start, $body + $end.Index + 1 - $start)
    }
    $fileUrlFunctions = foreach ($signature in @('static bool _IsFileUrlForTooltip(', 'static DWORD _PrepareFileUrlTooltip(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if ($start -lt 0 -or !$end.Success) { throw "Missing $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $fileUrlStart = $source.IndexOf('                if (_IsFileUrlForTooltip(pUrlBegin, length)) {', [StringComparison]::Ordinal)
    $fileUrlEnd = $source.IndexOf('                } else { // Web URL', $fileUrlStart, [StringComparison]::Ordinal)
    if ($fileUrlStart -lt 0 -or $fileUrlEnd -lt 0) { throw 'Missing file URL tooltip caller' }
    Set-Content -LiteralPath (Join-Path $temp 'FileUrlTooltip.inc') -Encoding utf8 -Value @(
        ($splitFunctions -join "`n"),
        ($fileUrlFunctions -join "`n"),
        'static void TestFileUrl(const char* pUrlBegin) { size_t length = strlen(pUrlBegin); char chCallTip[512] = {}; size_t cch = 0;',
        $source.Substring($fileUrlStart, $fileUrlEnd - $fileUrlStart), '}',
        'StringCchCopyA(lastTip, COUNTOF(lastTip), chCallTip); lastHighlight = cch; }'
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestFileUrlTooltip.cpp`" PathLib.obj /Fe:TestFileUrlTooltip.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'File URL tooltip test build failed' }
    & (Join-Path $temp 'TestFileUrlTooltip.exe')
    if ($LASTEXITCODE -ne 0) { throw "File URL tooltip tests failed: $LASTEXITCODE" }

    $instanceState = [regex]::Match($source, '(?ms)^enum class InstanceLookupResult \{.*?^struct InstanceLookup \{.*?^};')
    if (!$instanceState.Success) { throw 'Missing instance lookup state' }
    $instanceFunctions = foreach ($signature in @('static BOOL CALLBACK _EnumWndProc2(', 'static InstanceLookupResult FindOtherInstance(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'InstanceLookup.inc') -Encoding utf8 -Value @($instanceState.Value, ($instanceFunctions -join "`n"))
    $loadStart = $source.IndexOf('        InstanceLookupResult const lookup = FindOtherInstance(&hwnd, openPath.c_str());', [StringComparison]::Ordinal)
    $loadEnd = $source.IndexOf('        if (lookup == InstanceLookupResult::Found) {', $loadStart, [StringComparison]::Ordinal)
    $startupStart = $source.IndexOf('        InstanceLookupResult const lookup = FindOtherInstance(&hwnd, s_argFilePath.c_str());', [StringComparison]::Ordinal)
    $startupEnd = $source.IndexOf('        if (lookup == InstanceLookupResult::Found) {', $startupStart, [StringComparison]::Ordinal)
    $dropStart = $source.IndexOf('            HWND hwndSibling = nullptr;', $source.IndexOf('LRESULT MsgDropFiles(', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
    if ($loadStart -lt 0 -or $loadEnd -lt 0 -or $startupStart -lt 0 -or $startupEnd -lt 0 -or $dropStart -lt 0) { throw 'Missing instance lookup caller' }
    $dropEnd = [regex]::Match($source.Substring($dropStart), '(?m)^        \}\r?\n    \}\r?\n    // Drop any registered')
    if (!$dropEnd.Success) { throw 'Missing drop instance lookup end' }
    Set-Content -LiteralPath (Join-Path $temp 'InstanceCallers.inc') -Encoding utf8 -Value @(
        'static bool TestLoadLookup(LPCWSTR path) { std::wstring const openPath(path); HWND hwnd = nullptr;',
        $source.Substring($loadStart, $loadEnd - $loadStart), 'return true; }',
        'static bool TestStartupLookup(LPCWSTR path) { std::wstring const s_argFilePath(path); HWND hwnd = nullptr;',
        $source.Substring($startupStart, $startupEnd - $startupStart), 'return false; }',
        'static void TestDropLookup(const DropEntry& entry, bool bForceNew) { LPCWSTR const effective = entry.eff.c_str(); HWND hwnd = nullptr; UINT i = 0; int spawned = 0; int cap = 5; bool warned = false; int offset = 0; bool fullVis = false;',
        $source.Substring($dropStart, $dropEnd.Index), '}'
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestInstanceLookup.cpp`" PathLib.obj /Fe:TestInstanceLookup.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Instance lookup test build failed' }
    & (Join-Path $temp 'TestInstanceLookup.exe')
    if ($LASTEXITCODE -ne 0) { throw "Instance lookup tests failed: $LASTEXITCODE" }

    $dropFunctions = foreach ($signature in @(
        'static bool _GetDropSnapshotDir(',
        'static bool _PathHasPrefixW(', 'static bool _HasLocalAppDataPrefix(', 'static DWORD _IsEphemeralPath(',
        'static bool _BuildSnapshotPath(', 'static bool _IsDropSnapshotPath(',
        'static bool _RegisterDropSnapshot(', 'static void _CleanupDropSnapshots(',
        'LRESULT MsgDropFiles('
    )) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($signature -eq 'static bool _IsDropSnapshotPath(') {
            $start = $source.IndexOf($signature, $source.IndexOf('static std::vector<std::wstring> s_dropSnapshots;', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
        }
        if ($signature -eq 'static bool _RegisterDropSnapshot(' -or $signature -eq 'static void _CleanupDropSnapshots(') {
            $start = $source.IndexOf($signature, $source.IndexOf('static std::vector<std::wstring> s_dropSnapshots;', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
        }
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    # The definition follows a forward declaration; MsgDropFiles keeps the harness's no-op prune.
    $pruneStart = $source.LastIndexOf('static void _PruneOldDropSnapshots(', [StringComparison]::Ordinal)
    $pruneBody = $source.IndexOf('{', $pruneStart)
    $pruneEnd = [regex]::Match($source.Substring($pruneBody), '(?m)^}')
    if ($pruneStart -lt 0 -or !$pruneEnd.Success) { throw 'Missing snapshot pruning' }
    $prune = $source.Substring($pruneStart, $pruneBody + $pruneEnd.Index + 1 - $pruneStart).Replace('static void _PruneOldDropSnapshots(', 'static void TestRealPrune(')
    $dropStateStart = $source.IndexOf('struct DropEntry {', [StringComparison]::Ordinal)
    $dropStateEnd = $source.IndexOf('//=============================================================================', $dropStateStart, [StringComparison]::Ordinal)
    if ($dropStateStart -lt 0 -or $dropStateEnd -lt 0) { throw 'Missing drop preparation state' }
    Set-Content -LiteralPath (Join-Path $temp 'DropPaths.inc') -Encoding utf8 -Value @(
        '#define DROP_SNAPSHOT_SUBDIR L"Notepad3\\drops"',
        ($dropFunctions[0..4] -join "`n"),
        'static std::vector<std::wstring> s_dropSnapshots;',
        ($dropFunctions[5..7] -join "`n"),
        $source.Substring($dropStateStart, $dropStateEnd - $dropStateStart),
        $dropFunctions[8],
        $prune
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestDropPaths.cpp`" PathLib.obj /Fe:TestDropPaths.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Drop path test build failed' }
    & (Join-Path $temp 'TestDropPaths.exe')
    if ($LASTEXITCODE -ne 0) { throw "Drop path tests failed: $LASTEXITCODE" }

    if ($source.Contains('static void _RememberSaveCopyDirectory(')) {
    $saveCopyFunctions = foreach ($signature in @('static void _PrepareSaveDialogDirectory(', 'static void _RememberSaveCopyDirectory(', 'static DWORD _SetDefaultDirectoryFromFile(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'SaveCopyDirectory.inc') -Encoding utf8 -Value ($saveCopyFunctions -join "`n")
    $launchStart = $source.IndexOf('    case IDM_FILE_LAUNCH: {', [StringComparison]::Ordinal)
    $launchEnd = $source.IndexOf('    case IDM_FILE_EXPLORE_DIR:', $launchStart, [StringComparison]::Ordinal)
    if ($launchStart -lt 0 -or $launchEnd -lt 0) { throw 'Missing file launch command' }
    $launchCommand = $source.Substring($launchStart, $launchEnd - $launchStart)
    Set-Content -LiteralPath (Join-Path $temp 'FileLaunchCommand.inc') -Encoding utf8 -Value @(
        'static void TestFileLaunch(HWND hwnd) { switch (IDM_FILE_LAUNCH) {',
        $launchCommand,
        '} }'
    )
    $runStart = $source.IndexOf('    case IDM_FILE_RUN: {', [StringComparison]::Ordinal)
    $runEnd = $source.IndexOf('    case IDM_FILE_OPENWITH:', $runStart, [StringComparison]::Ordinal)
    if ($runStart -lt 0 -or $runEnd -lt 0) { throw 'Missing file Run command' }
    $runCommand = $source.Substring($runStart, $runEnd - $runStart)
    Set-Content -LiteralPath (Join-Path $temp 'FileRunCommand.inc') -Encoding utf8 -Value @(
        'static void TestFileRun(HWND hwnd) { switch (IDM_FILE_RUN) {',
        $runCommand,
        '} }'
    )
    $fileSaveStart = $source.IndexOf('bool FileSave(FileSaveFlags fSaveFlags)', [StringComparison]::Ordinal)
    $promptStart = $source.IndexOf('        // File or "Untitled" ...', $fileSaveStart, [StringComparison]::Ordinal)
    $promptEnd = $source.IndexOf('        bool const  bDiscardOptOut', $promptStart, [StringComparison]::Ordinal)
    if ($fileSaveStart -lt 0 -or $promptStart -lt 0 -or $promptEnd -lt 0) { throw 'Missing save confirmation path preparation' }
    $prompt = $source.Substring($promptStart, $promptEnd - $promptStart)
    Set-Content -LiteralPath (Join-Path $temp 'SavePrompt.inc') -Encoding utf8 -Value @(
        'static bool TestSavePromptText() {',
        $prompt,
        'StringCchCopyW(savePrompt, COUNTOF(savePrompt), wchFileName); return true;',
        '}'
    )
    $fileLoadStart = $source.IndexOf('static bool _FileLoad(LPCWSTR path,', [StringComparison]::Ordinal)
    if ($fileLoadStart -lt 0) { throw 'Missing _FileLoad' }
    $functions = foreach ($signature in @('static DWORD _QueryFileReadOnly(', 'bool FileIO(bool fLoad, LPCWSTR path,', 'bool FileLoad(LPCWSTR path,', 'bool FileReload(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    # Fragments stay in production order: the path is read only after the save prompt.
    $ranges = @(
        @('    if (!(fLoadFlags & FLF_DontSave)) {', '    EditBookmarkResetNavigation();'),
        @('    // Read only after the save prompt', '    if (!bReloadFile && Path_StrgComparePathText('))
    $fragments = foreach ($range in $ranges) {
        $start = $source.IndexOf($range[0], $fileLoadStart, [StringComparison]::Ordinal)
        $end = if ($start -ge 0) { $source.IndexOf($range[1], $start, [StringComparison]::Ordinal) } else { -1 }
        if ($start -lt 0 -or $end -lt 0) { throw "Missing FileLoad fragment $($range[0])" }
        $source.Substring($start, $end - $start)
    }
    # The public FileLoad/FileReload wrappers call a _FileLoad that records the prepared path.
    $fileLoadText = $functions[0..1] + @(
        'static std::wstring testLoadedPath;',
        'static bool TestLoadPath(LPCWSTR path, FileLoadFlags fLoadFlags) {',
        'bool const bReloadFile = (fLoadFlags & FLF_Reload);') + $fragments + @(
        'testLoadedPath = openPath; return true;', '}',
        'static bool _FileLoad(LPCWSTR path, const FileLoadFlags fLoadFlags, const DocPos, const DocLn) {',
        'testLoadedPath.clear(); return TestLoadPath(path, fLoadFlags); }') + $functions[2..3]
    $queryStart = $source.IndexOf('    // A failed query must not offer to create', $fileLoadStart, [StringComparison]::Ordinal)
    $queryEnd = if ($queryStart -ge 0) { $source.IndexOf('    // Ask to create a new file...', $queryStart, [StringComparison]::Ordinal) } else { -1 }
    if ($queryStart -lt 0 -or $queryEnd -lt 0) { throw 'Missing FileLoad create query' }
    $fileLoadText += @(
        'static bool TestCreateQuery(bool bReloadFile, const std::wstring& openPath, bool* missingOut) {',
        $source.Substring($queryStart, $queryEnd - $queryStart),
        '*missingOut = missing; return true;', '}')
    Set-Content -LiteralPath (Join-Path $temp 'FileLoadPath.inc') -Encoding utf8 -Value $fileLoadText
    $editSource = Get-Content -LiteralPath (Join-Path $root 'src\Edit.cpp') -Raw
    $atomic = [regex]::Match($editSource, '(?ms)^static bool _PrepareAtomicSaveTemporaryFile\(.*?^\}')
    if (!$atomic.Success) { throw 'Missing atomic save directory preparation' }
    $atomicStart = $editSource.IndexOf('        // Create temp file in same directory as target', [StringComparison]::Ordinal)
    if ($atomicStart -lt 0) { throw 'Missing atomic save setup' }
    $atomicEnd = [regex]::Match($editSource.Substring($atomicStart), '(?m)^    \}\r?$')
    if (!$atomicEnd.Success) { throw 'Missing atomic save setup end' }
    Set-Content -LiteralPath (Join-Path $temp 'AtomicDirectory.inc') -Encoding utf8 -Value @(
        $atomic.Value,
        'static bool TestAtomicDirectory(LPCWSTR path) {',
        'WCHAR wchTempFile[MAX_PATH_EXPLICIT + 1] = {}; bool bUseTempFile = false;',
        $editSource.Substring($atomicStart, $atomicEnd.Index),
        'return bUseTempFile;',
        '}'
    )
    $clipStart = $source.IndexOf('    case IDM_EDIT_INSERT_FILENAME:', [StringComparison]::Ordinal)
    $clipEnd = $source.IndexOf('    case IDM_EDIT_INSERT_GUID:', $clipStart, [StringComparison]::Ordinal)
    if ($clipStart -lt 0 -or $clipEnd -lt 0) { throw 'Missing path clipboard commands' }
    $clipCommand = $source.Substring($clipStart, $clipEnd - $clipStart)
    $trayStart = $source.IndexOf('void SetNotifyIconTitle(', [StringComparison]::Ordinal)
    $trayBody = $source.IndexOf('{', $trayStart)
    $trayEnd = [regex]::Match($source.Substring($trayBody), '(?m)^}')
    if ($trayStart -lt 0 -or !$trayEnd.Success) { throw 'Missing tray title function' }
    $directoryStart = $source.IndexOf('static void _CopyCurrentDirectory(', [StringComparison]::Ordinal)
    if ($directoryStart -lt 0) { throw 'Missing clipboard directory helper' }
    $directoryBody = $source.IndexOf('{', $directoryStart)
    $directoryEnd = [regex]::Match($source.Substring($directoryBody), '(?m)^}')
    if (!$directoryEnd.Success) { throw 'Missing clipboard directory helper end' }
    Set-Content -LiteralPath (Join-Path $temp 'CurrentFileDisplay.inc') -Encoding utf8 -Value @(
        $source.Substring($directoryStart, $directoryBody + $directoryEnd.Index + 1 - $directoryStart),
        'static void TestPathClipboard(HWND hwnd, int iLoWParam) { switch (iLoWParam) {',
        $clipCommand,
        '} }',
        $source.Substring($trayStart, $trayBody + $trayEnd.Index + 1 - $trayStart)
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $nativeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestSaveCopyDirectory.cpp`" PathLib.obj /Fe:TestSaveCopyDirectory.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Save Copy directory test build failed' }
    & (Join-Path $temp 'TestSaveCopyDirectory.exe')
    if ($LASTEXITCODE -ne 0) { throw "Save Copy directory tests failed: $LASTEXITCODE" }
    } else {
        throw 'Missing Save Copy directory migration'
    }

    if ($source.Contains('FileMRUDlg(hwnd, filePath)')) {
        $recentStart = $source.IndexOf('    case IDM_FILE_RECENT:', [StringComparison]::Ordinal)
        $recentEnd = $source.IndexOf('    case IDM_FILE_EXIT:', $recentStart, [StringComparison]::Ordinal)
        if ($recentStart -lt 0 -or $recentEnd -lt 0) { throw 'Missing recent file command' }
        $recentCommand = $source.Substring($recentStart, $recentEnd - $recentStart)
        Set-Content -LiteralPath (Join-Path $temp 'RecentFileCommand.inc') -Encoding utf8 -Value @(
            'static void TestRecentFileCommand(HWND hwnd) { switch (IDM_FILE_RECENT) {',
            $recentCommand, '} }'
        )
        & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DUNICODE /D_UNICODE /I`"$temp`" `"$PSScriptRoot\TestRecentFileCommand.cpp`" /Fe:TestRecentFileCommand.exe"
        if ($LASTEXITCODE -ne 0) { throw 'Recent file command test build failed' }
        & (Join-Path $temp 'TestRecentFileCommand.exe')
        if ($LASTEXITCODE -ne 0) { throw "Recent file command tests failed: $LASTEXITCODE" }
    } else {
        throw 'Missing recent file result migration'
    }

    $failureFunctions = foreach ($signature in @('static void _HandleFailedLoad(', 'bool FileRevert(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'FileLoadFailure.inc') -Encoding utf8 -Value ($failureFunctions -join "`n")
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DUNICODE /D_UNICODE /I`"$temp`" `"$PSScriptRoot\TestFileLoadFailure.cpp`" /Fe:TestFileLoadFailure.exe"
    if ($LASTEXITCODE -ne 0) { throw 'File load failure test build failed' }
    & (Join-Path $temp 'TestFileLoadFailure.exe')
    if ($LASTEXITCODE -ne 0) { throw "File load failure tests failed: $LASTEXITCODE" }

    $start = $source.IndexOf('static inline void _HandleDeleteCheck(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing _HandleDeleteCheck' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing _HandleDeleteCheck end' }
    Set-Content -LiteralPath (Join-Path $temp 'HandleDeleteCheck.inc') -Encoding utf8 -Value $source.Substring($start, $body + $end.Index + 1 - $start)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DUNICODE /D_UNICODE /I`"$temp`" `"$PSScriptRoot\TestDeleteCheck.cpp`" /Fe:TestDeleteCheck.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Delete-pair test build failed' }
    & (Join-Path $temp 'TestDeleteCheck.exe')
    if ($LASTEXITCODE -ne 0) { throw "Delete-pair tests failed: $LASTEXITCODE" }

    $selectionFunctions = foreach ($signature in @('static inline void _SaveSelectionToBuffer(', 'static inline DocPos _EncloseSelectionBuffer(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'SelectionBuffer.inc') -Encoding utf8 -Value ($selectionFunctions -join "`n")
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DUNICODE /D_UNICODE /I`"$temp`" `"$PSScriptRoot\TestSelectionBuffer.cpp`" /Fe:TestSelectionBuffer.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Selection buffer test build failed' }
    & (Join-Path $temp 'TestSelectionBuffer.exe')
    if ($LASTEXITCODE -ne 0) { throw "Selection buffer tests failed: $LASTEXITCODE" }

    $start = $source.IndexOf('static DWORD _WriteRecoveryCopy(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing _WriteRecoveryCopy' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing _WriteRecoveryCopy end' }
    Set-Content -LiteralPath (Join-Path $temp 'RecoveryCopy.inc') -Encoding utf8 -Value $source.Substring($start, $body + $end.Index + 1 - $start)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DUNICODE /D_UNICODE /I`"$temp`" `"$PSScriptRoot\TestRecoveryCopy.cpp`" /Fe:TestRecoveryCopy.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Recovery copy test build failed' }
    & (Join-Path $temp 'TestRecoveryCopy.exe')
    if ($LASTEXITCODE -ne 0) { throw "Recovery copy tests failed: $LASTEXITCODE" }

    if ($source.Contains('static bool _SetToolbarBitmapPath(std::wstring& target, LPCWSTR path)')) {
    $toolbarFunctions = foreach ($signature in @('static bool _SetToolbarBitmapPath(', 'static void _UpdateToolbarBitmapVariant(', 'bool SelectExternalToolBar(', 'static HBITMAP _LoadConfiguredToolbarBitmap(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $config = Get-Content -LiteralPath (Join-Path $root 'src\Config\Config.cpp') -Raw
    $start = $config.IndexOf('    IniSectionGetStringNoQuotes(ToolbarImg_Section, L"BitmapDefault"', [StringComparison]::Ordinal)
    $end = $config.IndexOf('    // --------------------------------------------------------------------------', $start, [StringComparison]::Ordinal)
    if ($start -lt 0 -or $end -lt 0) { throw 'Missing toolbar settings load' }
    $load = $config.Substring($start, $end - $start)
    $start = $source.IndexOf('    HBITMAP hbmp = nullptr;', $source.IndexOf('void CreateBars(', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
    $end = $source.IndexOf('    // use copy for alphablend', $start, [StringComparison]::Ordinal)
    if ($start -lt 0 -or $end -lt 0) { throw 'Missing toolbar default rendering block' }
    $render = $source.Substring($start, $end - $start)
    Set-Content -LiteralPath (Join-Path $temp 'ToolbarPaths.inc') -Encoding utf8 -Value @(
        ($toolbarFunctions -join "`n"),
        'static void LoadToolbarSettings() { WCHAR buffer[32768] = {}; WCHAR* pPathBuffer = buffer; LPCWSTR ToolbarImg_Section = L"Toolbar Images";',
        $load, '}',
        'static void TestRenderToolbar() { bool bDirtyFlag = false; HINSTANCE hInstance = nullptr;',
        $render, '(void)hbmpCopy; renderDirty = bDirtyFlag; renderBitmap = hbmp; }'
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DUNICODE /D_UNICODE /I`"$temp`" `"$PSScriptRoot\TestToolbarPaths.cpp`" /Fe:TestToolbarPaths.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Toolbar path test build failed' }
    & (Join-Path $temp 'TestToolbarPaths.exe')
    if ($LASTEXITCODE -ne 0) { throw "Toolbar path tests failed: $LASTEXITCODE" }

    $definitions = [regex]::Match($source, '(?m)^std::wstring g_tchToolbarBitmap;\r?\nstd::wstring g_tchToolbarBitmapHot;\r?\nstd::wstring g_tchToolbarBitmapDisabled;')
    $declarations = [regex]::Match($config, '(?ms)^extern std::wstring g_tchToolbarBitmap;\r?\nextern std::wstring g_tchToolbarBitmapHot;\r?\nextern std::wstring g_tchToolbarBitmapDisabled;')
    if (!$definitions.Success -or !$declarations.Success) { throw 'Missing toolbar cross-unit declarations' }
    Set-Content -LiteralPath (Join-Path $temp 'ToolbarDefinitions.cpp') -Encoding utf8 -Value @(
        '#include <string>', $definitions.Value
    )
    Set-Content -LiteralPath (Join-Path $temp 'ToolbarDeclarations.cpp') -Encoding utf8 -Value @(
        '#include <string>', $declarations.Value,
        'int main() { return g_tchToolbarBitmap.empty() && g_tchToolbarBitmapHot.empty() && g_tchToolbarBitmapDisabled.empty() ? 0 : 1; }'
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc ToolbarDefinitions.cpp ToolbarDeclarations.cpp /Fe:TestToolbarLink.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Toolbar cross-unit link failed' }
    & (Join-Path $temp 'TestToolbarLink.exe')
    if ($LASTEXITCODE -ne 0) { throw "Toolbar cross-unit test failed: $LASTEXITCODE" }
    } else {
        throw 'Missing toolbar path migration'
    }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
