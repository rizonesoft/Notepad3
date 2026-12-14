param(
    # Alternate PathLib.c, e.g. a pre-fix copy, to show the regression cases failing.
    [string]$PathLibSource,
    [ValidateSet('x64', 'x86')]
    [string]$Architecture = 'x64'
)

$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (!$PathLibSource) { $PathLibSource = Join-Path $root 'src\PathLib.cpp' }
$tempRoot = Join-Path $root 'test\test_tmp'
[void](New-Item -ItemType Directory -Force -Path $tempRoot)
$temp = Join-Path $tempRoot ('np3-create-directory-' + [guid]::NewGuid())
[void](New-Item -ItemType Directory $temp)

function Get-Function([string]$path, [string]$signature) {
    $source = Get-Content $path -Raw
    $start = $source.IndexOf($signature, [StringComparison]::Ordinal)
    if ($start -lt 0) { throw "Missing $signature in $path" }
    $body = $source.IndexOf('{', $start)
    $end = [regex]::Match($source.Substring($body), '(?m)^}')
    if (!$end.Success) { throw "Missing end of $signature" }
    $source.Substring($start, $body + $end.Index + 1 - $start)
}

try {
    Set-Content (Join-Path $temp 'PathLibCallWithLongPath.inc') @('template <typename Call>', (Get-Function $PathLibSource 'static void _CallWithLongPath(')) -Encoding ascii
    Set-Content (Join-Path $temp 'PathLibFilesystemPath.inc') (Get-Function $PathLibSource 'static fs::path _FilesystemPath(') -Encoding ascii
    Set-Content (Join-Path $temp 'PathLibIsRelative.inc') @('static bool _PathHasDriveText(', 'static bool _PathIsFullyQualifiedText(', 'static bool _Path_IsRelativeText(' | ForEach-Object { Get-Function $PathLibSource $_ }) -Encoding ascii
    Set-Content (Join-Path $temp 'PathLibCreateDirectory.inc') (Get-Function $PathLibSource 'HRESULT Path_CreateDirectoryExPath(') -Encoding ascii
    Set-Content (Join-Path $temp 'PathLibCreateFile.inc') (Get-Function $PathLibSource 'HANDLE Path_CreateFilePath(') -Encoding ascii
    Set-Content (Join-Path $temp 'PathLibMoveFile.inc') (Get-Function $PathLibSource 'bool Path_MoveFileExPath(') -Encoding ascii
    Set-Content (Join-Path $temp 'ReportIniFileError.inc') (Get-Function (Join-Path $root 'src\Config\Config.cpp') 'void ReportIniFileError(') -Encoding ascii
    $config = Join-Path $root 'src\Config\Config.cpp'
    Set-Content (Join-Path $temp 'CreateIniFile.inc') (Get-Function $config 'bool CreateIniFile(') -Encoding ascii
    $notepad3 = Join-Path $root 'src\Notepad3.cpp'
    Set-Content (Join-Path $temp 'BuildSnapshotPath.inc') (Get-Function $notepad3 'static bool _BuildSnapshotPath(') -Encoding ascii
    $recreate = [regex]::Match((Get-Content $notepad3 -Raw), 'HRESULT const hr = Path_CreateDirectoryExPath\(directory\.c_str\(\)\);\s+bDirCreated = [^;]+;')
    if (!$recreate.Success) { throw 'Missing directory-recreation caller in Notepad3.cpp' }
    Set-Content (Join-Path $temp 'RecreateDirectory.inc') $recreate.Value -Encoding ascii

    $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
    $vs = & $vswhere -latest -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (!$vs) { throw 'Visual C++ build tools not found' }
    $vcvars = Join-Path $vs "VC\Auxiliary\Build\vcvars$($Architecture.Replace('x86', '32').Replace('x64', '64')).bat"
    $test = Join-Path $PSScriptRoot 'TestCreateDirectory.cpp'
    & $env:ComSpec /d /c "call `"$vcvars`" >nul && cd /d `"$temp`" && cl /nologo /EHsc /std:c++20 /W4 /WX /I`"$temp`" `"$test`" /Fe:TestCreateDirectory.exe"
    if ($LASTEXITCODE -ne 0) { throw 'Create-directory test build failed' }
    & (Join-Path $temp 'TestCreateDirectory.exe')
    if ($LASTEXITCODE -ne 0) { throw 'Create-directory tests failed' }
} finally {
    Get-ChildItem $temp -File | Remove-Item
    Remove-Item $temp
}
