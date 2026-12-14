param(
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$miniPath = Join-Path $root 'minipath\src'
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-minipath-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)
try {
    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $flags = "/nologo /utf-8 /O2 /MT /W4 /WX /std:c++20 /EHsc /DNDEBUG /DUNICODE /D_UNICODE /D_WINDOWS /DMUI_BASE_LNG_EN_US /DD_NP3_WIN10_DARK_MODE /DSTRICT_TYPED_ITEMIDS /I`"$miniPath`""
    $faults = "/FI`"$PSScriptRoot\TestMiniPathFaults.h`""
    # PathLib.cpp and IniFile.cpp define NOMINMAX without a value, MiniPath's units as 1.
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /c $flags $faults `"$miniPath\Helpers.cpp`" /Fo:Helpers.obj && cl /c $flags $faults `"$miniPath\Config.cpp`" /Fo:Config.obj && cl /c $flags /DNOMINMAX= $faults `"$root\src\PathLib.cpp`" /Fo:PathLib.obj && cl /c $flags /DNOMINMAX= $faults `"$root\src\Config\IniFile.cpp`" /Fo:IniFile.obj && cl $flags `"$PSScriptRoot\TestMiniPath.cpp`" Helpers.obj Config.obj PathLib.obj IniFile.obj /Fe:TestMiniPath.exe /link /OPT:REF shell32.lib shlwapi.lib ole32.lib uuid.lib user32.lib advapi32.lib gdi32.lib comctl32.lib uxtheme.lib psapi.lib pathcch.lib"
    if ($LASTEXITCODE -ne 0) { throw 'MiniPath test build failed' }
    & (Join-Path $temp 'TestMiniPath.exe')
    if ($LASTEXITCODE -ne 0) { throw "MiniPath tests failed: $LASTEXITCODE" }
} finally {
    Remove-Item -LiteralPath $temp -Recurse -Force
}
