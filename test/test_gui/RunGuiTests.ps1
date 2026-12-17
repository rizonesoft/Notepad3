<#
RunGuiTests.ps1 - runs the AutoHotkey GUI fixtures in test\test_gui against a built Notepad3 (not run in CI).

  -Tests a,b,sort-*   fixtures to run, in that order, wildcards allowed; '*' runs all.
                      Bare -Tests or none: test-selection.md decides (see README.md)
  -Binary path        Notepad3.exe under test (default bin\Release_x64_v145)
  -Case a,b*          cases of the one selected suite to run, wildcards allowed
  -Baseline           rerun the failed fixtures (of a suite: its failed cases) on _baseline_exe\Notepad3.exe
                      and classify their failures
  -BaselineAll        run every fixture on the baseline too, which also finds IMPROVED checks
  -TimeoutSec n       per fixture and build (default 90); a "; timeout: n" line in test.ahk overrides it
  -Ahk path           AutoHotkey v2 executable

Each fixture runs in its own folder under test\test_tmp\gui\<timestamp>; see README.md for the output protocol.
Exit codes: 0 all passed, warned or need a manual look, 1 a fixture failed, 2 nothing selected, 3 argument or setup error.
#>
# PowerShell has no parameter with an optional value: -Tests is a switch and the names after it are
# the remaining arguments, so a bare -Tests is accepted.
[CmdletBinding(PositionalBinding = $false)]
param(
    [switch]$Tests,
    [string]$Binary,
    [string]$Case,
    [switch]$Baseline,
    [switch]$BaselineAll,
    [int]$TimeoutSec = 90,
    [string]$Ahk,
    [Parameter(ValueFromRemainingArguments, DontShow)][string[]]$RemainingArgs
)

$ErrorActionPreference = 'Stop'
# Windows PowerShell 5.1 leaves $PSScriptRoot empty in param() defaults.
if (!$Binary) { $Binary = Join-Path $PSScriptRoot '..\..\bin\Release_x64_v145\Notepad3.exe' }
function Stop-Setup([string]$message) {
    Write-Host $message -ForegroundColor Red
    exit 3
}

if ($RemainingArgs -and !$Tests) { Stop-Setup "Unknown arguments: $RemainingArgs; fixture names follow -Tests." }
# pwsh -File passes quotes from a calling PowerShell ('sort-*') through as text
$names = @($RemainingArgs | ForEach-Object { $_ -split ',' } | ForEach-Object { $_.Trim(" '`"") } | Where-Object { $_ })
if ($RemainingArgs -and !$names) { Stop-Setup "-Tests got only empty names." }

if (!$Ahk) {
    $Ahk = @("$env:ProgramFiles\AutoHotkey\v2\AutoHotkey64.exe", "$env:ProgramFiles\AutoHotkey\AutoHotkey64.exe", "$env:ProgramFiles\AutoHotkey\AutoHotkey.exe") |
        Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
}
if (!$Ahk -or !(Test-Path -LiteralPath $Ahk)) { Stop-Setup 'AutoHotkey v2 not found; pass -Ahk <path to AutoHotkey64.exe>.' }
if (!(Test-Path -LiteralPath $Binary)) { Stop-Setup "Binary $Binary not found." }
$Binary = (Resolve-Path -LiteralPath $Binary).Path
$baselineDir = Join-Path $PSScriptRoot '_baseline_exe'
$baselineExe = Join-Path $baselineDir 'Notepad3.exe'
if ($BaselineAll) { $Baseline = [switch]$true }
if ($Baseline -and !(Test-Path -LiteralPath $baselineExe)) { Stop-Setup "-Baseline needs $baselineExe." }

# --- Fixture selection -------------------------------------------------------
$all = @(Get-ChildItem -LiteralPath $PSScriptRoot -Directory | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'test.ahk') })

# Fixtures matching the wildcard patterns, in pattern order without repeats; a pattern that matches nothing is an error.
function Select-Fixtures([string[]]$patterns, [string]$source) {
    $hits = [ordered]@{}
    foreach ($p in $patterns) {
        $m = @($all | Where-Object Name -like $p)
        if (!$m) { Stop-Setup "No fixture matches '$p' ($source)." }
        foreach ($f in $m) { if (!$hits.Contains($f.Name)) { $hits[$f.Name] = $f } }
    }
    @($hits.Values)
}

# test-selection.md: personal, gitignored checklist the runner keeps in step with the fixture folders.
function Read-Selection([string]$file) {
    $sel = @{ All = $false; Pattern = ''; Ticked = @{} }
    if (!(Test-Path -LiteralPath $file)) { return $sel }
    foreach ($line in Get-Content -LiteralPath $file -Encoding utf8) {
        if ($line -match '^\s*[-*+]\s+\[([ xX])\]\s+all fixtures\s*$') { $sel.All = $Matches[1] -ne ' ' }
        elseif ($line -match '^\s*pattern:(.*)$') { $sel.Pattern = $Matches[1].Trim() }
        elseif ($line -match '^\s*[-*+]\s+\[([ xX])\]\s+(\S+)\s*$') { $sel.Ticked[$Matches[2]] = $Matches[1] -ne ' ' }
    }
    $sel
}
# Rewrites the list to hold exactly the fixture folders, keeping ticks, "all fixtures" and the pattern;
# a removed or renamed fixture loses its tick (a rename cannot be told from removal plus addition).
function Write-Selection([string]$file, $sel) {
    $gone = @($sel.Ticked.Keys | Where-Object { $sel.Ticked[$_] -and $_ -notin $all.Name } | Sort-Object)
    foreach ($name in $gone) { Write-Host "test-selection.md: removed ticked '$name' (no fixture folder)" -ForegroundColor Yellow }
    $text = @(
        '# GUI test selection'
        ''
        '<!-- Used by RunGuiTests.ps1 when -Tests names no fixtures; personal, gitignored, rewritten by the runner.'
        '     Tick "all fixtures" to run everything; else a pattern (wildcards, comma-separated,'
        '     for example "pattern: sort-*, ini-*") selects; with an empty pattern the ticked fixtures run. -->'
        ''
        "- [$(if ($sel.All) { 'x' } else { ' ' })] all fixtures"
        "pattern: $($sel.Pattern)".TrimEnd()
        ''
        '## Fixtures'
        ''
        foreach ($name in $all.Name) { "- [$(if ($sel.Ticked[$name]) { 'x' } else { ' ' })] $name" }
    ) -join "`r`n"
    $exists = Test-Path -LiteralPath $file
    $old = if ($exists) { (Get-Content -LiteralPath $file -Raw -Encoding utf8) } else { '' }
    if ("$old".TrimEnd() -cne $text) { [IO.File]::WriteAllText($file, $text, [Text.UTF8Encoding]::new($false)) }
    if (!$exists) { Write-Host "Created $file with no fixture ticked." -ForegroundColor Yellow }
}

$selectionFile = Join-Path $PSScriptRoot 'test-selection.md'
# An existing list is synced on every run; it is created only when it selects.
$selection = Read-Selection $selectionFile
if (!$names -or (Test-Path -LiteralPath $selectionFile)) { Write-Selection $selectionFile $selection }
$selected = if ($names) { Select-Fixtures $names '-Tests' }
            else {
                if ($selection.All) { $all }
                elseif ($selection.Pattern) { Select-Fixtures ($selection.Pattern -split ',' | ForEach-Object Trim | Where-Object { $_ }) 'pattern in test-selection.md' }
                else { @($all | Where-Object { $selection.Ticked[$_.Name] }) }
            }
if (!$selected) {
    Write-Host "Nothing selected: pass -Tests, or tick fixtures, 'all fixtures' or set a pattern in $selectionFile" -ForegroundColor Yellow
    exit 2
}
if ($Case) {
    if (@($selected).Count -ne 1) { Stop-Setup "-Case needs exactly one selected suite, not $(@($selected).Count) fixtures." }
    if (!(Select-String -LiteralPath (Join-Path $selected[0].FullName 'test.ahk') -Pattern 'RunSuite(' -SimpleMatch -Quiet)) { Stop-Setup "-Case: $($selected[0].Name) is no suite (no RunSuite)." }
}

# --- Run folder and banner ----------------------------------------------------
$runRoot = Join-Path $PSScriptRoot ('..\test_tmp\gui\' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
[void](New-Item -ItemType Directory -Force -Path $runRoot)
$runRoot = (Resolve-Path -LiteralPath $runRoot).Path

Write-Host "GUI tests take keyboard focus and block the keyboard while each test runs; leave the mouse alone until they finish." -ForegroundColor Yellow
Write-Host "Binary:   $Binary"
if ($Baseline) { Write-Host "Baseline: $baselineExe$(if (!$BaselineAll) { ' (failed fixtures and cases only)' })" }
Write-Host "Runs:     $runRoot`n"

# --- Helpers: run folder, process cleanup, dialog detection, one fixture run ----
# Copies the exe with the lng\, Themes\ and np3encrypt.exe found next to it; a build's files are never mixed with another's.
function Copy-Binary([string]$exe, [string]$runDir) {
    $binDir = Split-Path -Parent $exe
    Copy-Item -LiteralPath $exe -Destination (Join-Path $runDir 'Notepad3.exe')
    $lng = Join-Path $binDir 'lng'
    if (Test-Path -LiteralPath (Join-Path $lng 'np3lng.dll')) {
        $target = Join-Path $runDir 'lng'
        [void](New-Item -ItemType Directory -Force -Path $target)
        Copy-Item -LiteralPath (Join-Path $lng 'np3lng.dll') -Destination $target
        foreach ($mui in Get-ChildItem -LiteralPath $lng -Directory | Where-Object Name -match '^[a-z]{2}-[A-Z]{2}$') {
            $file = Join-Path $mui.FullName 'np3lng.dll.mui'
            if (!(Test-Path -LiteralPath $file)) { continue }
            $dir = Join-Path $target $mui.Name
            [void](New-Item -ItemType Directory -Force -Path $dir)
            Copy-Item -LiteralPath $file -Destination $dir
        }
    }
    $themes = Join-Path $binDir 'Themes'
    if (Test-Path -LiteralPath $themes) { Copy-Item -LiteralPath $themes -Destination $runDir -Recurse }
    $tool = Join-Path $binDir 'np3encrypt.exe'
    if (Test-Path -LiteralPath $tool) { Copy-Item -LiteralPath $tool -Destination $runDir }
}

# Every Notepad3 started from a run dir: by the test, by Notepad3 itself (New Window) or by a hanging test.
function Get-RunProcesses([string]$runDir) {
    @(Get-CimInstance Win32_Process -Filter "Name = 'Notepad3.exe'" |
        Where-Object { $_.ExecutablePath -and $_.ExecutablePath.StartsWith($runDir + '\', [StringComparison]::OrdinalIgnoreCase) })
}

# Kills the run dir's instances and returns how many were still running after a grace period.
function Stop-RunProcesses([string]$runDir, [int]$graceSec = 0) {
    $deadline = (Get-Date).AddSeconds($graceSec)
    while ((Get-RunProcesses $runDir) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 200 }
    $left = Get-RunProcesses $runDir
    foreach ($p in $left) { Stop-Process -Id $p.ProcessId -Force -ErrorAction SilentlyContinue }
    foreach ($p in $left) { Wait-Process -Id $p.ProcessId -Timeout 10 -ErrorAction SilentlyContinue }
    if (Get-RunProcesses $runDir) { throw "Notepad3 in $runDir could not be killed." }
    $left.Count
}

# Text of the visible dialogs (#32770) of a process: an AutoHotkey error or warning box blocks the script.
Add-Type -Namespace GuiTests -Name Win -MemberDefinition @'
    delegate bool EnumProc(System.IntPtr hwnd, System.IntPtr lParam);
    [DllImport("user32.dll")] static extern bool EnumWindows(EnumProc cb, System.IntPtr lParam);
    [DllImport("user32.dll")] static extern bool EnumChildWindows(System.IntPtr parent, EnumProc cb, System.IntPtr lParam);
    [DllImport("user32.dll")] static extern uint GetWindowThreadProcessId(System.IntPtr hwnd, out uint pid);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(System.IntPtr hwnd);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetClassName(System.IntPtr hwnd, System.Text.StringBuilder s, int n);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern int GetWindowText(System.IntPtr hwnd, System.Text.StringBuilder s, int n);
    static string Text(System.IntPtr h) { var s = new System.Text.StringBuilder(4096); GetWindowText(h, s, s.Capacity); return s.ToString(); }
    public static string DialogText(int processId) {
        var all = new System.Text.StringBuilder();
        EnumWindows((h, l) => {
            uint pid; GetWindowThreadProcessId(h, out pid);
            var cls = new System.Text.StringBuilder(64); GetClassName(h, cls, 64);
            if (pid == processId && IsWindowVisible(h) && cls.ToString() == "#32770") {
                all.Append(Text(h)).Append(":");
                EnumChildWindows(h, (c, l2) => { var t = Text(c); if (t.Length > 0) all.Append(" ").Append(t.Replace("\r", "").Replace("\n", " | ")); return true; }, System.IntPtr.Zero);
                all.Append(" ");
            }
            return true;
        }, System.IntPtr.Zero);
        return all.ToString().Trim();
    }
'@

# Process.Kill($true) needs .NET Core; taskkill also ends the children under Windows PowerShell 5.1.
# cmd redirects taskkill's stderr: under 5.1 a redirected native stderr line is an error with -ErrorAction Stop.
function Stop-ProcessTree([int]$id) { & cmd.exe /d /c "taskkill /T /F /PID $id >nul 2>&1" }

# Runs one fixture against one exe in its own run dir; returns the output lines and the runner's problems.
# $cases: the case filter passed to a suite's test.ahk.
function Invoke-Fixture($test, [string]$exe, [string]$runDir, [string]$cases = '') {
    [void](New-Item -ItemType Directory -Force -Path $runDir)
    Copy-Binary $exe $runDir
    Get-ChildItem -LiteralPath $test.FullName | Where-Object Name -notin 'test.ahk', 'setup.ps1', 'teardown.ps1' | Copy-Item -Destination $runDir -Recurse
    $setup = Join-Path $test.FullName 'setup.ps1'
    # A failing setup fails this fixture only; the run goes on with the next one.
    if (Test-Path -LiteralPath $setup) {
        try { & $setup -RunDir $runDir }
        catch {
            $teardown = Join-Path $test.FullName 'teardown.ps1'
            if (Test-Path -LiteralPath $teardown) { & $teardown -RunDir $runDir }
            return [pscustomobject]@{ Lines = @(); Problems = @("setup.ps1 failed: $($_.Exception.Message)") }
        }
    }

    $psi = [Diagnostics.ProcessStartInfo]::new($Ahk)
    $script = Join-Path $test.FullName 'test.ahk'
    $scriptArgs = @('/ErrorStdOut', $script, $runDir)
    if ($cases) { $scriptArgs += $cases }
    $psi.Arguments = ($scriptArgs | ForEach-Object { '"' + $_ + '"' }) -join ' '
    $timeout = $TimeoutSec
    $header = Select-String -LiteralPath $script -Pattern '^; timeout: (\d+)\s*$' | Select-Object -First 1
    if ($header) { $timeout = [int]$header.Matches[0].Groups[1].Value }
    $psi.WorkingDirectory = $runDir
    $psi.UseShellExecute = $false
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.StandardOutputEncoding = [Text.Encoding]::UTF8
    $psi.StandardErrorEncoding = [Text.Encoding]::UTF8
    $proc = $null
    $survivors = 0
    $ahkDialog = ''
    $timedOut = $false
    try {
        $proc = [Diagnostics.Process]::Start($psi)
        $stdout = $proc.StandardOutput.ReadToEndAsync()
        $stderr = $proc.StandardError.ReadToEndAsync()
        $deadline = (Get-Date).AddSeconds($timeout)
        while (!$proc.WaitForExit(500)) {
            $ahkDialog = [GuiTests.Win]::DialogText($proc.Id)
            if ($ahkDialog -or (Get-Date) -gt $deadline) { break }
        }
        $timedOut = !$proc.HasExited -and !$ahkDialog
        if (!$proc.HasExited) { Stop-ProcessTree $proc.Id }
        $proc.WaitForExit()
        $survivors = Stop-RunProcesses $runDir 3
    } finally {
        # also on Ctrl+C or a runner error
        if ($proc -and !$proc.HasExited) { Stop-ProcessTree $proc.Id }
        [void](Stop-RunProcesses $runDir)
        $teardown = Join-Path $test.FullName 'teardown.ps1'
        if (Test-Path -LiteralPath $teardown) { & $teardown -RunDir $runDir }
    }
    $lines = @(($stdout.Result + $stderr.Result) -split "`r?`n" | Where-Object { $_ -ne '' })
    Set-Content -LiteralPath (Join-Path $runDir 'output.log') -Value $lines -Encoding utf8

    $problems = @()
    if ($ahkDialog) { $problems += "AutoHotkey showed a dialog, script killed: $ahkDialog" }
    elseif ($timedOut) { $problems += "timeout after $timeout s" }
    # exit code 1 means failed checks, which the FAIL lines report
    elseif ($proc.ExitCode -ne 0 -and !($proc.ExitCode -eq 1 -and ($lines -match '^FAIL '))) { $problems += "exit code $($proc.ExitCode)" }
    if (!($lines -match '^PASS ')) { $problems += 'no PASS line' }
    if ($survivors) { $problems += "$survivors Notepad3 instance(s) outlived the test; killed" }
    [pscustomobject]@{ Lines = $lines; Problems = $problems }
}

# --- Baseline comparison ------------------------------------------------------
# Check results by name; a name printed more than once gets #2, #3, ...
function Get-Checks($lines) {
    $checks = [ordered]@{}
    foreach ($line in $lines) {
        if ($line -notmatch '^(PASS|FAIL) (.*?)(: |$)') { continue }
        $name = $Matches[2]
        $key = $name
        for ($n = 2; $checks.Contains($key); $n++) { $key = "$name#$n" }
        $checks[$key] = $Matches[1]
    }
    $checks
}

# baseline.md lines "- <fixture> | <check name> | <reason>": baseline bugs fixed in the current build.
function Get-BaselineExceptions {
    $file = Join-Path $baselineDir 'baseline.md'
    if (!(Test-Path -LiteralPath $file)) { return @() }
    @(Get-Content -LiteralPath $file -Encoding utf8 | Where-Object { $_ -match '^- ([^|]+?) \| ([^|]+?) \|' } |
        ForEach-Object { [pscustomobject]@{ Fixture = $Matches[1].Trim(); Check = $Matches[2].Trim() } })
}
function Test-BaselineException($exceptions, [string]$fixture, [string]$key) {
    $name = $key -replace '#\d+$', ''
    foreach ($e in $exceptions | Where-Object Fixture -eq $fixture) {
        if ($e.Check.EndsWith('*')) { if ($name.StartsWith($e.Check.TrimEnd('*'), [StringComparison]::Ordinal)) { return $true } }
        elseif ($name -ceq $e.Check) { return $true }
    }
    $false
}

# Cases of a suite with FAIL lines: a FAIL belongs to the last CASE line before it.
function Get-FailedCases($lines) {
    $case = ''
    $failed = [ordered]@{}
    foreach ($line in $lines) {
        if ($line -match '^CASE (.+)$') { $case = $Matches[1] }
        elseif ($line -match '^FAIL ' -and $case) { $failed[$case] = $true }
    }
    @($failed.Keys)
}

# --- Main loop: run, classify and print each fixture ---------------------------
$exceptions = if ($Baseline) { Get-BaselineExceptions } else { @() }
$colors = @{ PASS = 'Green'; FAIL = 'Red'; WARN = 'Yellow'; MANUAL = 'Cyan'; INFO = 'Gray'; CASE = 'White'; SKIP = 'Red' }
$results = [Collections.Generic.List[object]]::new()

foreach ($test in $selected) {
    # A locked desktop has no foreground window: keys and mouse input reach no test window.
    if (Get-Process LogonUI -ErrorAction SilentlyContinue) {
        Write-Host "Desktop is locked: stopping before $($test.Name)." -ForegroundColor Red
        $results.Add([pscustomobject]@{ Test = "$($test.Name) and later"; Result = 'FAIL'; Pass = 0; Fail = 0; Warn = 0; Manual = 0; Regress = 0; Known = 0; Seconds = 0 })
        break
    }
    Write-Host "=== $($test.Name)" -ForegroundColor White
    $timer = [Diagnostics.Stopwatch]::StartNew()
    $current = Invoke-Fixture $test $Binary (Join-Path $runRoot $test.Name) $Case
    $failedCases = Get-FailedCases $current.Lines
    $skippedCases = @($current.Lines | Where-Object { $_ -match '^SKIP (.+?):' } | ForEach-Object { $_ -replace '^SKIP (.+?):.*$', '$1' })
    # Without -BaselineAll only a failed fixture runs on the baseline; of a suite only its failed cases,
    # unless the runner found a problem (a timeout, say), which no case can be blamed for.
    $base = $null
    if ($BaselineAll) { $base = Invoke-Fixture $test $baselineExe (Join-Path $runRoot "$($test.Name).baseline") $Case }
    elseif ($Baseline -and (@($current.Lines -match '^FAIL ').Count -or $current.Problems)) {
        $filter = if ($failedCases -and !$current.Problems) { $failedCases -join ',' } else { $Case }
        $base = Invoke-Fixture $test $baselineExe (Join-Path $runRoot "$($test.Name).baseline") $filter
    }
    $baseChecks = if ($base) { Get-Checks $base.Lines } else { @{} }

    # Per FAIL line in baseline mode: REGRESSION (baseline passes), PRE-EXISTING (baseline fails too),
    # or FAIL (no baseline result, or listed in baseline.md as fixed in the current build).
    $counts = @{ PASS = 0; FAIL = 0; WARN = 0; MANUAL = 0; SKIP = 0; REGRESSION = 0; 'PRE-EXISTING' = 0; IMPROVED = 0 }
    $seen = @{}
    foreach ($line in $current.Lines) {
        $kind = ($line -split ' ', 2)[0]
        $label = $kind
        if ($line -match '^(PASS|FAIL) (.*?)(: |$)') {
            $name = $Matches[2]
            $key = $name
            for ($n = 2; $seen.ContainsKey($key); $n++) { $key = "$name#$n" }
            $seen[$key] = $true
            if ($Baseline) {
                $listed = Test-BaselineException $exceptions $test.Name $key
                $baseKind = $baseChecks[$key]
                if ($kind -eq 'FAIL' -and !$listed -and $baseKind -eq 'PASS') { $label = 'REGRESSION' }
                elseif ($kind -eq 'FAIL' -and !$listed -and $baseKind -eq 'FAIL') { $label = 'PRE-EXISTING' }
                elseif ($kind -eq 'PASS' -and !$listed -and $baseKind -eq 'FAIL') { $label = 'IMPROVED' }
            }
        }
        if ($counts.ContainsKey($label)) { $counts[$label]++ }
        if ($label -in 'REGRESSION', 'PRE-EXISTING', 'IMPROVED') { $counts[$kind]++ }
        $color = switch ($label) { 'REGRESSION' { 'Red' } 'PRE-EXISTING' { 'Yellow' } 'IMPROVED' { 'Yellow' } default { if ($colors.ContainsKey($kind)) { $colors[$kind] } else { 'Red' } } }
        $text = switch ($label) {
            'PRE-EXISTING' { "PRE-EXISTING (baseline fails too) $($line.Substring(5))" }
            'IMPROVED' { "$line  [IMPROVED: baseline fails; list it in _baseline_exe\baseline.md]" }
            'REGRESSION' { "REGRESSION (baseline passes) $($line.Substring(5))" }
            default { $line }
        }
        Write-Host "  $text" -ForegroundColor $color
    }
    foreach ($p in $current.Problems) { Write-Host "  FAIL runner: $p" -ForegroundColor Red }
    if ($base) { foreach ($p in $base.Problems) { Write-Host "  WARN baseline runner: $p" -ForegroundColor Yellow } }
    $caseNote = @(
        if ($failedCases) { "failed cases: $($failedCases -join ', ')" }
        if ($skippedCases) { "skipped cases: $($skippedCases -join ', ')" }
    ) -join '; '
    if ($caseNote) { Write-Host "  $caseNote" -ForegroundColor Red }

    # A skipped case lost its coverage: the fixture fails.
    $hardFails = $counts.FAIL - $counts['PRE-EXISTING']
    $result = if ($hardFails -or $counts.SKIP -or $current.Problems) { 'FAIL' }
              elseif ($counts['PRE-EXISTING'] -or $counts.IMPROVED -or $counts.WARN -or ($base -and $base.Problems)) { 'WARN' }
              elseif ($counts.MANUAL) { 'MANUAL' }
              else { 'PASS' }
    $results.Add([pscustomobject]@{ Test = $test.Name; Result = $result; Pass = $counts.PASS; Fail = $counts.FAIL; Warn = $counts.WARN; Manual = $counts.MANUAL
                                    Regress = $counts.REGRESSION; Known = $counts['PRE-EXISTING']; Skip = $counts.SKIP; Cases = $caseNote; Seconds = [int]$timer.Elapsed.TotalSeconds })
}

# --- Summary and exit code ----------------------------------------------------
Write-Host "`n=== Summary"
foreach ($r in $results) {
    $line = '{0,-34} {1,-6} pass {2,3}  fail {3,3}  warn {4,3}  manual {5,3}' -f $r.Test, $r.Result, $r.Pass, $r.Fail, $r.Warn, $r.Manual
    if ($Baseline) { $line += '  regression {0,3}  pre-existing {1,3}' -f $r.Regress, $r.Known }
    if ($r.Skip) { $line += '  skip {0,3}' -f $r.Skip }
    $line += '  {0,4} s' -f $r.Seconds
    Write-Host $line -ForegroundColor @{ PASS = 'Green'; FAIL = 'Red'; WARN = 'Yellow'; MANUAL = 'Cyan' }[$r.Result]
    if ($r.Cases) { Write-Host "    $($r.Cases)" -ForegroundColor Red }
}
$failed = @($results | Where-Object Result -eq 'FAIL')
$warned = @($results | Where-Object Result -eq 'WARN')
$manual = @($results | Where-Object Result -eq 'MANUAL')
$summary = "{0} passed, {1} need a manual look, {2} with warnings or pre-existing failures, {3} failed; logs in {4}" -f ($results.Count - $failed.Count - $warned.Count - $manual.Count), $manual.Count, $warned.Count, $failed.Count, $runRoot
Write-Host $summary -ForegroundColor $(if ($failed) { 'Red' } elseif ($warned) { 'Yellow' } elseif ($manual) { 'Cyan' } else { 'Green' })
if ($failed) { exit 1 }
