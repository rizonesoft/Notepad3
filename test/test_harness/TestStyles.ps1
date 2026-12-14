param(
    [string]$StylesSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$StylesSource) { $StylesSource = Join-Path $root 'src\Styles.cpp' }
$StylesSource = (Resolve-Path -LiteralPath $StylesSource).Path
$options = '/std:c++20 /EHa'
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-styles-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $source = Get-Content -LiteralPath $StylesSource -Raw
    $registry = [regex]::Match($source, '(?ms)^static PEDITLEXER g_pLexArray\[\] = \{.*?^\};')
    if (!$registry.Success) { throw 'Missing lexer registry' }
    $functions = foreach ($name in @('Style_StrHasAttributeEx', 'Style_StrHasAttribute', 'Style_SniffShebang', 'Style_MatchLexer', 'Style_WildcardMatchLexer',
            'Style_MaybeBinaryFile', 'Style_GetFileFilterStr', 'Style_StrGetSizeInt', 'Style_StrGetCase')) {
        $start = [regex]::Match($source, "(?m)^(?:static\s+)?(?:__forceinline\s+)?(?:bool|void|PEDITLEXER|std::optional<int>)\s+$name\(")
        if (!$start.Success) { throw "Missing $name" }
        $body = $source.IndexOf('{', $start.Index)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing $name end" }
        $source.Substring($start.Index, $body + $end.Index + 1 - $start.Index)
    }
    $selection = Join-Path $temp ('StyleSelection' + [IO.Path]::GetExtension($StylesSource))
    $selectionSource = @(
        '#include "Helpers.h"', '#include "Styles.h"', '#include "resource.h"',
        '#define SciCall_GetText TestSciGetText', 'void TestSciGetText(size_t length, char* text);',
        '#define GetLngString TestGetLngString', 'int TestGetLngString(UINT id, LPWSTR text, int capacity);',
        '#define PrepareFilterStr TestPrepareFilterStr', 'void TestPrepareFilterStr(LPWSTR filter);',
        '#define Style_GetCurrentLexerPtr TestCurrentLexerPtr', 'PEDITLEXER TestCurrentLexerPtr();',
        '#define Path_FindExtensionPath TestFindExtension', 'LPCWSTR TestFindExtension(LPCWSTR path);',
        $registry.Value, ($functions -join "`n")
    )
    Set-Content -LiteralPath $selection -Value $selectionSource -Encoding utf8
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $includes = '/I"%~2\src" /I"%~2\scintilla\include" /I"%~2\lexilla" /I"%~2\lexilla\include"'
    $flags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $includes"
    $lexerSources = @(Get-ChildItem -LiteralPath (Join-Path $root 'src\StyleLexers') -Filter 'styleLex*.cpp' -File)
    $commands = @('@echo off', "cl /c $flags $options `"%~1`" /Fo:Styles.obj || exit /b 1")
    $objects = @('Styles.obj')
    for ($i = 0; $i -lt $lexerSources.Count; ++$i) {
        $object = "Lexer$i.obj"
        $relative = $lexerSources[$i].FullName.Substring($root.Length)
        $commands += "cl /c $flags /std:c++20 /EHa `"%~2$relative`" /Fo:$object || exit /b 1"
        $objects += $object
    }
    $commands += "cl $flags /std:c++20 /EHsc `"%~2\test\test_harness\TestStyles.cpp`" $($objects -join ' ') /Fe:TestStyles.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shlwapi.lib"
    $buildScript = Join-Path $temp 'BuildStyles.cmd'
    Set-Content -LiteralPath $buildScript -Value $commands -Encoding utf8
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && call `"$buildScript`" `"$selection`" `"$root`""
    if ($LASTEXITCODE -ne 0) { throw 'Styles test build failed' }
    & (Join-Path $temp 'TestStyles.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Styles tests failed' }

    $themeFunctions = foreach ($signature in @('static void _PrepareThemeFilter(', 'static void _ReportExportFailure(', 'bool Style_Import(', 'bool Style_Export(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    Set-Content -LiteralPath (Join-Path $temp 'ThemeDialogs.inc') -Encoding utf8 -Value ($themeFunctions -join "`n")
    $themeIncludes = "/I`"$temp`" /I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $themeFlags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $themeIncludes"
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $themeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestThemeDialogs.cpp`" /Fe:TestThemeDialogs.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib user32.lib shlwapi.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Theme dialog test build failed' }
    & (Join-Path $temp 'TestThemeDialogs.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Theme dialog tests failed' }

    $tableStart = $source.IndexOf('struct THEMEFILES {', [StringComparison]::Ordinal)
    $modifiedStart = $source.IndexOf('void Style_SetThemeModified()', $tableStart, [StringComparison]::Ordinal)
    if ($tableStart -lt 0 -or $modifiedStart -lt 0) { throw 'Missing theme table' }
    $modifiedEnd = [regex]::Match($source.Substring($modifiedStart), '(?m)^}')
    $table = $source.Substring($tableStart, $modifiedStart + $modifiedEnd.Index + 1 - $tableStart)
    $pathFunctions = foreach ($signature in @('unsigned ThemeItems_CountOf(', 'void ThemesItems_Init(', 'void ThemesItems_Release(',
            'unsigned ThemesItems_MaxIndex(', 'static bool _BuildThemesDirectoryPath(std::wstring&',
            'static void _FillThemesMenuTable(', 'static void _ReportExportFailure(', 'bool Style_DynamicThemesMenuCmd(', 'bool Style_ImportTheme(', 'bool Style_SaveSettings(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $source.Substring($start, $body + $end.Index + 1 - $start)
    }
    $importStart = $source.IndexOf('bool Style_ImportFromFile(LPCWSTR path)', [StringComparison]::Ordinal)
    $importBody = $source.IndexOf('{', $importStart)
    $importEnd = [regex]::Match($source.Substring($importBody), '(?m)^}')
    if ($importStart -lt 0 -or !$importEnd.Success) { throw 'Missing theme file import' }
    $importFunction = $source.Substring($importStart, $importBody + $importEnd.Index + 1 - $importStart).Replace('bool Style_ImportFromFile(', 'static bool TestRealImport(')
    $exportStart = $source.IndexOf('bool Style_ExportToFile(LPCWSTR path, bool bForceAll)', [StringComparison]::Ordinal)
    $exportBody = $source.IndexOf('{', $exportStart)
    $exportEnd = [regex]::Match($source.Substring($exportBody), '(?m)^}')
    if ($exportStart -lt 0 -or !$exportEnd.Success) { throw 'Missing theme file export' }
    $exportFunction = $source.Substring($exportStart, $exportBody + $exportEnd.Index + 1 - $exportStart).Replace('bool Style_ExportToFile(', 'static bool TestRealExport(')
    Set-Content -LiteralPath (Join-Path $temp 'ThemePaths.inc') -Encoding utf8 -Value ($table + "`n" + ($pathFunctions -join "`n") + "`n" + $importFunction + "`n" + $exportFunction)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $themeFlags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl $themeFlags /std:c++20 /EHsc `"$PSScriptRoot\TestThemePaths.cpp`" PathLib.obj /Fe:TestThemePaths.exe /link /OPT:REF shell32.lib shlwapi.lib pathcch.lib ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Theme path test build failed' }
    & (Join-Path $temp 'TestThemePaths.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Theme path tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
