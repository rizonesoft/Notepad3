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
    $internal = Get-Content -LiteralPath (Join-Path $root 'src\DialogsInternal.h') -Raw
    $includes = "/I`"$PSScriptRoot`" /I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $workerFlags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DSTRICT_TYPED_ITEMIDS /DUNICODE /D_UNICODE $includes"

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
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $workerFlags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestNewWindow.cpp`" /Fe:TestNewWindow.exe /link /OPT:REF user32.lib shlwapi.lib"
    if ($LASTEXITCODE -ne 0) { throw 'New window test build failed' }
    & (Join-Path $temp 'TestNewWindow.exe')
    if ($LASTEXITCODE -ne 0) { throw 'New window tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
