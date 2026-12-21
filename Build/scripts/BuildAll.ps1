# Build All Configurations for Notepad3
# Usage: .\BuildAll.ps1 [-Configuration Release|Debug] [-Clean] [-WhatIf]
#
# Runs Build.ps1 for each platform: Win32, x64, x64_AVX2 (Release only), ARM64

param(
    [ValidateSet("Release", "Debug")]
    [string]$Configuration = "Release",
    [switch]$Clean = $false,
    [switch]$WhatIf = $false
)

$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path
$BuildScript = Join-Path $ScriptDir "Build.ps1"

# The solution has no Debug_AVX2 configuration
$platforms = @("Win32", "x64", "x64_AVX2", "ARM64")
if ($Configuration -eq "Debug") {
    $platforms = @("Win32", "x64", "ARM64")
}
$results = @{}

foreach ($platform in $platforms) {
    Write-Host ""
    Write-Host "========================================" -ForegroundColor Yellow
    Write-Host "Building: $platform $Configuration" -ForegroundColor Yellow
    Write-Host "========================================" -ForegroundColor Yellow

    & $BuildScript -Platform $platform -Configuration $Configuration -Clean:$Clean -WhatIf:$WhatIf
    $results[$platform] = ($LASTEXITCODE -eq 0)
}

# Summary
Write-Host ""
Write-Host "========================================" -ForegroundColor White
Write-Host "Build Summary" -ForegroundColor White
Write-Host "========================================" -ForegroundColor White

foreach ($platform in $platforms) {
    $status = if ($results[$platform]) { "SUCCESS" } else { "FAILED" }
    $color = if ($results[$platform]) { "Green" } else { "Red" }
    Write-Host "$platform $Configuration : $status" -ForegroundColor $color
}

$failed = @($results.Values | Where-Object { -not $_ })
if ($failed.Count -gt 0) {
    Write-Host ""
    Write-Host "$($failed.Count) build(s) failed!" -ForegroundColor Red
    exit 1
}

Write-Host ""
Write-Host "All builds completed successfully!" -ForegroundColor Green
exit 0
