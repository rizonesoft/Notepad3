param(
    [string]$PathLibSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$PathLibSource) { $PathLibSource = Join-Path $root 'src\PathLib.cpp' }
$PathLibSource = (Resolve-Path -LiteralPath $PathLibSource).Path
$source = Get-Content -LiteralPath $PathLibSource -Raw
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-pathlib-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $includes = "/I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $flags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $includes"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags /std:c++20 /EHa /FI`"$PSScriptRoot\TestPathLibEnvFaults.h`" `"$PathLibSource`" /Fo:PathLib.obj && cl /c $flags /std:c++20 /EHa `"$PSScriptRoot\TestPathLibCpp.cpp`" /Fo:TestPathLibCpp.obj && cl /c $flags /std:c++20 /EHsc `"$PSScriptRoot\TestSettings.cpp`" /Fo:TestSettings.obj && cl $flags /std:c++20 /EHsc `"$PSScriptRoot\TestPathLib.cpp`" PathLib.obj TestPathLibCpp.obj TestSettings.obj /Fe:TestPathLib.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'PathLib test build failed' }
    & (Join-Path $temp 'TestPathLib.exe')
    if ($LASTEXITCODE -ne 0) { throw 'PathLib tests failed' }

    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc `"$PSScriptRoot\TestPathBrowse.cpp`" PathLib.obj TestPathLibCpp.obj TestSettings.obj /Fe:TestPathBrowse.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Directory browse test build failed' }
    & (Join-Path $temp 'TestPathBrowse.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Directory browse tests failed' }

    $config = Get-Content -LiteralPath (Join-Path $root 'src\Config\Config.cpp') -Raw
    $functions = @('static bool _PrepareDefaultDirectory(', 'static void _LoadRedirectDefaultDirectory(', 'static bool _LoadToolSetting(', 'static bool _LoadDirectorySetting(', 'static bool _SavePathSettingText(', 'static bool _MRU_IsSame(', 'bool MRU_Add(', 'static bool _MRU_FindPathChecked(', 'bool MRU_FindPath(',
        'static bool _MRU_StorePath(', 'bool MRU_AddPathChecked(', 'bool MRU_AddPath(',
        'bool MRU_Load(', 'bool MRU_MergeSave(', 'void AddFilePathToRecentDocs(')
    $extracted = foreach ($name in $functions) {
        $marker = $config.IndexOf($name, [StringComparison]::Ordinal)
        if ($marker -lt 0) { throw "Missing $name" }
        $start = $config.LastIndexOf("`n", $marker) + 1
        $body = $config.IndexOf('{', $marker)
        $end = [regex]::Match($config.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end for $name" }
        $config.Substring($start, $body + $end.Index + 1 - $start)
    }
    $mruSave = $config.IndexOf('void MRU_Save(', [StringComparison]::Ordinal)
    if ($mruSave -lt 0) { throw 'Missing MRU_Save' }
    $mruSaveEnd = [regex]::Match($config.Substring($mruSave), '(?m)^}')
    if (!$mruSaveEnd.Success) { throw 'Missing end for MRU_Save' }
    $extracted += $config.Substring($mruSave, $mruSaveEnd.Index + 1).Replace('void MRU_Save(', 'void TestMruSave(')
    Set-Content -LiteralPath (Join-Path $temp 'Persistence.inc') -Encoding utf8 -Value ($extracted -join "`n`n")
    $directorySaveStart = $config.IndexOf('    if (!StrEqualsOrdinalI(Settings.OpenWithDir.c_str()', [StringComparison]::Ordinal)
    if ($directorySaveStart -lt 0) { throw 'Missing directory settings save block' }
    $directorySaveEnd = $config.IndexOf('    SAVE_SETTING(PathNameFormat);', $directorySaveStart, [StringComparison]::Ordinal)
    if ($directorySaveEnd -lt 0) { throw 'Missing directory settings save block end' }
    Set-Content -LiteralPath (Join-Path $temp 'DirectorySettingsSave.inc') -Encoding utf8 -Value $config.Substring($directorySaveStart, $directorySaveEnd - $directorySaveStart)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestPathPersistence.cpp`" PathLib.obj TestPathLibCpp.obj /Fe:TestPathPersistence.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Persistence test build failed' }
    & (Join-Path $temp 'TestPathPersistence.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Persistence tests failed' }

    $fallbackSignatures = @('void ReportIniFileError(', 'bool CreateIniFile(', 'static bool _IniFileMayExist(', 'static bool _CheckAndSetIniFile(', 'static void _SetIniFileFallback(', 'static DWORD _ReadIniRedirect(', 'static bool _HandleIniFileRedirect(', 'bool FindIniFile(', 'bool TestIniFile(', 'void CmdSaveSettingsNow(', 'static bool _IsLoadOnlyIniFile(')
    $fallbackFunctions = foreach ($signature in $fallbackSignatures) {
        $start = $config.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $config.IndexOf('{', $start)
        $end = [regex]::Match($config.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $config.Substring($start, $body + $end.Index + 1 - $start)
    }
    # The real CreateIniFile is tested under its own name; the redirect keeps the harness's fake.
    $fallbackFunctions[1] = $fallbackFunctions[1].Replace('bool CreateIniFile(', 'static bool TestRealCreateIni(')
    $fallbackFunctions[3] = $fallbackFunctions[3].Replace('static bool _CheckAndSetIniFile(', 'static bool TestRealCheckIni(')
    $stackStart = $config.IndexOf('static LPCSTR s_OpenStackNames', [StringComparison]::Ordinal)
    $closeStart = $config.IndexOf('bool CloseSettingsFile(', [StringComparison]::Ordinal)
    if ($stackStart -lt 0 -or $closeStart -lt $stackStart) { throw 'Missing settings opener stack' }
    $closeBody = $config.IndexOf('{', $closeStart)
    $closeEnd = [regex]::Match($config.Substring($closeBody), '(?m)^}')
    if (!$closeEnd.Success) { throw 'Missing CloseSettingsFile end' }
    $fallbackFunctions += $config.Substring($stackStart, $closeBody + $closeEnd.Index + 1 - $stackStart)
    Set-Content -LiteralPath (Join-Path $temp 'IniFallback.inc') -Encoding utf8 -Value ($fallbackFunctions -join "`n")
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestIniFallback.cpp`" PathLib.obj TestPathLibCpp.obj /Fe:TestIniFallback.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'INI fallback test build failed' }
    & (Join-Path $temp 'TestIniFallback.exe')
    if ($LASTEXITCODE -ne 0) { throw 'INI fallback tests failed' }

    $start = $source.IndexOf('bool PTHAPI Path_CreateDeskLnk(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing Path_CreateDeskLnk' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing Path_CreateDeskLnk end' }
    $function = $source.Substring($start, $body + $end.Index + 1 - $start)
    Set-Content -LiteralPath (Join-Path $temp 'DesktopLink.inc') -Encoding utf8 -Value $function
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestDesktopLink.cpp`" `"$PSScriptRoot\TestDesktopLinkFakes.cpp`" PathLib.obj TestPathLibCpp.obj /Fe:TestDesktopLink.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Desktop shortcut test build failed' }
    & (Join-Path $temp 'TestDesktopLink.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Desktop shortcut tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
