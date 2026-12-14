param(
    [ValidateSet("input", "main")]
    [string]$Line = "input",
    [string]$DumpDir = "",
    [string]$TargetVblank = "",
    [string]$BuildDir = "scratch/build/PS2Recomp_unified_dev_noltcg_ninja",
    [string]$ExePath = "",
    [string]$PadVidPid = "",
    [string]$RunName = "",
    [string]$LogFile = "",
    [string]$CacheDir = "",
    [string]$DisplayMode = "",
    [int]$DisplayWidth = 0,
    [int]$DisplayHeight = 0,
    [int]$GsScale = 1,
    [int]$FpsLimit = 0,
    [switch]$Vsync,
    [switch]$Interactive,
    [switch]$Lean,
    [switch]$Diag,
    [bool]$ReadbackDiag = $false,
    [switch]$R010Diag,
    [switch]$WatchStackDiag,
    [switch]$AggressiveLogs,
    [switch]$SemaDiag,
    [switch]$DiagStop,
    [switch]$MinimalPresent,
    [switch]$JumpinDiscover,
    [int]$JumpinMaxVblank = 100000,
    [int]$JumpinMaxSkips = 10000,
    [switch]$MainPriorityDiag,
    [switch]$MainSemaDiag,
    [switch]$CompletionSemaDiag,
    [int]$CompletionSemaCap = 0,
    [int]$StallSamples = 800,
    [int]$StallSampleTicks = 120,
    [switch]$DryRun
)

# Canonical run-launch script for the unified tree (2026-12-06, task 2026-12-06-three-tree-unified-integration P4).
#
# CANONICAL RUNNER POLICY (user instruction 2026-12-07, task 2026-12-05-main-wall section 2):
#   - Every run goes through this script. No per-run scripts. New conditions become
#     switches here, not separate scripts.
#   - A/B comparison = invoke this script twice (switch ON / OFF).
#   - Interactive runs are integrated here as -Interactive (no separate launcher script).
#   - Build scripts (ninja_*.ps1) and docs/ai/tmp disposable probes are not runners
#     and are out of scope for this policy.
#   - Legacy main_run_*.ps1 replacement table: docs/ai/rules/unified-line-runner-canonical.md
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
#   so it survives in all modes. r004 dispatch trace knobs (PS2X_R004_DIAG_STOP etc.) are not set for main
#   unless -DiagStop is given.
#
# 2026-12-07 diagnostic inventory (task 2026-12-06-three-tree-unified-integration):
#   By default neither the runtime nor this script enables any measurement. Independent opt-in per purpose:
#     -Diag (state-hash / callback-stack), -R010Diag (r010 dispatch/heap), -WatchStackDiag (stack watch),
#     -ReadbackDiag (GS-authoritative readback, resolved, default OFF), input measurement under -Diag,
#     -SemaDiag (sema/deadlock trigger capture + SignalSema ring, default OFF, observation only).
#   No removal; opt-in is the base. Only determinism (state-hash) and GS authority (readback) may be treated as resolved.
#
# 2026-12-07 switches added from the main_run_*.ps1 review (section 2 table; runtime knobs verified live):
#     -DiagStop        PS2X_R004_DIAG_STOP=1 (count=1: collect first missing-target report, then auto-stop;
#                      was in main_run_baseline / main_run_fastforward)
#     -MinimalPresent  PS2X_R013_MINIMAL_PRESENT (presence-based; skip host frame copy/upload, GS pipeline keeps
#                      running; was in main_run_fastforward)
#     -JumpinDiscover  PS2X_JUMPIN_DISCOVER=1 + -JumpinMaxVblank (default 100000) + -JumpinMaxSkips
#                      (default 10000); was in main_run_jumpin_discover_fullenv
#     -MainPriorityDiag  PS2X_MAIN_PRIORITY_DIAG=1 + FROM_VBLANK=10000 + MAX=400 (legacy r021 values);
#                      was in main_run_sema_wait_diag
#     -MainSemaDiag     PS2X_MAIN_SEMA_DIAG=1 + FROM_VBLANK=10000; was in main_run_sema_wait_diag.
#                      NOTE: the legacy script's PS2X_MAIN_SEMA_DIAG_MAX is NOT read by the current runtime;
#                      current caps are SIGNAL_MAX/OTHER_MAX/SUMMARY_EVERY/MAX_SUMMARIES (runtime defaults).
#     -CompletionSemaDiag  PS2X_COMPLETION_SEMA_DIAG=1 (request-completion sema lifecycle log; added 2026-12-08
#                      for the stall investigation task main-wall-sema-pump-scheduler-diag, instrumentation (a)).
#     -CompletionSemaCap N  PS2X_COMPLETION_SEMA_CAP=N (runtime default 65536, exhausted at ~vblank 29761 in
#                      r087 - raise for long stall-hunt runs; runtime prints a one-shot CAP_REACHED marker).
#     -StallSamples / -StallSampleTicks  stall-net window (default 800/120 = 96,000 ticks since 2026-12-08:
#                      widened from 20/120 to cover transient CD reads up to ~10s across the observed host-loop
#                      rate range 5214-9133 ticks/s; task 2026-12-08-jumpin-autoop-resume. Interim 60/300 per KI-20261208-36)
#
# 2026-12-07 run-identity arguments (section 3, user instruction; paths revised same day):
#     -RunName   consolidates all run output under scratch/runs/<RunName>/: DumpDir =
#                scratch/runs/<RunName>, log = scratch/runs/<RunName>/<RunName>.log,
#                GS cache = scratch/runs/<RunName>/gs_cache. Explicit -DumpDir / -LogFile /
#                -CacheDir override the derived values. Without -RunName the previous
#                defaults are kept (backward compatible). Past flat scratch logs/dumps and
#                build logs are out of scope (not moved).
#     -LogFile   this script redirects its own stdout and the runner's stdout/stderr to the file
#                (overwrite: fresh log per run), so parallel runs never mix. Console gets a "log ->" pointer.
#     -CacheDir  GS cache directory (default scratch\pcsx2gs_cache, shared across runs when not derived).
#     -Interactive  main-line manual play test: no target vblank, no stall net, runs until stopped
#                   (window close / `[run] exiting loop`; terminal dump still captured). Sets
#                   PS2X_PAD_READ_DIAG=1 because pad-input evidence is the purpose of interactive runs
#                   (capped at 128 lines). Requires -Line main. Replaces the former
#                   docs/ai/tmp/launch_local_hid_interactive.ps1 launcher.
#                   2026-12-14 (controller-verification prep): interactive play now follows the
#                   launcher local-play precedent (launcher_win32.cpp ApplyEnv clears the GGPO env
#                   combo for local play): PS2X_SCHED_DETERMINISTIC is removed (deterministic
#                   scheduling is a GGPO step() precondition, not a play setting; Track C
#                   production-form run paced 58.7 vblank/s without it), and synthetic-input / GGPO
#                   online env from the caller shell is defensively removed (scenario/auto-op/
#                   injected input take priority over HID in PSPadBackend::readState; a leaked
#                   PS2X_GGPO_MODE would switch the runner to the online loop).
#     -ExePath      explicit runner exe path (overrides the -BuildDir-derived path). Needed for the
#                   Release LTCG canonical exe (scratch/build/PS2Recomp_unified_release_ltcg/
#                   ps2xRuntime/Release/ps2EntryRunner.exe), whose layout does not match the
#                   <BuildDir>/ps2xRuntime/ps2EntryRunner.exe derivation.
#     -PadVidPid    PS2X_PAD_CONTROLLER_VID_PID ("VID:PID" hex, e.g. 054C:0DF2 = DualSense Edge)
#                   to pin the HID device selection; unset removes the env (no caller leakage).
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

if ($Interactive -and $Line -ne "main") {
    throw "-Interactive requires -Line main (interactive = manual play test on the main line)"
}
if ($Interactive -and $TargetVblank) {
    Write-Output "warning: -Interactive runs without a target vblank; -TargetVblank is ignored"
}

# -RunName derivation (2026-12-07 revision): all run output under scratch/runs/<RunName>/:
#   DumpDir = scratch/runs/<RunName>, LogFile = scratch/runs/<RunName>/<RunName>.log,
#   CacheDir = scratch/runs/<RunName>/gs_cache. Explicit -DumpDir / -LogFile / -CacheDir win.
#   Without -RunName the previous defaults are kept (backward compatible). Past flat scratch
#   logs/dumps and build logs are out of scope (not moved).
if ($RunName) {
    $runDir = "scratch/runs/$RunName"
    if (-not $DumpDir) { $DumpDir = $runDir }
    if (-not $LogFile) { $LogFile = "$runDir/$RunName.log" }
    $cacheDerived = -not $CacheDir
    if ($cacheDerived) { $CacheDir = "$runDir/gs_cache" }
}
if (-not $CacheDir) { $CacheDir = "scratch\pcsx2gs_cache" }

if (-not $DumpDir) {
    if ($Lean) { $DumpDir = "scratch/r056_unified_main_lean_1" }
    elseif ($Line -eq "input") { $DumpDir = "scratch/r054_unified_input_60000" }
    else { $DumpDir = "scratch/r055_unified_main_wall_1" }
}
if (-not $TargetVblank -and -not $Interactive) {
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
$env:PS2X_PCSX2GS_CACHE = $CacheDir
# GS presentation scale (Outlook 2: pure-2D high resolution). Guest frame buffer
# stays 640x448; the multiplier only scales the presented image (DLL
# UpscaleMultiplier, Bridge.cpp). Default 1 = native (backward compatible).
if ($GsScale -lt 1) { $GsScale = 1 }
$env:PS2X_PCSX2GS_SCALE = "$GsScale"
if ($Vsync) { $env:PS2X_PCSX2GS_VSYNC = "1" } else { $env:PS2X_PCSX2GS_VSYNC = "0" }
$env:PS2X_R013_DUMP_DIR = $DumpDir
if (-not $Interactive) { $env:PS2X_R013_TARGET_VBLANK = $TargetVblank }

# Display (Outlook 1: resolution selection + fullscreen/borderless, original AR kept). Set only when
# specified; unset otherwise so an external env cannot leak (default = runner native 640x448 windowed).
if ($DisplayMode) { $env:PS2X_DISPLAY_MODE = $DisplayMode } else { Remove-Item Env:PS2X_DISPLAY_MODE -ErrorAction SilentlyContinue }
if ($DisplayWidth -gt 0) { $env:PS2X_DISPLAY_WIDTH = "$DisplayWidth" } else { Remove-Item Env:PS2X_DISPLAY_WIDTH -ErrorAction SilentlyContinue }
if ($DisplayHeight -gt 0) { $env:PS2X_DISPLAY_HEIGHT = "$DisplayHeight" } else { Remove-Item Env:PS2X_DISPLAY_HEIGHT -ErrorAction SilentlyContinue }
# Frame-rate limit (Outlook 1 launcher: default original 60). 0 = unset -> runner default 60.
if ($FpsLimit -gt 0) { $env:PS2X_HOST_TARGET_FPS = "$FpsLimit" } else { Remove-Item Env:PS2X_HOST_TARGET_FPS -ErrorAction SilentlyContinue }
# HID device pinning (controller-verification prep 2026-12-14): set only when specified; unset
# otherwise so an external env cannot leak. Unset = runner fallback (first game controller found).
if ($PadVidPid) { $env:PS2X_PAD_CONTROLLER_VID_PID = $PadVidPid } else { Remove-Item Env:PS2X_PAD_CONTROLLER_VID_PID -ErrorAction SilentlyContinue }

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
# 2026-12-07 review switches (main_run_*.ps1 purposes; see header and rules/unified-line-runner-canonical.md).
if ($DiagStop) { $env:PS2X_R004_DIAG_STOP = "1" }
if ($MinimalPresent) { $env:PS2X_R013_MINIMAL_PRESENT = "1" }
if ($JumpinDiscover) {
    $env:PS2X_JUMPIN_DISCOVER = "1"
    $env:PS2X_JUMPIN_DISCOVER_MAX_VBLANK = "$JumpinMaxVblank"
    $env:PS2X_JUMPIN_DISCOVER_MAX_SKIPS = "$JumpinMaxSkips"
}
if ($MainPriorityDiag) {
    $env:PS2X_MAIN_PRIORITY_DIAG = "1"
    $env:PS2X_MAIN_PRIORITY_DIAG_FROM_VBLANK = "10000"
    $env:PS2X_MAIN_PRIORITY_DIAG_MAX = "400"
}
if ($MainSemaDiag) {
    $env:PS2X_MAIN_SEMA_DIAG = "1"
    $env:PS2X_MAIN_SEMA_DIAG_FROM_VBLANK = "10000"
}
# Completion-sema lifecycle diag (stall investigation instrumentation (a), 2026-12-08):
# presence-gated env, so unset when the switch is off to prevent caller-env leakage.
if ($CompletionSemaDiag) { $env:PS2X_COMPLETION_SEMA_DIAG = "1" } else { Remove-Item Env:PS2X_COMPLETION_SEMA_DIAG -ErrorAction SilentlyContinue }
if ($CompletionSemaCap -gt 0) { $env:PS2X_COMPLETION_SEMA_CAP = "$CompletionSemaCap" } else { Remove-Item Env:PS2X_COMPLETION_SEMA_CAP -ErrorAction SilentlyContinue }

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
elseif (-not $Interactive) {
    # Stall-detection safety net (same termination mechanism as r039), terminal dump capture.
    # Window parameterized 2026-12-07; default widened to 800/120 = 96,000 ticks 2026-12-08 (covers ~10s transient
    # CD reads across observed host-loop rates 5214-9133 ticks/s; previous 20/120 false-fired on multi-second CD reads).
    $env:PS2X_R013_STALL_DUMP = "1"
    $env:PS2X_R013_STALL_SAMPLES = "$StallSamples"
    $env:PS2X_R013_STALL_SAMPLE_TICKS = "$StallSampleTicks"
}
else {
    # Interactive main-line run: no target vblank, no stall net, runs until stopped.
    # Pad-read diag on: pad-input evidence is the purpose of interactive runs (capped at 128 lines).
    $env:PS2X_PAD_READ_DIAG = "1"
    # One-shot startup dump of the effective controller binding table (existing runtime knob,
    # ps2_pad.cpp: PS2X_CONTROLLER_MAP_DUMP=1). Startup-only log, no per-frame cost; verifies
    # which map file/env was loaded and the effective bindings before any button is pressed.
    $env:PS2X_CONTROLLER_MAP_DUMP = "1"
    # 2026-12-14 (controller-verification prep): interactive play follows the launcher local-play
    # precedent (launcher_win32.cpp ApplyEnv: local play clears the GGPO env combo so it is
    # bit-for-bit the pre-GGPO behavior). The common env above sets SCHED_DETERMINISTIC=1 for
    # capture/wall runs; deterministic scheduling is a GGPO step() precondition, not a play
    # setting (Track C production-form run paced 58.7 vblank/s without it; see header note).
    Remove-Item Env:PS2X_SCHED_DETERMINISTIC -ErrorAction SilentlyContinue
    # Defensive removals: synthetic-input / GGPO-online env from the caller shell must not leak
    # into an interactive HID play run. PSPadBackend::readState priority is injected > auto-op >
    # scenario > hid, so any leaked synthetic source would shadow real controller input; a leaked
    # PS2X_GGPO_MODE would switch the runner to the online loop entirely.
    foreach ($guardVar in @("PS2X_INPUT_SCENARIO", "PS2X_PAD_FORCE_KEYBOARD", "PS2X_ONLINE_NAV",
                            "PS2X_ONLINE_INPUT", "PS2X_ONLINE_INPUT_FILE", "PS2X_ONLINE_INPUT_P2",
                            "PS2X_ONLINE_CHARSELECT_SYNC", "PS2X_ONLINE_CHARSELECT_PORT", "PS2X_ONLINE_CHARSELECT_PEER",
                            "PS2X_ONLINE_SESSION_AT", "PS2X_ONLINE_INPUT_LOG", "PS2X_GGPO_MODE")) {
        Remove-Item Env:$guardVar -ErrorAction SilentlyContinue
    }
}

if ($ExePath) {
    $exePath = $ExePath
}
else {
    $exePath = Join-Path $BuildDir "ps2xRuntime/ps2EntryRunner.exe"
}
$elfPath = "scratch/extracted/SLPM_666.60"
$optIns = @()
if ($Diag) { $optIns += "Diag" }
if ($ReadbackDiag) { $optIns += "ReadbackDiag" }
if ($R010Diag) { $optIns += "R010Diag" }
if ($WatchStackDiag) { $optIns += "WatchStackDiag" }
if ($SemaDiag) { $optIns += "SemaDiag" }
if ($AggressiveLogs) { $optIns += "AggressiveLogs" }
if ($DiagStop) { $optIns += "DiagStop" }
if ($MinimalPresent) { $optIns += "MinimalPresent" }
if ($JumpinDiscover) { $optIns += "JumpinDiscover" }
if ($MainPriorityDiag) { $optIns += "MainPriorityDiag" }
if ($MainSemaDiag) { $optIns += "MainSemaDiag" }
if ($CompletionSemaDiag) { $optIns += "CompletionSemaDiag" }
if ($Interactive) { $optIns += "Interactive" }
$header = "unified_line_run: line={0} run={1} dump={2} target_vblank={3} cache={4} log={5} optins=[{6}] exe={7}" -f `
    $Line, $RunName, $DumpDir, $(if ($Interactive) { "(none)" } else { $TargetVblank }), $CacheDir, `
    $(if ($LogFile) { $LogFile } else { "(stdout)" }), ($optIns -join ","), $exePath

if ($DryRun) {
    Write-Output $header
    Write-Output "dry-run: run not executed"
    exit 0
}

# Exe existence check (actual runs only; DryRun stays exe-free). -ExePath points at non-standard
# layouts (e.g. the Release LTCG tree's ps2xRuntime/Release/), so fail loudly with the resolved
# path instead of a bare "& exe" CommandNotFoundException.
if (-not (Test-Path -LiteralPath $exePath)) {
    Write-Output "error: runner exe not found: $exePath"
    exit 1
}

# Create run output dirs here (not on DryRun): run dir (dump / log parent) and the
# derived per-run GS cache dir.
if ($RunName) {
    New-Item -ItemType Directory -Path $runDir -Force | Out-Null
    if ($cacheDerived) { New-Item -ItemType Directory -Path $CacheDir -Force | Out-Null }
}

if ($LogFile) {
    # Redirect this script's stdout and the runner's stdout/stderr to the file (overwrite:
    # fresh log per run) so parallel runs never mix. Console gets a pointer line.
    Set-Content -Path $LogFile -Value $header -Encoding utf8
    & $exePath $elfPath >> $LogFile 2>&1
    $code = $LASTEXITCODE
    Write-Output "log -> $LogFile"
}
else {
    Write-Output $header
    & $exePath $elfPath
    $code = $LASTEXITCODE
}
exit $code