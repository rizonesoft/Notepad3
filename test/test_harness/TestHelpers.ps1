param(
    [string]$HelpersSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$HelpersSource) { $HelpersSource = Join-Path $root 'src\Helpers.cpp' }
$HelpersSource = (Resolve-Path -LiteralPath $HelpersSource).Path
$options = '/std:c++20 /EHa'
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-helpers-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $includes = "/I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`""
    $flags = "/nologo /utf-8 /O2 /Gy /MT /W4 /WX /DNDEBUG /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $includes"
    $notepadSource = Get-Content -LiteralPath (Join-Path $root 'src\Notepad3.cpp') -Raw
    $definition = [regex]::Match($notepadSource, '(?m)^static bool _ResolveSelectionForOpen\([^\r\n]*\)\r?\n\{')
    if (!$definition.Success) { throw 'Missing _ResolveSelectionForOpen' }
    $start = $definition.Index
    $body = $start + $definition.Length - 1
    $end = [regex]::Match($notepadSource.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing _ResolveSelectionForOpen end' }
    Set-Content -LiteralPath (Join-Path $temp 'ResolveSelectionForOpen.inc') -Encoding utf8 -Value $notepadSource.Substring($start, $body + $end.Index + 1 - $start)
    $start = $notepadSource.IndexOf('                std::wstring hyperlinkPath(',$notepadSource.IndexOf('bool HandleHotSpotURLClicked(', [StringComparison]::Ordinal), [StringComparison]::Ordinal)
    $end = $notepadSource.IndexOf('                bool success = false;', $start, [StringComparison]::Ordinal)
    if ($start -lt 0 -or $end -lt 0) { throw 'Missing hyperlink path preparation' }
    Set-Content -LiteralPath (Join-Path $temp 'HyperlinkPathPreparation.inc') -Encoding utf8 -Value $notepadSource.Substring($start, $end - $start)
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags $options /FI`"$PSScriptRoot\TestHelpersFaults.h`" `"$HelpersSource`" /Fo:Helpers.obj && cl /c $flags /std:c++20 /EHa `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl /c $flags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestHelpersAlloc.cpp`" /Fo:TestHelpersAlloc.obj && cl /c $flags /std:c++20 /EHsc `"$PSScriptRoot\TestSettings.cpp`" /Fo:TestSettings.obj && cl $flags /std:c++20 /EHs `"$PSScriptRoot\TestHelpers.cpp`" TestHelpersAlloc.obj Helpers.obj PathLib.obj TestSettings.obj /Fe:TestHelpers.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Helpers test build failed' }
    & (Join-Path $temp 'TestHelpers.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Helpers tests failed' }

    $source = Get-Content -LiteralPath $HelpersSource -Raw
    $diagnosticFunctions = foreach ($signature in @('static void _DiagnosticVLog(', 'void DiagLog(', 'void DbgLog(')) {
        $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
        if ($start -lt 0) { throw "Missing $signature" }
        $body = $source.IndexOf('{', $start)
        $end = [regex]::Match($source.Substring($body), '(?m)^}')
        if (!$end.Success) { throw "Missing end of $signature" }
        $function = $source.Substring($start, $body + $end.Index + 1 - $start)
        if ($signature -eq 'void DbgLog(') {
            "#if (defined(_DEBUG) || defined(DEBUG)) && !defined(NDEBUG)`n$function`n#endif"
        } else { $function }
    }
    $diagnosticSource = Join-Path $temp 'DiagnosticSelection.cpp'
    Set-Content -LiteralPath $diagnosticSource -Encoding utf8 -Value @(
        '#include <windows.h>', '#include <strsafe.h>', '#include <stdarg.h>',
        '#define COUNTOF(ar) ARRAYSIZE(ar)', '#define CONSTSTRGLEN(s) (COUNTOF(s)-1)',
        'void WINAPI TestOutputDebugStringW(LPCWSTR);',
        '#define OutputDebugStringW TestOutputDebugStringW',
        ($diagnosticFunctions -join "`n")
    )
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags /std:c++20 /EHsc `"$diagnosticSource`" /Fo:DiagnosticsRelease.obj && cl $flags /std:c++20 /EHsc `"$PSScriptRoot\TestDiagnostics.cpp`" DiagnosticsRelease.obj /Fe:TestDiagnosticsRelease.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Release diagnostics test build failed' }
    & (Join-Path $temp 'TestDiagnosticsRelease.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Release diagnostics tests failed' }

    $debugFlags = $flags.Replace('/DNDEBUG', '/D_DEBUG /DDEBUG')
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $debugFlags /std:c++20 /EHsc `"$diagnosticSource`" /Fo:DiagnosticsDebug.obj && cl $debugFlags /std:c++20 /EHsc `"$PSScriptRoot\TestDiagnostics.cpp`" DiagnosticsDebug.obj /Fe:TestDiagnosticsDebug.exe /link /OPT:REF /NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'Debug diagnostics test build failed' }
    & (Join-Path $temp 'TestDiagnosticsDebug.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Debug diagnostics tests failed' }

    $start = $source.IndexOf('HRESULT SetWindowAppUserModelID(', [StringComparison]::Ordinal)
    if ($start -lt 0) { throw 'Missing SetWindowAppUserModelID' }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw 'Missing SetWindowAppUserModelID end' }
    $appUserModel = $source.Substring($start, $body + $end.Index + 1 - $start)
    Set-Content -LiteralPath (Join-Path $temp 'AppUserModel.inc') -Encoding utf8 -Value $appUserModel
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl $flags /std:c++20 /EHsc /I`"$temp`" `"$PSScriptRoot\TestAppUserModel.cpp`" `"$PSScriptRoot\TestAppUserModelFakes.cpp`" /Fe:TestAppUserModel.exe /link /OPT:REF ole32.lib uuid.lib user32.lib"
    if ($LASTEXITCODE -ne 0) { throw 'AppUserModel test build failed' }
    & (Join-Path $temp 'TestAppUserModel.exe')
    if ($LASTEXITCODE -ne 0) { throw 'AppUserModel tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
