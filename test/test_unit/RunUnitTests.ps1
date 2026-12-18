param(
    [string[]]$Suites,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64',
    # Passed to every test executable: a Catch2 test name or tag filter, or reporter options.
    [string[]]$TestArguments = @()
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$catch2 = Join-Path $root 'test\external\catch2'
# pwsh -File passes a comma list as one string.
$Suites = @($Suites | ForEach-Object { $_ -split ',' } | ForEach-Object Trim | Where-Object { $_ })
$suiteDirs = @(Get-ChildItem -LiteralPath $PSScriptRoot -Directory | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'suite.psd1') })
if ($Suites) {
    foreach ($name in $Suites) { if ($name -notin $suiteDirs.Name) { throw "Unknown suite: $name" } }
    $suiteDirs = @($suiteDirs | Where-Object Name -in $Suites)
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
if (!$vs) { throw 'Visual C++ build tools not found' }
$vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
$includes = "/I`"$root\src`" /I`"$root\scintilla\include`" /I`"$root\lexilla`" /I`"$root\lexilla\include`" /external:I`"$catch2`" /external:W0"
$common = "/nologo /utf-8 /std:c++20 /Gy /W4 /WX /DD_NP3_WIN10_DARK_MODE /DUNICODE /D_UNICODE $includes"
# src\DarkMode\DarkMode.h links the import stubs that only the product solution builds.
$linkIgnore = '/NODEFAULTLIB:user32-stub.lib /NODEFAULTLIB:uxtheme-stub.lib'
$configFlags = @{ Release = '/O2 /MT /DNDEBUG'; Debug = '/Od /MTd /D_DEBUG /DDEBUG' }

function Invoke-VcCommand([string]$directory, [string]$command) {
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$directory`" && $command" | Out-Host
    return $LASTEXITCODE -eq 0
}

# Catch2 takes long to compile, so its object is kept per architecture, configuration and sanitizer
# flags (RunTests.ps1 -Sanitize sets _CL_), and rebuilt when the vendored source is newer.
function Get-Catch2Object([string]$configuration) {
    $key = "$Architecture-$configuration"
    if ($env:_CL_) {
        $key += '-' + [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($env:_CL_))).Substring(0, 8)
    }
    $cache = Join-Path $root "test\test_tmp\catch2\$key"
    $object = Join-Path $cache 'catch_amalgamated.obj'
    $source = Join-Path $catch2 'catch_amalgamated.cpp'
    $newest = (Get-ChildItem -LiteralPath $catch2 -Filter 'catch_amalgamated.*' | Measure-Object -Property LastWriteTimeUtc -Maximum).Maximum
    if ((Test-Path -LiteralPath $object) -and (Get-Item -LiteralPath $object).LastWriteTimeUtc -ge $newest) { return $object }
    [void](New-Item -ItemType Directory -Force -Path $cache)
    # Built under a unique name and moved, so concurrent runs never link a half-written object.
    $partial = Join-Path $cache ([guid]::NewGuid().ToString() + '.obj')
    Write-Host "Compiling Catch2 ($key)"
    if (!(Invoke-VcCommand $cache "cl /c /nologo /utf-8 /std:c++20 /EHsc /Gy /W0 $($configFlags[$configuration]) `"$source`" /Fo:`"$partial`"")) {
        throw "Catch2 build failed ($key)"
    }
    Move-Item -LiteralPath $partial -Destination $object -Force
    return $object
}

$failed = [Collections.Generic.List[string]]::new()
foreach ($suiteDir in $suiteDirs) {
    $suite = Import-PowerShellDataFile -LiteralPath (Join-Path $suiteDir.FullName 'suite.psd1')
    $configurations = if ($suite.Configurations) { @($suite.Configurations) } else { @('Release') }
    foreach ($configuration in $configurations) {
        $name = "$($suiteDir.Name) ($Architecture $configuration)"
        Write-Host "`n=== $name ==="
        $catchObject = Get-Catch2Object $configuration
        $flags = "$common $($configFlags[$configuration])"
        $temp = Join-Path $root ('test\test_tmp\unit-' + [guid]::NewGuid())
        [void](New-Item -ItemType Directory $temp)
        try {
            $commands = @()
            $objects = @()
            $index = 0
            foreach ($product in $suite.Product) {
                $object = "product$index.obj"
                $forced = if ($product.ForcedInclude) { "/FI`"$(Join-Path $suiteDir.FullName $product.ForcedInclude)`"" } else { '' }
                $commands += "cl /c $flags $($product.Options) $forced `"$(Join-Path $root $product.Source)`" /Fo:$object"
                $objects += $object
                ++$index
            }
            $tests = @(Get-ChildItem -LiteralPath $suiteDir.FullName -Filter '*.cpp' | ForEach-Object { "`"$($_.FullName)`"" })
            $commands += "cl $flags /EHsc $($tests -join ' ') $($objects -join ' ') `"$catchObject`" /Fe:$($suiteDir.Name).exe /link /OPT:REF $linkIgnore $($suite.Libraries)"
            if (!(Invoke-VcCommand $temp ($commands -join ' && '))) {
                $failed.Add("$name build")
                continue
            }
            Push-Location -LiteralPath $temp
            try { & (Join-Path $temp "$($suiteDir.Name).exe") @TestArguments } finally { Pop-Location }
            if ($LASTEXITCODE -ne 0) { $failed.Add($name) }
        } finally {
            Remove-Item -LiteralPath $temp -Recurse -Force
        }
    }
}

if ($failed.Count) {
    Write-Host "`nFailed: $($failed -join ', ')"
    exit 1
}
Write-Host "`nAll unit test suites passed ($Architecture)."
