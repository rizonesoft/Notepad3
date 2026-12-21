#requires -Version 7.0

<#
.SYNOPSIS
    Checks the first-party C++ idioms of Notepad3 and MiniPath with clang-tidy.
.DESCRIPTION
    Runs Visual Studio's bundled clang-tidy with src\.clang-tidy and minipath\.clang-tidy on every
    first-party .cpp file, for x64 Release and x86 Debug defines, so both architectures and _DEBUG code
    are seen. Vendored .cpp files are not passed (see the agent-trail source layout); vendored headers
    are excluded by the configs. A second pass runs the byte-wise memory checks with --system-headers,
    which ZeroMemory and CopyMemory need as SDK macros. Exit 1 on any finding or compile error.
.PARAMETER Fix
    Apply clang-tidy's fixes. Review them: modernize-use-using can drop const qualifiers, and
    misc-include-cleaner removes includes whose use it cannot see; link afterwards.
.PARAMETER Path
    Check these .cpp files with the src project's flags instead of the first-party sources.
#>
param(
    [switch]$Fix,
    [string[]]$Path
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -products * -latest -property installationPath
$tidy = Join-Path $vs 'VC\Tools\Llvm\x64\bin\clang-tidy.exe'
if (!(Test-Path -LiteralPath $tidy)) { Write-Host "ERROR  clang-tidy not found: $tidy (Visual Studio component 'C++ Clang tools')"; exit 1 }

$common = @('UNICODE', '_UNICODE', 'MUI_BASE_LNG_EN_US', 'STRICT_TYPED_ITEMIDS',
    '_WIN32_WINNT=0x0A00', 'WINVER=0x0A00', 'NTDDI_VERSION=0x0A000006')
$projects = @(
    @{ Dir = 'src'; Defines = @('STATIC_BUILD'); Include = @('src', 'scintilla\include', 'lexilla', 'lexilla\include')
       Files = @('src\*.cpp', 'src\StyleLexers\*.cpp', 'src\Config\Config.cpp', 'src\Config\IniFile.cpp', 'src\crypto\crypto.cpp', 'src\DarkMode\DarkMode.cpp',
                   'src\tinyexprcpp\np3tinyexpr.cpp', 'src\uchardet\EncodingDetection.cpp',
                   'src\uchardet\UchardetAdapter.cpp') },
    @{ Dir = 'minipath'; Defines = @('_WINDOWS'); Include = @('minipath\src'); Files = @('minipath\src\*.cpp') }
)
if ($Path) { $projects = @($projects[0]); $projects[0].Files = $Path }
$configs = @(
    @{ Target = 'x86_64-pc-windows-msvc'; Defines = @('_WIN64', 'NDEBUG') },
    @{ Target = 'i686-pc-windows-msvc'; Defines = @('WIN32', '_DEBUG', 'DEBUG') }
)
$runId = 0
$runs = foreach ($p in $projects) {
    $files = foreach ($pattern in $p.Files) {
        $found = @(Get-ChildItem -Path ([IO.Path]::Combine($repo, $pattern)))
        if (!$found) { Write-Host "ERROR  no file matches $pattern"; exit 1 }
        $found.FullName
    }
    foreach ($c in $configs) {
        $flags = @('--driver-mode=cl', '/std:c++20', '/EHsc', "--target=$($c.Target)") +
            (($common + $p.Defines + $c.Defines) | ForEach-Object { "/D$_" }) +
            ($p.Include | ForEach-Object { '/I' + (Join-Path $repo $_) })
        foreach ($f in $files) { [pscustomobject]@{ Id = $runId++; File = $f; Flags = $flags } }
    }
}
# Fixes are exported and applied once: the runs are parallel, and a file is seen once per target, a header once per includer.
$fixDir = if ($Fix) { (New-Item -ItemType Directory -Path (Join-Path ([IO.Path]::GetTempPath()) "np3-tidy-fixes-$PID")).FullName }
$results = $runs | ForEach-Object -ThrottleLimit ([Environment]::ProcessorCount) -Parallel {
    $fixArg = @(if ($using:fixDir) { '--export-fixes=' + (Join-Path $using:fixDir "$($_.Id).yaml") }) # an array: a splatted string passes its characters
    $out = @(& $using:tidy --quiet @fixArg $_.File -- @($_.Flags) 2>&1)
    $exit = $LASTEXITCODE
    # --checks=-* replaces the configured checks, which would report inside SDK headers with this flag.
    $out += & $using:tidy --quiet --system-headers '--checks=-*,bugprone-undefined-memory-manipulation,bugprone-suspicious-memory-comparison' $_.File -- @($_.Flags) 2>&1
    if ($LASTEXITCODE -ne 0) { $exit = $LASTEXITCODE }
    [pscustomobject]@{ File = $_.File; Exit = $exit; Lines = @($out | Where-Object { "$_" -match ': (error|warning):' } | ForEach-Object { "$_" }) }
}
if ($Fix) {
    & (Join-Path (Split-Path $tidy) 'clang-apply-replacements.exe') $fixDir
    $applyExit = $LASTEXITCODE
    Remove-Item -LiteralPath $fixDir -Recurse -Force
    if ($applyExit -ne 0) { Write-Host "ERROR  clang-apply-replacements failed: $applyExit"; exit 1 }
}
$findings = $results | ForEach-Object Lines | Sort-Object -Unique
$failed = @($results | Where-Object { $_.Exit -ne 0 })
$findings | ForEach-Object { Write-Host $_ }
$failed | Where-Object { !$_.Lines } | ForEach-Object { Write-Host "ERROR  clang-tidy exit $($_.Exit) without a finding: $($_.File)" }
if ($failed.Count -or $findings) {
    Write-Host "FAILED  $(@($findings).Count) findings in $($failed.Count) of $($results.Count) runs"
    exit 1
}
Write-Host "C++ idioms OK ($($results.Count) runs)"
