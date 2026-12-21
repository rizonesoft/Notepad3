#requires -Version 7.0

<#
.SYNOPSIS
    Checks the DLL import tables of the Notepad3, MiniPath and np3encrypt release binaries.
.DESCRIPTION
    Reads each binary's imports with Visual Studio's dumpbin and fails on a C/C++ runtime DLL (the
    binaries link the static runtime, /MT), on any delay-loaded DLL, and on a direct import
    missing from the binary's allowlist below. Checks DLLs only, not functions: the
    function list changes with nearly every code change. A DLL loaded with LoadLibrary is not seen.
    Exit 1 on any finding.
.PARAMETER Path
    Binaries or wildcard patterns to check; several are passed as positional arguments. Default:
    Notepad3.exe, minipath.exe and np3encrypt.exe in every Bin\Release_* folder. A binary's allowlist
    is chosen by its file name.
#>
param(
    # Under pwsh -File, -Path takes one value; pass several without -Path.
    [Parameter(ValueFromRemainingArguments)]
    [string[]]$Path
)
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path

# Windows system DLLs only. Adding one is a review decision: it must exist on every supported Windows.
$allowed = @{
    'notepad3.exe'   = @('advapi32.dll', 'api-ms-win-core-path-l1-1-0.dll', 'bcrypt.dll', 'comctl32.dll', 'comdlg32.dll',
                         'gdi32.dll', 'imm32.dll', 'kernel32.dll', 'ntdll.dll', 'ole32.dll', 'oleaut32.dll', 'shell32.dll',
                         'shlwapi.dll', 'user32.dll', 'uxtheme.dll')
    'minipath.exe'   = @('advapi32.dll', 'comctl32.dll', 'comdlg32.dll', 'gdi32.dll', 'kernel32.dll', 'ntdll.dll', 'ole32.dll',
                         'psapi.dll', 'shell32.dll', 'shlwapi.dll', 'user32.dll', 'uxtheme.dll')
    'np3encrypt.exe' = @('bcrypt.dll', 'kernel32.dll')
}
$runtime = '^(vcruntime|msvcp|ucrtbase|api-ms-win-crt-)'

$vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -products * -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$dumpbin = Get-ChildItem -Path (Join-Path $vs 'VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe') | Sort-Object FullName | Select-Object -Last 1
if (!$dumpbin) { Write-Host "ERROR  dumpbin not found under $vs (Visual Studio component 'MSVC build tools')"; exit 1 }

if (!$Path) {
    $Path = foreach ($name in $allowed.Keys) { Join-Path $repo "Bin\Release_*\$name" }
}
$files = foreach ($pattern in $Path) {
    $found = @(Get-ChildItem -Path $pattern -File -ErrorAction SilentlyContinue)
    if (!$found) { Write-Host "ERROR  no file matches $pattern"; exit 1 }
    $found
}

$findings = foreach ($file in $files | Sort-Object FullName -Unique) {
    $name = $file.Name.ToLowerInvariant()
    if (!$allowed.ContainsKey($name)) { "ERROR  $($file.FullName): no allowlist for $name"; continue }
    $out = & $dumpbin.FullName /nologo /imports $file.FullName 2>&1
    if ($LASTEXITCODE -ne 0) { "ERROR  $($file.FullName): dumpbin exit $LASTEXITCODE"; continue }
    $section = $null
    $direct = [Collections.Generic.List[string]]::new()
    $delayed = [Collections.Generic.List[string]]::new()
    foreach ($line in $out) {
        # dumpbin indents a DLL name by four spaces; its functions and table addresses are indented further.
        if ($line -match 'Section contains the following delay load imports') { $section = $delayed; continue }
        if ($line -match 'Section contains the following imports') { $section = $direct; continue }
        if ($line -match '^\s*Summary\s*$') { $section = $null; continue }
        if ($null -ne $section -and $line -match '^    (\S+)\s*$') { $section.Add($Matches[1].ToLowerInvariant()) }
    }
    if (!$direct.Count) { "ERROR  $($file.FullName): no import section found (unexpected dumpbin output)"; continue }
    foreach ($dll in $direct + $delayed | Sort-Object -Unique) {
        if ($dll -match $runtime) { "ERROR  $($file.FullName): imports the C/C++ runtime DLL $dll (link /MT)" }
    }
    foreach ($dll in $delayed | Where-Object { $_ -notmatch $runtime }) {
        "ERROR  $($file.FullName): delay-loads $dll (a missing export fails at the first call, not at startup)"
    }
    foreach ($dll in $direct | Where-Object { $_ -notmatch $runtime -and $_ -notin $allowed[$name] }) {
        "ERROR  $($file.FullName): imports $dll, which is not on the allowlist of $name"
    }
}
$findings | ForEach-Object { Write-Host $_ }
$count = @($files | Sort-Object FullName -Unique).Count
if ($findings) {
    Write-Host "FAILED  $(@($findings).Count) findings in $count binaries"
    exit 1
}
Write-Host "Imports OK ($count binaries)"
