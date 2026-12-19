param(
    [string]$Notepad3Source,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$Notepad3Source) { $Notepad3Source = Join-Path $root 'src\Notepad3.cpp' }
$Notepad3Source = (Resolve-Path -LiteralPath $Notepad3Source).Path
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-main-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $source = Get-Content -LiteralPath $Notepad3Source -Raw
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"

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
