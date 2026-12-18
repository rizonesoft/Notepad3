param(
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64',
    [string[]]$Configuration = @('Debug', 'Release'),
    # Suite tags, such as helpers or minipath; all suites by default.
    [string[]]$Suites,
    [switch]$Sanitize
)

$ErrorActionPreference = 'Stop'
# pwsh -File passes a comma list as one string.
$Configuration = @($Configuration | ForEach-Object { $_ -split ',' } | ForEach-Object Trim | Where-Object { $_ })
$Suites = @($Suites | ForEach-Object { $_ -split ',' } | ForEach-Object Trim | Where-Object { $_ })
foreach ($config in $Configuration) { if ($config -notin 'Debug', 'Release') { throw "Unknown configuration: $config" } }
# RunTests.ps1 -Sanitize asks through _CL_; the asan presets set the flags instead, in build directories of their own.
if ($env:_CL_ -match 'fsanitize=address') { $Sanitize = $true }
Remove-Item -Path Env:_CL_, Env:_LINK_ -ErrorAction SilentlyContinue

# CMake and Ninja come with Visual Studio; vcvars puts them on the PATH.
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual C++ build tools not found' }
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
$labels = if ($Suites) { "-L `"^^($($Suites -join '|'))$`"" } else { '' }

# ctest captures Catch2's colours; colour its result lines instead. A test name can contain "error".
function Write-ResultLine([string]$line) {
    $color = switch -Regex ($line) {
        '^\s*Start\s+\d+:' { $null; break }
        '\sPassed\s|100% tests passed|All tests passed' { 'Green'; break }
        '\*\*\*(Failed|Exception|Timeout)|\bFAILED\b|tests failed out of|\berror [A-Z]+\d+|: error\b' { 'Red'; break }
        '\*\*\*Skipped|\bNot Run\b|\bwarning [A-Z]+\d+|: warning\b' { 'Yellow'; break }
        default { $null }
    }
    if ($color) { Write-Host $line -ForegroundColor $color } else { Write-Host $line }
}

$failed = [Collections.Generic.List[string]]::new()
foreach ($config in $Configuration) {
    $preset = "$Architecture-$(if ($Sanitize) { 'asan-' })$($config.ToLower())"
    Write-Host "=== $preset ===" -ForegroundColor Cyan
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$PSScriptRoot`" && cmake --preset $preset && cmake --build --preset $preset && ctest --preset $preset --no-tests=error --parallel $([Environment]::ProcessorCount) $labels" 2>&1 | ForEach-Object { Write-ResultLine "$_" }
    if ($LASTEXITCODE) { $failed.Add($preset) }
}
if ($failed) {
    Write-Host "Failed: $($failed -join ', ')" -ForegroundColor Red
    exit 1
}
Write-Host "All unit tests passed ($Architecture)." -ForegroundColor Green
