param(
    [string]$DialogsSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$DialogsSource) { $DialogsSource = Join-Path $root 'src\Dialogs.cpp' }
$DialogsSource = (Resolve-Path -LiteralPath $DialogsSource).Path
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-dialogs-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $source = Get-Content -LiteralPath $DialogsSource -Raw
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $flags = "/nologo /utf-8 /O2 /MT /W4 /WX /DUNICODE /D_UNICODE /I`"$PSScriptRoot`""
    $internal = Get-Content -LiteralPath (Join-Path $root 'src\DialogsInternal.h') -Raw
    $includes = "/I`"$PSScriptRoot`" /I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $workerFlags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DSTRICT_TYPED_ITEMIDS /DUNICODE /D_UNICODE $includes"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $workerFlags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl /c $workerFlags /std:c++20 /EHsc `"$PSScriptRoot\TestSettings.cpp`" /Fo:TestSettings.obj"
    if ($LASTEXITCODE -ne 0) { throw 'Shared object build failed' }

    $newWindowFunctions = foreach ($signature in @('static void _PrepareNewWindowArguments(', 'bool DialogNewWindow(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { continue }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    if (!$source.Contains('bool DialogNewWindow(')) { throw 'Missing DialogNewWindow' }
    Set-Content -LiteralPath (Join-Path $temp 'NewWindow.inc') -Encoding utf8 -Value ($newWindowFunctions -join "`n")
    $notepadSource = Get-Content -LiteralPath (Join-Path $root 'src\Notepad3.cpp') -Raw
    $reload =[regex]::Match($notepadSource, '(?m)^\s*if \(FileSave\(FSF_Ask\) && DialogNewWindow\(Globals\.hwndMain, false, Paths\.CurrentFile\.c_str\(\), nullptr\)\) \{\s*CloseApplication\(\);\s*\}')
    if (!$reload.Success) { throw 'Missing conditional new-window reload' }
    Set-Content -LiteralPath (Join-Path $temp 'NewWindowReload.inc') -Encoding utf8 -Value $reload.Value
    $drop = [regex]::Match($notepadSource, '(?m)^\s*if \(DialogNewWindow\(hwnd, sameFile, effective, &wi\)\) \{[\s\S]*?^\s*\} else \{\s*_RegisterDropForDispatch\(effective, entry\.snapshot\);\s*\}')
    if (!$drop.Success) { throw 'Missing conditional dropped-file launch' }
    Set-Content -LiteralPath (Join-Path $temp 'NewWindowDrop.inc') -Encoding utf8 -Value $drop.Value

    $favoriteStart = $source.IndexOf('bool FavoritesDlg(HWND hwnd, std::wstring& path)', [StringComparison]::Ordinal)
    if ($favoriteStart -lt 0) { throw 'Missing FavoritesDlg' }
    $favoriteBody = $source.IndexOf('{', $favoriteStart)
    $favoriteEnd = [regex]::Match($source.Substring($favoriteBody), '(?m)^}')
    if (!$favoriteEnd.Success) { throw 'Missing FavoritesDlg end' }
    Set-Content -LiteralPath (Join-Path $temp 'FavoritesDlg.inc') -Encoding utf8 -Value $source.Substring($favoriteStart, $favoriteBody + $favoriteEnd.Index + 1 - $favoriteStart)
    $dirListDialog = [regex]::Match($internal, '(?ms)^struct DirListDialog \{.*?^\};')
    if (!$dirListDialog.Success) { throw 'Missing DirListDialog' }
    Set-Content -LiteralPath (Join-Path $temp 'DirListDialog.inc') -Encoding utf8 -Value $dirListDialog.Value
    $favoriteProc = $source.IndexOf('INT_PTR CALLBACK DirListDlgProc(', [StringComparison]::Ordinal)
    if ($favoriteProc -lt 0 -or $favoriteProc -ge $favoriteStart) { throw 'Missing DirListDlgProc' }
    $favoriteSelect = [regex]::Match($source.Substring($favoriteProc, $favoriteStart - $favoriteProc),
        '(?ms)^\s*case IDOK: \{.*?^\s*\}\r?\n\s*break;')
    if (!$favoriteSelect.Success) { throw 'Missing DirListDlgProc selection' }
    Set-Content -LiteralPath (Join-Path $temp 'FavoritesSelect.inc') -Encoding utf8 -Value $favoriteSelect.Value
    $favoriteCommandStart = $notepadSource.IndexOf('    case IDM_FILE_OPENFAV:', [StringComparison]::Ordinal)
    $favoriteCommandEnd = $notepadSource.IndexOf('    case IDM_FILE_ADDTOFAV:', $favoriteCommandStart, [StringComparison]::Ordinal)
    if ($favoriteCommandStart -lt 0 -or $favoriteCommandEnd -lt 0) { throw 'Missing Favorites command' }
    Set-Content -LiteralPath (Join-Path $temp 'FavoritesCommand.inc') -Encoding utf8 -Value $notepadSource.Substring($favoriteCommandStart, $favoriteCommandEnd - $favoriteCommandStart)
    $runStart = $source.IndexOf('static INT_PTR CALLBACK RunDlgProc(', [StringComparison]::Ordinal)
    if ($runStart -lt 0) { throw 'Missing RunDlgProc' }
    $runBrowse = [regex]::Match($source.Substring($runStart), '(?ms)^\s*case IDC_SEARCHEXE: \{.*?^\s*\}\r?\n\s*break;')
    if (!$runBrowse.Success) { throw 'Missing RunDlgProc browse' }
    Set-Content -LiteralPath (Join-Path $temp 'RunBrowse.inc') -Encoding utf8 -Value $runBrowse.Value
    $runSelect = [regex]::Match($source.Substring($runStart), '(?ms)^\s*case IDC_COMMANDLINE: \{.*?^\s*\}\r?\n\s*break;')
    if (!$runSelect.Success) { throw 'Missing RunDlgProc command-line validation' }
    Set-Content -LiteralPath (Join-Path $temp 'RunCommandLine.inc') -Encoding utf8 -Value $runSelect.Value
    $runExecute = [regex]::Match($source.Substring($runStart + $runSelect.Index + $runSelect.Length), '(?ms)^\s*case IDOK: \{.*?^\s*\}\r?\n\s*break;')
    if (!$runExecute.Success) { throw 'Missing RunDlgProc execution' }
    Set-Content -LiteralPath (Join-Path $temp 'RunExecute.inc') -Encoding utf8 -Value $runExecute.Value
    $helpersSource = Get-Content -LiteralPath (Join-Path $root 'src\Helpers.cpp') -Raw
    $runHelpers = foreach ($signature in @('size_t UnSlashCharW(', 'bool ExtractFirstArgument(')) {
        $start = $helpersSource.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $helpersSource.IndexOf('{', $start)
        $end = [regex]::Match($helpersSource.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $helpersSource.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'RunHelpers.inc') -Encoding utf8 -Value ($runHelpers -join "`n")
    $filterStart = $helpersSource.IndexOf('void PrepareFilterStr(', [StringComparison]::Ordinal)
    if ($filterStart -lt 0) { throw 'Missing PrepareFilterStr' }
    $filterBody = $helpersSource.IndexOf('{', $filterStart)
    $filterEnd = [regex]::Match($helpersSource.Substring($filterBody), '(?m)^}')
    if (!$filterEnd.Success) { throw 'Missing end of PrepareFilterStr' }
    Set-Content -LiteralPath (Join-Path $temp 'RunFilter.inc') -Encoding utf8 -Value $helpersSource.Substring($filterStart, $filterBody + $filterEnd.Index + 1 - $filterStart)
    $grepStart = $source.IndexOf('static void _PrepareGrepWinArguments(', [StringComparison]::Ordinal)
    if ($grepStart -lt 0) { throw 'Missing grepWin argument construction' }
    $grepBody = $source.IndexOf('{', $grepStart)
    $grepEnd = [regex]::Match($source.Substring($grepBody), '(?m)^}')
    if (!$grepEnd.Success) { throw 'Missing grepWin argument construction end' }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinArgs.inc') -Encoding utf8 -Value $source.Substring($grepStart, $grepBody + $grepEnd.Index + 1 - $grepStart)
    $grepHelpers = foreach ($signature in @('static DWORD _PrepareGrepWinLanguagePath(', 'static bool _PrepareGrepWinEditorCommand(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinHelpers.inc') -Encoding utf8 -Value ($grepHelpers -join "`n")
    $languageHelper = $source.IndexOf('static DWORD _UpdateGrepWinLanguage(', [StringComparison]::Ordinal)
    if ($languageHelper -lt 0) { throw 'Missing grepWin language helper' }
    $body = $source.IndexOf('{', $languageHelper)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing grepWin language helper end' }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinLanguage.inc') -Encoding utf8 -Value $source.Substring($languageHelper, $body + $end.Index + 1 - $languageHelper)
    $start = $source.IndexOf('            LPCWSTR const defaultLanguage = (lngIdx < 0)', $grepStart, [StringComparison]::Ordinal)
    $end = $source.IndexOf('            setInt(globalSection, L"darkmode"', $start, [StringComparison]::Ordinal)
    if ($start -lt 0 -or $end -lt 0) { throw 'Missing grepWin language caller' }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinLanguageCall.inc') -Encoding utf8 -Value $source.Substring($start, $end - $start)
    $moduleStart = $source.IndexOf("            // Notepad3 path (for grepWin's EditorCmd)", $grepStart, [StringComparison]::Ordinal)
    $moduleEnd = $source.IndexOf('            setString(globalSection, L"editorcmd"', $moduleStart, [StringComparison]::Ordinal)
    if ($moduleStart -lt 0 -or $moduleEnd -lt 0) { throw 'Missing grepWin editor module preparation' }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinEditorModule.inc') -Encoding utf8 -Value $source.Substring($moduleStart, $moduleEnd - $moduleStart)
    $grepFlags = [regex]::Match($source, '(?m)^\s*options \+= \(\(Settings\.EFR_Data\.fuFlags & SCFIND_MATCHCASE\)(?:.*\r?\n)+?\s*options \+= Settings\.EFR_Data\.bRegExprSearch.*$')
    if (!$grepFlags.Success) { throw 'Missing grepWin option construction' }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinOptions.inc') -Encoding utf8 -Value $grepFlags.Value
    $grepLaunchStart = $source.IndexOf('        // search directory', $grepStart, [StringComparison]::Ordinal)
    $match = [regex]::Match($source.Substring($grepLaunchStart), '(?m)^    \}')
    $grepLaunchEnd = if ($match.Success) { $grepLaunchStart + $match.Index } else { -1 }
    if ($grepLaunchStart -lt 0 -or $grepLaunchEnd -lt 0) { throw 'Missing grepWin launch' }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinLaunch.inc') -Encoding utf8 -Value $source.Substring($grepLaunchStart, $grepLaunchEnd - $grepLaunchStart)
    $backupCase = $source.IndexOf('        case IDC_AS_BACKUP_OPENFOLDER:', [StringComparison]::Ordinal)
    $backupStart = $source.IndexOf('            WCHAR szTitle', $backupCase, [StringComparison]::Ordinal)
    $backupEnd = $source.IndexOf('        } break;', $backupStart, [StringComparison]::Ordinal)
    if ($backupCase -lt 0 -or $backupStart -lt 0 -or $backupEnd -lt 0) { throw 'Missing backup-folder browse branch' }
    Set-Content -LiteralPath (Join-Path $temp 'BackupFolder.inc') -Encoding utf8 -Value @(
        'static void TestBackupFolder(HWND hwnd) {',
        $source.Substring($backupStart, $backupEnd - $backupStart),
        '}'
    )
    foreach ($name in @('DialogFileBrowse', 'DialogAdminExe')) {
        $start = $source.IndexOf("void $name(", [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $name" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing $name end" }
        Set-Content -LiteralPath (Join-Path $temp "$name.inc") -Encoding utf8 -Value $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $grepFunction = $source.IndexOf('void DialogGrepWin(', $grepStart, [StringComparison]::Ordinal)
    $grepPrepareStart = $source.IndexOf('    std::wstring exe;', $grepFunction, [StringComparison]::Ordinal)
    $grepPrepareEnd = $source.IndexOf('    // detect PortableApps installation', $grepPrepareStart, [StringComparison]::Ordinal)
    if ($grepPrepareStart -lt 0 -or $grepPrepareEnd -lt 0) { throw 'Missing grepWin executable preparation' }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinPrepare.inc') -Encoding utf8 -Value $source.Substring($grepPrepareStart, $grepPrepareEnd - $grepPrepareStart)
    $iniEnd = $source.IndexOf('        // INI-File sections for cmdln settings', $grepPrepareEnd, [StringComparison]::Ordinal)
    if ($iniEnd -lt 0) { throw 'Missing grepWin INI path preparation' }
    Set-Content -LiteralPath (Join-Path $temp 'GrepWinIni.inc') -Encoding utf8 -Value $source.Substring($grepPrepareEnd, $iniEnd - $grepPrepareEnd)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $workerFlags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestNewWindow.cpp`" /Fe:TestNewWindow.exe /link /OPT:REF user32.lib shlwapi.lib"
    if ($LASTEXITCODE -ne 0) { throw 'New window test build failed' }
    & (Join-Path $temp 'TestNewWindow.exe')
    if ($LASTEXITCODE -ne 0) { throw 'New window tests failed' }

    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $workerFlags /std:c++20 /EHa /FI`"$PSScriptRoot\TestRunPathFaults.h`" `"$root\src\PathLib.cpp`" /Fo:PathLibRun.obj && cl $workerFlags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestRunDialog.cpp`" PathLibRun.obj /Fe:TestRunDialog.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib comctl32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Run dialog test build failed' }
    & (Join-Path $temp 'TestRunDialog.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Run dialog tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
