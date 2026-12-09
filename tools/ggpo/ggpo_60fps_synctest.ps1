param(
    [int]$TargetFrames = 200,
    [string]$ExeRel = "scratch\build\PS2Recomp_ggpo_ninja\ps2xRuntime\ps2EntryRunner.exe",
    [string]$ElfRel = "scratch\extracted\SLPM_666.60"
)
# ggpo_60fps_synctest.ps1 — GGPO 60fps single-seat synctest timing run for the
# .114 relay (task 2026-12-09-ggpo-online-stage; user decision 2026-12-10:
# single-seat timing run, no peer/sync; rollback verification deferred to live).
#
# synctest mode = headless fixed-step single seat (no peer). GGPO runs each frame
# twice (prediction + verify, design §3.4), so the session-mode per-frame cost is
# roughly half the synctest loop figure; per-op timing (save/load/step) is printed
# by printTimingSummary(). The 60fps verdict reads the [ggpo:timing] loop line
# (fps_equiv vs the 16667us budget) plus the per-op breakdown.
#
# Delta gate stays OFF (full saveState path) — Stage 1 60fps uses full save; the
# delta path (KI-42) is Stage 2. Deterministic scheduler + no heap guard (harness
# canon, same as the loopback harness).
#
# The build is done by the relay profile (configureCommand/buildCommand); this
# script never builds. M1: exe runs from its build directory with GGPO.dll staged
# beside it (POST_BUILD). M9: log names (ggpo_60fps_synctest_*) differ from the
# job slug. Windows PowerShell 5.1 compatible (no pwsh on .114); comments in
# English per the global code-comment rule.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location -LiteralPath $root
$exe = Join-Path $root $ExeRel
$elf = Join-Path $root $ElfRel
$exeDir = Split-Path -Parent $exe
if (-not (Test-Path -LiteralPath $exe)) { throw "exe not found: $exe" }
if (-not (Test-Path -LiteralPath (Join-Path $exeDir "GGPO.dll"))) { throw "GGPO.dll not found next to exe: $exeDir" }
if (-not (Test-Path -LiteralPath $elf)) { throw "elf not found: $elf" }
$scratchDir = Join-Path $root "scratch"
if (-not (Test-Path -LiteralPath $scratchDir)) {
    New-Item -ItemType Directory -Path $scratchDir -Force | Out-Null
}

# synctest env: single seat, no peer/port/seat. Deterministic scheduler + no heap
# guard. Delta OFF (full save). Clear any inherited peer/delta/phase-timing vars
# so the run is a clean single-seat full-save timing measurement.
$env:PS2X_GGPO_MODE = "synctest"
$env:PS2X_SCHED_DETERMINISTIC = "1"
$env:PS2X_GUEST_HEAP_GUARD = "0"
$env:PS2X_GGPO_TARGET_FRAMES = "$TargetFrames"
$env:PS2X_GGPO_TEST_INPUT = "0xFFFF"
Remove-Item Env:PS2X_GGPO_DELTA -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_GGPO_PEER -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_GGPO_SEAT -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_GGPO_PHASE_TIMING -ErrorAction SilentlyContinue

$outLog = Join-Path $scratchDir "ggpo_60fps_synctest_out.log"
$errLog = Join-Path $scratchDir "ggpo_60fps_synctest_err.log"
"60FPS-SYNCTEST: start $(Get-Date -Format 'HH:mm:ss') target=${TargetFrames}f mode=synctest exe=$ExeRel"
$p = Start-Process -FilePath $exe -ArgumentList "`"$elf`"" -WorkingDirectory $root `
    -RedirectStandardOutput $outLog -RedirectStandardError $errLog -PassThru -NoNewWindow
$exited = $p.WaitForExit(300000)
if (-not $exited) {
    "60FPS-SYNCTEST: TIMEOUT 300s (process left running)"
    exit 2
}
# Start-Process -PassThru with -RedirectStandardOutput/-RedirectStandardError does
# not reliably cache .ExitCode (it reads back $null on Windows PowerShell 5.1), so a
# plain `if ($exitCode -ne 0)` mis-fires on $null ($null -ne 0 is True) and reports a
# false exit 1 even when the runner completed. Fall back to inferring completion from
# the timing summary the runner prints on a successful synctest finish; only report
# exit 1 when the process exited non-zero AND no timing line was produced.
$exitCode = $p.ExitCode
"60FPS-SYNCTEST: exit=$exitCode end $(Get-Date -Format 'HH:mm:ss')"
"--- [ggpo:timing] + key lines ---"
$keyLines = @()
if (Test-Path -LiteralPath $errLog) {
    $keyLines = @(Select-String -Path $errLog -Pattern "\[ggpo:timing\]|\[ggpo\] synctest started|\[ggpo\] driver loop|diverg|mismatch|DebugBreak|advanceOneFrame failed|not found in state|delta chain gap|no full base" | ForEach-Object { $_.Line })
}
if ($keyLines.Count -gt 0) { $keyLines } else { "(no stderr log or no key lines: $errLog)" }
$completed = $keyLines -match '\[ggpo:timing\] loop'
if ($null -ne $exitCode) {
    if ($exitCode -ne 0) { exit 1 }
    exit 0
}
# ExitCode unavailable (Start-Process redirect quirk): infer from the timing summary.
if ($completed) { exit 0 }
exit 1