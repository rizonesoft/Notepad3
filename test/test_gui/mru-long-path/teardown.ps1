param([string]$RunDir)

# Explorer cannot delete the deep folder tree: remove it so the run folder stays removable.
$root = '\\?\' + [IO.Path]::GetFullPath($RunDir) + '\' + ('A' * 200)
try {
    if ([IO.Directory]::Exists($root)) { [IO.Directory]::Delete($root, $true) }
}
catch { Write-Warning "mru-long-path teardown: $($_.Exception.Message)" }
