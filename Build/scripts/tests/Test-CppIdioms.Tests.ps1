#requires -Version 7.0
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$checker = Join-Path $repo 'Build\scripts\Test-CppIdioms.ps1'
$temp = Join-Path ([IO.Path]::GetTempPath()) ('np3-idioms-tests-' + [guid]::NewGuid())
$passed = 0
function Run([string]$name, [string[]]$arguments, [int]$exitCode, [string]$message) {
    $output = & pwsh -NoProfile -File $checker @arguments 2>&1
    if ($LASTEXITCODE -ne $exitCode -or ($message -and ($output -join "`n") -notmatch [regex]::Escape($message))) {
        throw "${name}: expected exit $exitCode / '$message'; got $LASTEXITCODE`n$($output -join "`n")"
    }
    $script:passed++
}
function Check([string]$name, [string]$source, [int]$exitCode, [string]$message) {
    $file = Join-Path $temp "$name.cpp"
    [IO.File]::WriteAllText($file, $source)
    Run $name @('-Path', $file) $exitCode $message
}
function CheckText([string]$name, [string]$file, [string]$expected) {
    $actual = [IO.File]::ReadAllText($file)
    if ($actual -cne $expected) { throw "${name}: unexpected content of $file`n$actual" }
    $script:passed++
}
try {
    [void][IO.Directory]::CreateDirectory($temp)
    Copy-Item -LiteralPath (Join-Path $repo 'src\.clang-tidy') -Destination $temp
    Check 'zero-trivial' @'
#include <windows.h>
struct Plain { int value; };
void Clear(Plain &p) noexcept { ZeroMemory(&p, sizeof(p)); }
'@ 0 'C++ idioms OK'
    Check 'zero-owner' @'
#include <windows.h>
#include <string>
struct Owner { std::wstring text; };
void Clear(Owner &o) noexcept { ZeroMemory(&o, sizeof(o)); }
'@ 1 'bugprone-undefined-memory-manipulation'
    Check 'unused-include' @'
#include <string>
int value = 0;
'@ 1 'misc-include-cleaner'
    Run 'no-match' @('-Path', (Join-Path $temp 'missing*.cpp')) 1 'no file matches'

    # The header filter of src\.clang-tidy admits headers of a src folder only.
    $src = Join-Path $temp 'src'
    [void][IO.Directory]::CreateDirectory($src)
    $source = Join-Path $src 'fix.cpp'
    $header = Join-Path $src 'Shared.h'
    [IO.File]::WriteAllText($source, "#include `"Shared.h`"`r`ntypedef long ALong;`r`n#ifdef _DEBUG`r`nint* debugOnly = 0;`r`n#endif`r`nint* always = 0;`r`nSharedInt shared = 1;`r`n")
    [IO.File]::WriteAllText($header, "#pragma once`r`ntypedef int SharedInt;`r`ninline int* SharedNull() { return 0; }`r`n")
    Run 'fix-reports' @('-Fix', '-Path', $source) 1 'modernize-use-nullptr'
    CheckText 'fix-source-once-per-target' $source "#include `"Shared.h`"`r`nusing ALong = long;`r`n#ifdef _DEBUG`r`nint* debugOnly = nullptr;`r`n#endif`r`nint* always = nullptr;`r`nSharedInt shared = 1;`r`n"
    CheckText 'fix-header-once' $header "#pragma once`r`nusing SharedInt = int;`r`ninline int* SharedNull() { return nullptr; }`r`n"
    Run 'fix-leaves-clean' @('-Path', $source) 0 'C++ idioms OK'
    Write-Host "All $passed C++ idiom checker cases passed."
} finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
}
