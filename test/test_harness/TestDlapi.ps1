param(
    [string]$DlapiSource,
    [switch]$Windowless,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$DlapiSource) { $DlapiSource = Join-Path $root 'src\Dlapi.cpp' }
$DlapiSource = (Resolve-Path -LiteralPath $DlapiSource).Path
$options = '/std:c++20 /EHa'
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-dlapi-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $includes = "/I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $flags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DSTRICT_TYPED_ITEMIDS /DUNICODE /D_UNICODE $includes"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags $options /FI`"$PSScriptRoot\TestDlapiFaults.h`" `"$DlapiSource`" /Fo:Dlapi.obj && cl /c $flags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl /c $flags /std:c++20 /EHsc `"$PSScriptRoot\TestSettings.cpp`" && cl $flags /std:c++20 /EHsc `"$PSScriptRoot\TestDlapi.cpp`" Dlapi.obj PathLib.obj TestSettings.obj /Fe:TestDlapi.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib comctl32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Dlapi test build failed' }
    if ($Windowless) {
        & (Join-Path $temp 'TestDlapi.exe') --windowless
    } else {
        & (Join-Path $temp 'TestDlapi.exe')
    }
    if ($LASTEXITCODE -ne 0) { throw "Dlapi tests failed: $LASTEXITCODE" }

    $dialogs = Get-Content -LiteralPath (Join-Path $root 'src\Dialogs.cpp') -Raw
    $browseHelper = $dialogs.IndexOf('static bool _BrowseDirectorySetting(', [StringComparison]::Ordinal)
    if ($browseHelper -lt 0) { throw 'Missing directory browse helper' }
    $browseBody = $dialogs.IndexOf('{', $browseHelper)
    $browseHelperEnd = [regex]::Match($dialogs.Substring($browseBody), '(?m)^}')
    if (!$browseHelperEnd.Success) { throw 'Missing directory browse helper end' }
    Set-Content -LiteralPath (Join-Path $temp 'BrowseDirectorySetting.inc') -Encoding utf8 -Value $dialogs.Substring($browseHelper, $browseBody + $browseHelperEnd.Index + 1 - $browseHelper)
    $descriptor = [regex]::Match($dialogs, '(?ms)^struct DirListDialog \{.*?^\};')
    if (!$descriptor.Success) { throw 'Missing DirListDialog' }
    $fillHelper = $dialogs.IndexOf('static bool _DirListDlg_Fill(', [StringComparison]::Ordinal)
    if ($fillHelper -lt 0) { throw 'Missing directory-list fill helper' }
    $fillBody = $dialogs.IndexOf('{', $fillHelper)
    $fillHelperEnd = [regex]::Match($dialogs.Substring($fillBody), '(?m)^}')
    if (!$fillHelperEnd.Success) { throw 'Missing directory-list fill helper end' }
    Set-Content -LiteralPath (Join-Path $temp 'DirListDialog.inc') -Encoding utf8 -Value @(
        $descriptor.Value,
        $dialogs.Substring($fillHelper, $fillBody + $fillHelperEnd.Index + 1 - $fillHelper)
    )
    $proc = $dialogs.IndexOf('static INT_PTR CALLBACK DirListDlgProc(', [StringComparison]::Ordinal)
    if ($proc -lt 0) { throw 'Missing DirListDlgProc' }
    $procEnd = $dialogs.IndexOf('bool OpenWithDlg(', $proc, [StringComparison]::Ordinal)
    if ($procEnd -lt 0) { throw 'Missing end of DirListDlgProc' }
    $fillCall = 'if (!_DirListDlg_Fill(data)) {'
    $init = $dialogs.IndexOf('if (!DirList_Init(data->list, nullptr))', $proc, [StringComparison]::Ordinal)
    if ($init -lt 0 -or $init -ge $procEnd) { throw 'Missing directory-list initialization' }
    $initFill = $dialogs.IndexOf($fillCall, $init, [StringComparison]::Ordinal)
    if ($initFill -lt 0 -or $initFill -ge $procEnd) { throw 'Missing directory-list initialization fill' }
    $end = $dialogs.IndexOf('}', $dialogs.IndexOf('return TRUE;', $initFill, [StringComparison]::Ordinal)) + 1
    Set-Content -LiteralPath (Join-Path $temp 'DirListInit.inc') -Encoding utf8 -Value $dialogs.Substring($init, $end - $init)
    $browse = $dialogs.IndexOf($fillCall, $end, [StringComparison]::Ordinal)
    if ($browse -lt 0 -or $browse -ge $procEnd) { throw 'Missing directory-list browse' }
    $end = $dialogs.IndexOf('}', $dialogs.IndexOf('return TRUE;', $browse, [StringComparison]::Ordinal)) + 1
    Set-Content -LiteralPath (Join-Path $temp 'DirListBrowse.inc') -Encoding utf8 -Value $dialogs.Substring($browse, $end - $browse)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestDirectoryListDialogs.cpp`" /Fe:TestDirectoryListDialogs.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Directory-list dialog test build failed' }
    & (Join-Path $temp 'TestDirectoryListDialogs.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Directory-list dialog tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
