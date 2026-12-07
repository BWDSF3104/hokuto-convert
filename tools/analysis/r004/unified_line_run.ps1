param(
    [ValidateSet("input", "main")]
    [string]$Line = "input",
    [string]$DumpDir = "",
    [string]$TargetVblank = "",
    [string]$BuildDir = "scratch/build/PS2Recomp_unified_dev_noltcg_ninja",
    [switch]$Lean,
    [switch]$Diag,
    [bool]$ReadbackDiag = $false,
    [switch]$R010Diag,
    [switch]$WatchStackDiag,
    [switch]$AggressiveLogs,
    [switch]$SemaDiag,
    [switch]$DryRun
)

# Canonical run-launch script for the unified tree (2026-12-06, task 2026-12-06-three-tree-unified-integration P4).
# Mirrors:
#   -Line input: .114 profile fps-dev-noltcg-ninja-input-padflow-diag (input_sio2jump_4, input-line phase-1 complete run:
#     scenario START presses 100..59800 / 300 interval, TARGET_VBLANK=60000, stall sample ticks 1, input/padread diag, DIAG_STOP)
#   -Line main:  tools/analysis/r004/main_run_capture_fullenv.ps1 (canonical GPU fullenv)
#     + PS2X_R013_TARGET_VBLANK from main_wall_progress_long_build_run.ps1 (long-run cap, stall-detection safety net)
# Do not add/remove profiles.json. Only per-run varying items (DumpDir / TargetVblank) are parameterized.
#
# Default policy for capture (dump / r011 state-hash) (2026-12-06 user instruction; also the default for jump-in canonical config):
#   The capture goal is state near the predicted stop point (0x225210, ~170,600 vblank); sampling every 100 vblank
#   across the reached interval is unnecessary. Existing env has no "near-only" mechanism, so continuous sampling is
#   disabled (default) during the run, leaving the terminal dump at the stop point (capture on target/stall).
#   Continuous state-hash / callback-stack diagnostics only with explicit -Diag (for state-comparison runs).
#   [guest-branch:missing-target] is a runtime-default diagnostic needed as gate evidence (zero-count matching),
#   so it survives in all modes. r004 dispatch trace knobs (PS2X_R004_DIAG_STOP etc.) are not set for main.
#
# 2026-12-07 diagnostic inventory (task 2026-12-06-three-tree-unified-integration):
#   By default neither the runtime nor this script enables any measurement. Independent opt-in per purpose:
#     -Diag (state-hash / callback-stack), -R010Diag (r010 dispatch/heap), -WatchStackDiag (stack watch),
#     -ReadbackDiag (GS-authoritative readback, resolved, default OFF), input measurement under -Diag,
#     -SemaDiag (sema/deadlock trigger capture + SignalSema ring, default OFF, observation only).
#   No removal; opt-in is the base. Only determinism (state-hash) and GS authority (readback) may be treated as resolved.
#
# -Lean: light gate run (main-line gate verification). Continuous sampling OFF (default), TARGET_VBLANK default 200000,
#   stall-detection safety net ON, terminal dump capture. GS-authority evidence env (GS_BACKEND=pcsx2 / GS_AUTHORITATIVE=1) kept.
#   GPU_READBACK_DIAG default OFF since 2026-12-07 (readback diagnostic resolved; explicit opt-in via -ReadbackDiag).
# Note: PS2X_PERF_LOG is a no-op in the unified tree ([perf] output removed per vendor 2026-12-04 decision
#   decisions/2026-12-04-main-f-lightweight-fps-log-removal.md; env kept for input-profile fidelity).
# Note: exe defaults to the unified-tree build dir. Do not run with main-line/input-line old-tree exes.

$ErrorActionPreference = "Continue"

$ProjectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot "..\..\.."))
Set-Location $ProjectRoot

if (-not $DumpDir) {
    if ($Lean) { $DumpDir = "scratch/r056_unified_main_lean_1" }
    elseif ($Line -eq "input") { $DumpDir = "scratch/r054_unified_input_60000" }
    else { $DumpDir = "scratch/r055_unified_main_wall_1" }
}
if (-not $TargetVblank) {
    if ($Lean) { $TargetVblank = "200000" }
    elseif ($Line -eq "input") { $TargetVblank = "60000" }
    else { $TargetVblank = "1000000" }
}

# Common env (both lines, GPU authoritative + candidate runner canonical base)
$env:PS2X_GUEST_HEAP_GUARD = "0"
$env:PS2X_SCHED_DETERMINISTIC = "1"
# GPU_READBACK_DIAG is enabled by presence (gs_frontend.cpp: getenv != nullptr).
# To disable, remove the env (setting "0" does not disable). -ReadbackDiag:$false unsets it.
if ($ReadbackDiag) { $env:PS2X_GPU_READBACK_DIAG = "1" }
else { Remove-Item Env:PS2X_GPU_READBACK_DIAG -ErrorAction SilentlyContinue }
$env:PS2X_GS_BACKEND = "pcsx2"
$env:PS2X_GS_AUTHORITATIVE = "1"
$env:PS2X_PCSX2GS_DLL = "scratch\build\pcsx2gs\Release\pcsx2gs.dll"
$env:PS2X_PCSX2GS_RESOURCES = "scratch\vendor_unified\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources"
$env:PS2X_PCSX2GS_CACHE = "scratch\pcsx2gs_cache"
$env:PS2X_PCSX2GS_SCALE = "1"
$env:PS2X_PCSX2GS_VSYNC = "0"
$env:PS2X_R013_TARGET_VBLANK = $TargetVblank
$env:PS2X_R013_DUMP_DIR = $DumpDir

# Continuous-sampling diagnostics: default off (near-only = terminal dump capture). ON only with explicit -Diag.
if ($Diag) {
    $env:PS2X_CALLBACK_STACK_DIAG = "1"
    $env:PS2X_STATE_HASH = "100"
}
# r010 dispatch diagnostics (detach/walk/pump/heap/dl-trace): default off, independent opt-in (2026-12-07 diagnostic inventory).
if ($R010Diag) { $env:PS2X_R010_DIAG = "1" }
# Stack-range write watch ([watch:write-stack-range]): default off, independent opt-in.
if ($WatchStackDiag) { $env:PS2X_WATCH_STACK_DIAG = "1" }
if ($SemaDiag) { $env:PS2X_SEMA_DEADLOCK_DIAG = "1" }
# Aggressive logs ([gs:*] and other PS2_IF_AGRESSIVE_LOGS): default off, independent opt-in (2026-12-07 user decision).
if ($AggressiveLogs) { $env:PS2X_AGRESSIVE_LOGS = "1" }

if ($Line -eq "input") {
    $items = @()
    for ($v = 100; $v -le 59800; $v += 300) { $items += ("{0}:START:75" -f $v) }
    $env:PS2X_INPUT_SCENARIO = $items -join "|"
    # Input-line measurement: default off, opt-in only with explicit -Diag (independent per purpose, 2026-12-07 diagnostic inventory).
    if ($Diag) {
        $env:PS2X_INPUT_DIAG = "1"
        $env:PS2X_PAD_READ_DIAG = "1"
        $env:PS2X_PERF_LOG = "1"
        $env:PS2X_GS_STATS = "1"
        $env:PS2X_R004_DIAG_STOP = "1"
        $env:PS2X_R013_STALL_SAMPLE_TICKS = "1"
    }
}
else {
    # Stall-detection safety net (same termination mechanism as r039), terminal dump capture
    $env:PS2X_R013_STALL_DUMP = "1"
    $env:PS2X_R013_STALL_SAMPLES = "20"
    $env:PS2X_R013_STALL_SAMPLE_TICKS = "120"
}

Write-Output ("unified_line_run: line={0} lean={1} diag={2} dump={3} target_vblank={4} exe={5}" -f $Line, $Lean.IsPresent, $Diag.IsPresent, $DumpDir, $TargetVblank, (Join-Path $BuildDir "ps2xRuntime/ps2EntryRunner.exe"))

if ($DryRun) {
    Write-Output "dry-run: run not executed"
    exit 0
}

& (Join-Path $BuildDir "ps2xRuntime/ps2EntryRunner.exe") "scratch/extracted/SLPM_666.60"
exit $LASTEXITCODE