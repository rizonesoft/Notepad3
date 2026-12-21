#requires -Version 7.0
$ErrorActionPreference = 'Stop'
$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path
$checker = Join-Path $repo 'Build\scripts\Test-Imports.ps1'
$temp = Join-Path ([IO.Path]::GetTempPath()) ('np3-imports-tests-' + [guid]::NewGuid())
$passed = 0
function Run([string]$name, [string[]]$arguments, [int]$exitCode, [string]$message) {
    $output = & pwsh -NoProfile -File $checker @arguments 2>&1
    if ($LASTEXITCODE -ne $exitCode -or ($message -and ($output -join "`n") -notmatch [regex]::Escape($message))) {
        throw "${name}: expected exit $exitCode / '$message'; got $LASTEXITCODE`n$($output -join "`n")"
    }
    $script:passed++
}
try {
    [void][IO.Directory]::CreateDirectory($temp)
    # Each fixture is a tiny x64 program in its own folder, named like the release binary whose allowlist applies.
    $fixtures = [ordered]@{
        'clean'         = @{ Exe = 'np3encrypt.exe'; Code = 'GetTickCount();'; Options = '/MT' }
        'runtime-dll'   = @{ Exe = 'np3encrypt.exe'; Code = 'GetTickCount();'; Options = '/MD' }
        'not-allowed'   = @{ Exe = 'np3encrypt.exe'; Code = 'MessageBoxW(0, 0, 0, 0);'; Options = '/MT'; Libs = 'user32.lib' }
        'delay-other'   = @{ Exe = 'np3encrypt.exe'; Code = 'BCryptGenRandom(0, 0, 0, 0);'; Options = '/MT'; Libs = 'bcrypt.lib delayimp.lib /DELAYLOAD:bcrypt.dll' }
        'uxtheme'       = @{ Exe = 'Notepad3.exe'; Code = 'IsAppThemed();'; Options = '/MT'; Libs = 'uxtheme.lib' }
        'unknown-name'  = @{ Exe = 'other.exe'; Code = 'GetTickCount();'; Options = '/MT' }
    }
    $script = foreach ($key in $fixtures.Keys) {
        $f = $fixtures[$key]
        $dir = Join-Path $temp $key
        [void][IO.Directory]::CreateDirectory($dir)
        [IO.File]::WriteAllText((Join-Path $dir 'main.c'), "#include <windows.h>`r`n#include <bcrypt.h>`r`n#include <uxtheme.h>`r`nint main(void) { $($f.Code) return 0; }`r`n")
        "cd /d `"$dir`" && cl /nologo $($f.Options) main.c /Fe:$($f.Exe) /link $($f.Libs) >build.log || exit /b 1"
    }
    $vs = & "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -products * -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    $batch = Join-Path $temp 'build.cmd'
    [IO.File]::WriteAllText($batch, "@call `"$vs\VC\Auxiliary\Build\vcvars64.bat`" >nul || exit /b 1`r`n" + ($script -join "`r`n") + "`r`n")
    & cmd /c $batch
    if ($LASTEXITCODE -ne 0) { throw "fixture build failed; see $temp\*\build.log" }
    function Fixture([string]$key) { Join-Path $temp "$key\$($fixtures[$key].Exe)" }

    Run 'clean' @('-Path', (Fixture 'clean')) 0 'Imports OK (1 binaries)'
    Run 'runtime-dll' @('-Path', (Fixture 'runtime-dll')) 1 'imports the C/C++ runtime DLL vcruntime140.dll'
    Run 'not-allowed' @('-Path', (Fixture 'not-allowed')) 1 'imports user32.dll, which is not on the allowlist of np3encrypt.exe'
    Run 'delay-other' @('-Path', (Fixture 'delay-other')) 1 'delay-loads bcrypt.dll'
    Run 'uxtheme' @('-Path', (Fixture 'uxtheme')) 0 'Imports OK'
    Run 'unknown-name' @('-Path', (Fixture 'unknown-name')) 1 'no allowlist for other.exe'
    Run 'no-match' @('-Path', (Join-Path $temp 'missing\*.exe')) 1 'no file matches'
    Run 'several' @((Fixture 'clean'), (Fixture 'not-allowed')) 1 'FAILED  1 findings in 2 binaries'
    Write-Host "All $passed import checker cases passed."
} finally {
    if (Test-Path -LiteralPath $temp) { Remove-Item -LiteralPath $temp -Recurse -Force }
}
