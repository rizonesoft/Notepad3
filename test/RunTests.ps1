param(
    [string[]]$Tests,
    [ValidateSet('harness', 'regression', 'unit', 'all')]
    [string]$Suite,
    [string[]]$Architecture = @('x86', 'x64'),
    [int]$ThrottleLimit = [Math]::Max(2, [Environment]::ProcessorCount / 2),
    [switch]$IncludeWindowTests,
    [switch]$Sanitize
)

$ErrorActionPreference = 'Stop'
if (!$Tests -and !$Suite) { throw 'Pass -Tests <runner names> or -Suite harness|regression|unit|all.' }
# pwsh -File passes a comma list as one string.
$Tests = @($Tests | ForEach-Object { $_ -split ',' } | ForEach-Object Trim | Where-Object { $_ })
$Architecture = @($Architecture | ForEach-Object { $_ -split ',' } | ForEach-Object Trim | Where-Object { $_ })
foreach ($arch in $Architecture) { if ($arch -notin 'x86', 'x64') { throw "Unknown architecture: $arch" } }

if ($Sanitize) {
    # cl.exe and link.exe append _CL_ and _LINK_ to every command line the runners issue.
    $env:_CL_ = '/fsanitize=address /Z7'
    $env:_LINK_ = '/DEBUG /INCREMENTAL:NO'
    # The runners start their executables outside the vcvars shell; the two runtime DLL names differ by architecture.
    $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $toolsVersion = (Get-Content -LiteralPath (Join-Path $vs 'VC\Auxiliary\Build\Microsoft.VCToolsVersion.default.txt') -TotalCount 1).Trim()
    $toolsBin = Join-Path $vs "VC\Tools\MSVC\$toolsVersion\bin"
    $env:PATH = "$toolsBin\Hostx64\x64;$toolsBin\Hostx86\x86;$env:PATH"
}

$folders = @{ harness = Join-Path $PSScriptRoot 'test_harness'; regression = Join-Path $PSScriptRoot 'test_regression'; unit = Join-Path $PSScriptRoot 'test_unit' }
# test_unit has one runner for all its Catch2 suites.
$filters = @{ harness = 'Test*.ps1'; regression = 'Test*.ps1'; unit = 'RunUnitTests.ps1' }
# Runners that create Win32 windows; they need approval on a shared desktop and run serially.
$windowTests = @('TestZoomTooltipPosition')

$runners = if ($Suite) {
    $selected = if ($Suite -eq 'all') { $folders.Keys } else { @($Suite) }
    $selected | ForEach-Object { Get-ChildItem -LiteralPath $folders[$_] -Filter $filters[$_] } | ForEach-Object FullName
} else {
    foreach ($name in $Tests) {
        $file = [IO.Path]::GetFileNameWithoutExtension($name) + '.ps1'
        $found = @($folders.Values | ForEach-Object { Join-Path $_ $file } | Where-Object { Test-Path -LiteralPath $_ })
        if ($found.Count -ne 1) { throw "Runner $file not found in test_harness, test_regression or test_unit." }
        $found[0]
    }
}

$parallelRuns = [Collections.Generic.List[object]]::new()
$serialRuns = [Collections.Generic.List[object]]::new()
$skipped = [Collections.Generic.List[string]]::new()
foreach ($runner in $runners) {
    $name = [IO.Path]::GetFileNameWithoutExtension($runner)
    $params = (Get-Command -Name $runner).Parameters
    $architectures = if ($params.ContainsKey('Architecture')) { $Architecture } else { @('default') }
    foreach ($arch in $architectures) {
        [string[]]$arguments = if ($arch -eq 'default') { @() } else { @('-Architecture', $arch) }
        $run = [pscustomobject]@{ Name = $name; Arch = $arch; Path = $runner; Arguments = $arguments }
        if ($name -in $windowTests) {
            if ($IncludeWindowTests) { $serialRuns.Add($run) } else { $skipped.Add("$name ($arch)") }
        } elseif ($params.ContainsKey('Windowless')) {
            if ($IncludeWindowTests) {
                $serialRuns.Add($run)
            } else {
                $run.Arguments = $arguments + '-Windowless'
                $parallelRuns.Add($run)
            }
        } else {
            $parallelRuns.Add($run)
        }
    }
}

$logDir = Join-Path $PSScriptRoot ('test_tmp\runs\' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
[void](New-Item -ItemType Directory -Force -Path $logDir)
$started = Get-Date

$invoke = {
    param($run, $logDir)
    $log = Join-Path $logDir "$($run.Name)-$($run.Arch).log"
    $timer = [Diagnostics.Stopwatch]::StartNew()
    & pwsh -NoProfile -File $run.Path @($run.Arguments) *> $log
    [pscustomobject]@{ Name = $run.Name; Arch = $run.Arch; ExitCode = $LASTEXITCODE; Seconds = [int]$timer.Elapsed.TotalSeconds; Log = $log }
}

$invokeText = $invoke.ToString()
Write-Host "Running $($parallelRuns.Count) runs with up to $ThrottleLimit in parallel; logs in $logDir"
$results = @($parallelRuns | ForEach-Object -ThrottleLimit $ThrottleLimit -Parallel {
    $invoke = [scriptblock]::Create($using:invokeText)
    & $invoke $_ $using:logDir
})
foreach ($run in $serialRuns) {
    Write-Host "Running $($run.Name) ($($run.Arch)) with windows"
    $results += & $invoke $run $logDir
}

$results | Sort-Object Name, Arch | Format-Table Name, Arch, @{ Name = 'Result'; Expression = { if ($_.ExitCode -eq 0) { 'pass' } else { "FAIL ($($_.ExitCode))" } } }, Seconds -AutoSize | Out-Host
foreach ($entry in $skipped) { Write-Host "Skipped (window test, pass -IncludeWindowTests): $entry" }
$failed = @($results | Where-Object ExitCode -ne 0)
foreach ($failure in $failed) {
    Write-Host "`n--- $($failure.Name) ($($failure.Arch)): $($failure.Log)"
    Get-Content -LiteralPath $failure.Log -Tail 15 | Out-Host
}
$summary = "`n{0} passed, {1} failed, {2} skipped in {3:N0} s" -f ($results.Count - $failed.Count), $failed.Count, $skipped.Count, ((Get-Date) - $started).TotalSeconds
Write-Host $summary -ForegroundColor $(if ($failed) { 'Red' } elseif ($skipped) { 'Yellow' } else { 'Green' })
if ($failed) { exit 1 }
