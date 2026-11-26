<#
.SYNOPSIS
  Central build and verification entry point for the Adaptive Prosthetic Hand repository.

.DESCRIPTION
  Runs, in order, and reports PASS / FAIL / SKIP for each step:
    1. Tool discovery (Python, Zig, ESP32 cross-compilers)
    2. Native Windows C build + run of tests/test_c_hal_suite.c        (required)
    3. Native C build + run of the motor_control module tests          (required)
    4. Native C build + run of the motor_control demos, compared with
       modules/motor_control/expected_output/*.txt                     (required)
    5. ESP32-C6 (RISC-V) and ESP32-CAM (Xtensa) object compilation of
       every src/**/*.c                                                (required if the compiler is found, otherwise SKIP)
    6. Python behavioural-model tests (supplementary, do NOT test the C code)
    7. Markdown link check + API-name check for the motor_control docs (required)

  Exit code 0 = every required step passed. Exit code 1 = at least one required step failed.

  Native builds use Zig's C compiler ("python -m ziglang cc", target x86_64-windows-gnu).
  They are NOT ESP32 builds. Step 5 produces object files only; no firmware image is linked.

.PARAMETER UpdateExpected
  Rewrite modules/motor_control/expected_output/*.txt from the current demo output
  instead of comparing. Use only after reviewing a deliberate behaviour change.

.PARAMETER SkipCross
  Skip step 5 (reported as SKIP).

.EXAMPLE
  powershell -ExecutionPolicy Bypass -File tools\build_and_test.ps1

.NOTES
  Environment overrides: APH_PYTHON, APH_RISCV_GCC, APH_XTENSA_GCC.
  This file is ASCII-only on purpose: Windows PowerShell 5.1 reads BOM-less files as ANSI.
#>
[CmdletBinding()]
param(
    [switch]$UpdateExpected,
    [switch]$SkipCross
)

$ErrorActionPreference = 'Continue'
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root

$Results = New-Object System.Collections.Generic.List[object]
function Add-Result([string]$Step, [string]$Result, [string]$Detail, [bool]$Required = $true) {
    $Results.Add([pscustomobject]@{ Step = $Step; Result = $Result; Required = $Required; Detail = $Detail })
    $color = 'Gray'
    if ($Result -eq 'PASS' -or $Result -eq 'UPDATED') { $color = 'Green' }
    elseif ($Result -eq 'FAIL') { $color = 'Red' }
    elseif ($Result -eq 'SKIP') { $color = 'Yellow' }
    Write-Host ("[{0}] {1} - {2}" -f $Result, $Step, $Detail) -ForegroundColor $color
}

# Run a native program; return exit code and output lines (stderr merged, as strings).
function Invoke-Tool([string]$Exe, [string[]]$Arguments) {
    $lines = & $Exe @Arguments 2>&1 | ForEach-Object { "$_" }
    return [pscustomobject]@{ Code = $LASTEXITCODE; Out = @($lines) }
}

# Normalise text for comparison: LF endings, no trailing spaces, no trailing blank lines.
function Normalize-Text([string[]]$Lines) {
    $clean = @($Lines | ForEach-Object { $_.TrimEnd() })
    return (($clean -join "`n").TrimEnd("`n"))
}

# ---------------------------------------------------------------------------
# 1. Tool discovery
# ---------------------------------------------------------------------------
Write-Host "== 1. Tool discovery ==" -ForegroundColor Cyan
$Py = $null
$candidates = @()
if ($env:APH_PYTHON) { $candidates += $env:APH_PYTHON }
$candidates += @('python', 'py')
foreach ($c in $candidates) {
    $probe = Invoke-Tool $c @('-c', 'import sys; print(sys.version.split()[0])')
    if ($probe.Code -eq 0) { $Py = $c; Add-Result 'python' 'PASS' ("{0} -> Python {1}" -f $c, $probe.Out[-1]) $false; break }
}
if (-not $Py) { Add-Result 'python' 'FAIL' 'No working Python (set APH_PYTHON). Zig and Python steps cannot run.' }

$ZigOk = $false
if ($Py) {
    $z = Invoke-Tool $Py @('-m', 'ziglang', 'version')
    if ($z.Code -eq 0) { $ZigOk = $true; Add-Result 'zig' 'PASS' ("Zig {0} (python -m ziglang)" -f $z.Out[-1]) $false }
    else { Add-Result 'zig' 'FAIL' 'Zig not installed. Run: python -m pip install ziglang' }
}

function Find-Compiler([string]$EnvValue, [string]$Pattern) {
    if ($EnvValue -and (Test-Path $EnvValue)) { return $EnvValue }
    $hit = Get-ChildItem -Path $Pattern -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($hit) { return $hit.FullName }
    return $null
}
$RvGcc = Find-Compiler $env:APH_RISCV_GCC "$env:LOCALAPPDATA\Arduino15\packages\esp32\tools\esp-rv32\*\bin\riscv32-esp-elf-gcc.exe"
$XtGcc = Find-Compiler $env:APH_XTENSA_GCC "$env:LOCALAPPDATA\Arduino15\packages\esp32\tools\esp-x32\*\bin\xtensa-esp32-elf-gcc.exe"

# ---------------------------------------------------------------------------
# Native build helper (Zig, host x86_64 Windows)
# ---------------------------------------------------------------------------
$HostDir = Join-Path $Root 'build\host'
New-Item -ItemType Directory -Force $HostDir | Out-Null
$NativeFlags = @('cc', '-target', 'x86_64-windows-gnu', '-std=c99', '-O0',
                 '-Wall', '-Wextra', '-Wpedantic', '-Werror',
                 '-fsanitize=undefined', '-fsanitize-trap=undefined', '-Iinclude')
$AllSrc   = @(Get-ChildItem -Path 'src' -Recurse -Filter '*.c' | Sort-Object FullName | ForEach-Object { $_.FullName })
$MotorSrc = @('src\hal\hal_motor.c', 'src\mock\mock_motor.c')

function Build-Native([string]$Name, [string[]]$Sources) {
    $exe = Join-Path $HostDir "$Name.exe"
    if (Test-Path $exe) { Remove-Item $exe -Force }
    $b = Invoke-Tool $Py (@('-m', 'ziglang') + $NativeFlags + $Sources + @('-o', $exe))
    if ($b.Code -ne 0 -or -not (Test-Path $exe)) {
        Add-Result "build $Name" 'FAIL' ("compiler exit {0}: {1}" -f $b.Code, (($b.Out | Select-Object -First 5) -join ' | '))
        return $null
    }
    Add-Result "build $Name" 'PASS' 'native x86_64-windows-gnu, -Werror, UBSan trap' $false
    return $exe
}

# ---------------------------------------------------------------------------
# 2-4. Native C tests and demos
# ---------------------------------------------------------------------------
if ($ZigOk) {
    Write-Host "== 2. Full C HAL suite (native) ==" -ForegroundColor Cyan
    $exe = Build-Native 'test_c_hal_suite' (@('tests\test_c_hal_suite.c') + $AllSrc)
    if ($exe) {
        $r = Invoke-Tool $exe @()
        $summary = ($r.Out | Where-Object { $_ -match 'TOTAL C ASSERTIONS|ASSERTIONS FAILED' }) -join '; '
        $ok = ($r.Code -eq 0) -and (($r.Out -join "`n") -match 'ASSERTIONS FAILED:\s+0\b')
        if ($ok) { Add-Result 'run test_c_hal_suite' 'PASS' $summary }
        else { Add-Result 'run test_c_hal_suite' 'FAIL' ("exit {0}; {1}; {2}" -f $r.Code, $summary, (($r.Out | Where-Object { $_ -match 'FAIL' }) -join ' | ')) }
    }

    Write-Host "== 3. Motor control module tests (native) ==" -ForegroundColor Cyan
    $exe = Build-Native 'test_motor_control' (@('modules\motor_control\tests\test_motor_control.c') + $MotorSrc)
    if ($exe) {
        $r = Invoke-Tool $exe @()
        $summary = ($r.Out | Where-Object { $_ -match '^CHECKS:' }) -join ''
        if ($r.Code -eq 0) { Add-Result 'run test_motor_control' 'PASS' $summary }
        else { Add-Result 'run test_motor_control' 'FAIL' ("exit {0}; {1}; {2}" -f $r.Code, $summary, (($r.Out | Where-Object { $_ -match 'FAIL' }) -join ' | ')) }
    }

    Write-Host "== 4. Motor control demos vs expected output ==" -ForegroundColor Cyan
    $ExpectedDir = 'modules\motor_control\expected_output'
    New-Item -ItemType Directory -Force $ExpectedDir | Out-Null
    $demos = @(
        @{ Name = 'motor_demo';            Src = 'modules\motor_control\simulation\motor_demo.c' },
        @{ Name = 'finger_close_open_sim'; Src = 'modules\motor_control\simulation\finger_close_open_sim.c' },
        @{ Name = 'basic_usage';           Src = 'modules\motor_control\examples\basic_usage.c' }
    )
    foreach ($d in $demos) {
        $exe = Build-Native $d.Name (@($d.Src) + $MotorSrc)
        if (-not $exe) { continue }
        $r = Invoke-Tool $exe @()
        if ($r.Code -ne 0) { Add-Result "run $($d.Name)" 'FAIL' "exit $($r.Code)"; continue }
        $actual = Normalize-Text $r.Out
        $expFile = Join-Path $ExpectedDir "$($d.Name).txt"
        if ($UpdateExpected) {
            [System.IO.File]::WriteAllText((Join-Path $Root $expFile), $actual + "`n", (New-Object System.Text.UTF8Encoding($false)))
            Add-Result "run $($d.Name)" 'UPDATED' "rewrote $expFile ($($r.Out.Count) lines)"
        } elseif (-not (Test-Path $expFile)) {
            Add-Result "run $($d.Name)" 'FAIL' "missing $expFile (run with -UpdateExpected after review)"
        } else {
            $expected = Normalize-Text (Get-Content $expFile)
            if ($expected -ceq $actual) { Add-Result "run $($d.Name)" 'PASS' "output identical to $expFile ($($r.Out.Count) lines)" }
            else {
                $a = $actual -split "`n"; $e = $expected -split "`n"; $i = 0
                while ($i -lt [Math]::Min($a.Count, $e.Count) -and $a[$i] -ceq $e[$i]) { $i++ }
                Add-Result "run $($d.Name)" 'FAIL' ("output differs from {0} at line {1}" -f $expFile, ($i + 1))
            }
        }
    }
} else {
    foreach ($s in @('run test_c_hal_suite', 'run test_motor_control', 'run motor demos')) {
        Add-Result $s 'FAIL' 'not run: Zig unavailable (required for native C tests)'
    }
}

# ---------------------------------------------------------------------------
# 5. ESP32 cross-compilation (objects only, no firmware link)
# ---------------------------------------------------------------------------
Write-Host "== 5. ESP32 object compilation ==" -ForegroundColor Cyan
$targets = @(
    @{ Name = 'ESP32-C6 (RISC-V)';   Gcc = $RvGcc; Dir = 'build\riscv32' },
    @{ Name = 'ESP32-CAM (Xtensa)';  Gcc = $XtGcc; Dir = 'build\xtensa' }
)
foreach ($t in $targets) {
    if ($SkipCross) { Add-Result "compile $($t.Name)" 'SKIP' '-SkipCross given'; continue }
    if (-not $t.Gcc) { Add-Result "compile $($t.Name)" 'SKIP' 'compiler not found (install Arduino ESP32 core or set APH_RISCV_GCC / APH_XTENSA_GCC)'; continue }
    New-Item -ItemType Directory -Force $t.Dir | Out-Null
    $ok = 0; $bad = @()
    foreach ($f in $AllSrc) {
        $obj = Join-Path $t.Dir (([IO.Path]::GetFileNameWithoutExtension($f)) + '.o')
        if (Test-Path $obj) { Remove-Item $obj -Force }
        $c = Invoke-Tool $t.Gcc @('-std=c99', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-Iinclude', '-c', $f, '-o', $obj)
        if ($c.Code -eq 0 -and (Test-Path $obj)) { $ok++ } else { $bad += [IO.Path]::GetFileName($f) }
    }
    if ($bad.Count -eq 0) { Add-Result "compile $($t.Name)" 'PASS' "$ok/$($AllSrc.Count) objects, 0 warnings (-Werror); objects only, no firmware image" }
    else { Add-Result "compile $($t.Name)" 'FAIL' ("{0}/{1} ok; failed: {2}" -f $ok, $AllSrc.Count, ($bad -join ', ')) }
}

# ---------------------------------------------------------------------------
# 6. Python behavioural models (supplementary; they do NOT execute C code)
# ---------------------------------------------------------------------------
Write-Host "== 6. Python behavioural models (supplementary) ==" -ForegroundColor Cyan
if ($Py) {
    $r = Invoke-Tool $Py @('tests\run_all_hal_tests.py')
    $txt = $r.Out -join "`n"
    $runM = [regex]::Match($txt, 'Total Tests Run:\s*(\d+)'); $failM = [regex]::Match($txt, 'Failures:\s*(\d+)'); $errM = [regex]::Match($txt, 'Errors:\s*(\d+)')
    $detail = "models only, not C: run={0} failures={1} errors={2}" -f $runM.Groups[1].Value, $failM.Groups[1].Value, $errM.Groups[1].Value
    if ($r.Code -eq 0) { Add-Result 'python behavioural models' 'PASS' $detail $false }
    else { Add-Result 'python behavioural models' 'FAIL' $detail $false }
} else { Add-Result 'python behavioural models' 'SKIP' 'no Python' $false }

# ---------------------------------------------------------------------------
# 7. Documentation checks (motor_control pilot)
# ---------------------------------------------------------------------------
Write-Host "== 7. Documentation checks ==" -ForegroundColor Cyan
$docFiles = @(Get-ChildItem -Path 'modules\motor_control' -Recurse -Filter '*.md') +
            @(Get-Item 'docs\modules\motor_interface.md', 'docs\ELECTRONICS_DECISION_SHEET.md') +
            @(Get-ChildItem -Path 'docs\decisions' -Filter '*.md' -ErrorAction SilentlyContinue)
$broken = @(); $linkCount = 0
foreach ($md in $docFiles) {
    $text = [IO.File]::ReadAllText($md.FullName)
    foreach ($m in [regex]::Matches($text, '\]\(([^)\s]+)\)')) {
        $target = $m.Groups[1].Value
        if ($target -match '^(https?:|mailto:|#)') { continue }
        $target = [Uri]::UnescapeDataString(($target -split '#')[0])
        $linkCount++
        $resolved = Join-Path $md.DirectoryName $target
        if (-not (Test-Path $resolved)) { $broken += ("{0} -> {1}" -f $md.Name, $target) }
    }
}
if ($broken.Count -eq 0) { Add-Result 'doc links' 'PASS' "$linkCount relative links in $($docFiles.Count) files resolve" }
else { Add-Result 'doc links' 'FAIL' ("broken: " + ($broken -join '; ')) }

# Every hal_motor_* / mock_motor_* name used in the docs must exist in the real headers or sources.
$api = (@('include\hal\hal_motor.h', 'include\mock\mock_motor.h', 'src\hal\hal_motor.c', 'src\mock\mock_motor.c') |
        ForEach-Object { [IO.File]::ReadAllText((Join-Path $Root $_)) }) -join "`n"
$unknown = @()
foreach ($md in $docFiles) {
    $text = [IO.File]::ReadAllText($md.FullName)
    foreach ($m in [regex]::Matches($text, '\b(hal_motor_[a-z_]+|mock_motor_[a-z_]+)\b')) {
        $n = $m.Groups[1].Value
        if ($api -notmatch ('\b' + [regex]::Escape($n) + '\b') -and $unknown -notcontains $n) { $unknown += $n }
    }
}
if ($unknown.Count -eq 0) { Add-Result 'doc API names' 'PASS' 'every hal_motor_* / mock_motor_* name in the docs exists in the real code' }
else { Add-Result 'doc API names' 'FAIL' ("unknown names: " + ($unknown -join ', ')) }

# ---------------------------------------------------------------------------
# Summary
# ---------------------------------------------------------------------------
Write-Host ""
Write-Host "================ SUMMARY ================" -ForegroundColor Cyan
$Results | Format-Table -AutoSize Result, Required, Step, Detail | Out-String -Width 250 | Write-Host
$failedRequired = @($Results | Where-Object { $_.Result -eq 'FAIL' -and $_.Required })
$skipped = @($Results | Where-Object { $_.Result -eq 'SKIP' })
Write-Host ("Required failures: {0}   Skipped: {1}" -f $failedRequired.Count, $skipped.Count)
if ($failedRequired.Count -gt 0) { Write-Host 'RESULT: FAIL' -ForegroundColor Red; exit 1 }
Write-Host 'RESULT: PASS' -ForegroundColor Green
exit 0
