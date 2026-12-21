#requires -Version 7.0

<#
.SYNOPSIS
    Checks that LoadSettings() and _SaveSettings() in src\Config\Config.cpp cover the same [Settings] keys.
.DESCRIPTION
    Each setting is written once for loading and once for saving. Reports a key that only one of the two
    functions names, a key that only one of them maps as an encoding, and a SETTINGS_T member (src\TypeDefs.h)
    that one of them never mentions. Keys are the LOAD_*/SAVE_* macro arguments and every literal that follows
    IniSecSettings. Exit 1 on any finding.
#>
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path

function Get-Body([string]$text, [string]$signature) {
    # A function ends at the first '}' in column 0 after its signature.
    $m = [regex]::Match($text, "(?ms)^$signature[^\n]*\n\{(.*?)^\}")
    if (!$m.Success) { Write-Host "ERROR  function not found: $signature"; exit 1 }
    $m.Groups[1].Value -replace '(?m)^\s*#\s*define\b.*(\\\r?\n.*)*', '' -replace '//[^\n]*', ''
}

$config = Get-Content -Raw -LiteralPath (Join-Path $repo 'src\Config\Config.cpp')
$load = Get-Body $config 'void LoadSettings\('
$save = Get-Body $config 'static bool _SaveSettings\('

# The plain macros store a value by its member type, so only the encoding mapping can disagree.
$loadType = @{}
foreach ($m in [regex]::Matches($load, '\bLOAD_(ENCODING_)?SETTING\(\s*(\w+)')) { $loadType[$m.Groups[2].Value] = $m.Groups[1].Success ? 'an encoding' : 'a value' }
$saveType = @{}
foreach ($m in [regex]::Matches($save, '\bSAVE_(ENCODING_)?SETTING\(\s*(\w+)')) { $saveType[$m.Groups[2].Value] = $m.Groups[1].Success ? 'an encoding' : 'a value' }

$literal = 'IniSecSettings\s*,\s*L"(\w+)"'
$loadKeys = @($loadType.Keys) + @([regex]::Matches($load, $literal) | ForEach-Object { $_.Groups[1].Value }) | Sort-Object -Unique
$saveKeys = @($saveType.Keys) + @([regex]::Matches($save, $literal) | ForEach-Object { $_.Groups[1].Value }) | Sort-Object -Unique
if ($loadType.Count -eq 0 -or $saveType.Count -eq 0) { Write-Host 'ERROR  no LOAD_*/SAVE_* macro calls found'; exit 1 }

$findings = @()
$findings += $loadKeys | Where-Object { $_ -notin $saveKeys } | ForEach-Object { "key '$_' is loaded but not saved" }
$findings += $saveKeys | Where-Object { $_ -notin $loadKeys } | ForEach-Object { "key '$_' is saved but not loaded" }
foreach ($key in $loadType.Keys) {
    if ($saveType.ContainsKey($key) -and $saveType[$key] -ne $loadType[$key]) {
        $findings += "key '$key' is loaded as $($loadType[$key]) but saved as $($saveType[$key])"
    }
}

$typeDefs = Get-Content -Raw -LiteralPath (Join-Path $repo 'src\TypeDefs.h')
$struct = [regex]::Match($typeDefs, '(?s)struct SETTINGS_T \{(.*?)\n\};')
if (!$struct.Success) { Write-Host 'ERROR  SETTINGS_T not found in src\TypeDefs.h'; exit 1 }
$members = [regex]::Matches(($struct.Groups[1].Value -replace '//[^\n]*', ''), '(?m)^\s*[\w:<>\*\s]+?\b(\w+)\s*(?:\[[^\]]*\])?\s*(?:=[^;]+)?;') |
    ForEach-Object { $_.Groups[1].Value }
foreach ($member in $members) {
    if ($load -notmatch "\b$member\b") { $findings += "SETTINGS_T member '$member' is not loaded" }
    if ($save -notmatch "\b$member\b") { $findings += "SETTINGS_T member '$member' is not saved" }
}

$findings | Sort-Object | ForEach-Object { Write-Host "DRIFT  $_" }
if ($findings) { Write-Host "FAILED  $(@($findings).Count) findings"; exit 1 }
Write-Host "Settings load/save OK ($(@($loadKeys).Count) keys, $(@($members).Count) members)"
