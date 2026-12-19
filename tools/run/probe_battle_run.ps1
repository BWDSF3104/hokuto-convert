<#
.SYNOPSIS
    Perf-probe battle-run wrapper (runbook docs/ai/reference/semantic-evidence-probe-runbook.md section 2).
    Sets the probe instrumentation env gates and the battle-window state load, then
    delegates to online_battle_start.ps1 (loopback 2-seat, bounded wait, exit-code +
    log-evidence verdict).
.DESCRIPTION
    -ProbeMode on:  sets PS2X_STEP_DEEP/FRAME_PROF/PERF_PROBE/SAVE_PROFILE/PERF_PC_TIME=1
                    (P2+P1+P3 + per-PC dispatch-time instrumentation active).
    -ProbeMode off: leaves the probe env unset (instrumentation inert baseline).
    Both modes set PS2X_ONLINE_OBS_CHECKSUM=1 (per-frame [ggpo:state-checksum]
    determinism fingerprint) so the instrumentation nonimpedance is verified by an
    ON/OFF hash-sequence match (decision 2026-12-18-probe-verdict item 3).
    The ON/OFF pair is identical except the probe env vars, which the nonimpedance
    overhead (<=3% of step) and state-hash determinism gates require (runbook 2.0/2.5).
    Battle-window state load (charselect VS 2P asset, default StateLoadAt=800 = the
    earliest frame passing the 4-point criteria (no freeze / sustained audio / round
    start / battle UI, image-verified) in the 2026-12-20 8-point sweep; 4200 was the
    pre-2026-12-20 default, loads below 800 fail audio/UI; vm2 frame-1 freeze
    evidence 2026-12-19) and target frames are set for both modes. Mode is determined by the
    state-load asset (user correction 2026-12-19): the charselect VS 2P asset is the VS 2P
    provenance evidence (captured with menu VS 2P highlight + PLAYER SELECT); the post-load
    capture (frame 4300) must show PLAYER SELECT.
    PS2X_ONLINE_CHARSELECT_SYNC=1 is the character-select sync mechanism for 2P play
    (frame-tagged TCP 25502 loopback), NOT mode evidence; PS2X_ONLINE_SCENE_TRACE=1 is
    supplementary scene-enum evidence. The report must state the mode with capture evidence.
    Judgment-exe non-overwrite: default exe is the ltcg_probe build (separate output
    dir, D1(b)); the canonical release_ltcg and _114 trees are never touched.
.PARAMETER ProbeMode
    on | off (default on).
.PARAMETER TargetFrames
    GGPO online target frames (default 22000; battle window, runbook section 2.0).
.PARAMETER TimeoutMs
    Per-seat launch_runner bounded wait in ms (default 900000; must exceed the
    expected run of ~270s with margin; a hung run is killed at this cap).
.PARAMETER PortBase
    Loopback port pair base (default 25500 -> seats use 25500/25501).
.PARAMETER ExePath
    Runner exe (default ltcg_probe build; passes the release-exe gate via sidecar manifest).
.PARAMETER StateLoadAt
    Frame at which the state snapshot is loaded (default 800, user decision
    2026-12-20). History: 4200 default 2026-12-19 (vm2 evidence: CD file registry
    g_cdFilesByKey is built guest-driven (registerCdFile, CD.cpp:739) and is NOT part
    of GameState capture/restore, so pre-registration loads freeze on sceCdRead).
    The 2026-12-20 8-point sweep (judge exe, CD-registry sidecar restore ON) found
    800 the earliest passing the 4-point criteria (800: audio 10/10 + battle UI
    image-verified; 400 and below: silent + standby/title; MC-completion frame 200:
    intro only). Override with -StateLoadAt N or PS2X_STATE_LOAD_AT=N; rollback to
    the old default is -StateLoadAt 4200.
.PARAMETER StateLoadPath
    State snapshot asset path (default asset_charselect_vs2p_p2.bin = charselect VS 2P).
.PARAMETER DevExe
    Explicit development escape for the seat release-exe gate (dev-tree exes only).
.LINK
    docs/ai/reference/semantic-evidence-probe-runbook.md
    tools/run/online_battle_start.ps1
#>
[CmdletBinding()]
param(
    [ValidateSet("on", "off")]
    [string]$ProbeMode = "on",
    [int]$TargetFrames = 22000,
    [int]$TimeoutMs = 900000,
    [int]$PortBase = 25500,
    [string]$ExePath = "scratch/build/ltcg_probe/ps2xRuntime/Release/ps2EntryRunner.exe",
    [uint64]$StateLoadAt = 800,
    [string]$StateLoadPath = "scratch/runs/vs2p/asset_vs2p_charselect_p2.bin",
    [switch]$DevExe,
    # Per-seat menu navigation input (forwarded to online_battle_start -P1Input/-P2Input).
    # Default P1 script moves the menu highlight ARCADE -> VS 2P with two SHORT taps
    # (15-frame holds = 1 move each). Corrected 2026-12-19 (capture-verified): default
    # highlight is ARCADE and a 75-frame hold auto-repeats (~2 moves), so the old
    # DOWN x2 hold script landed on SURVIVAL; short taps keep the selection exact.
    # Only relevant for natural-boot runs; state-load runs take their mode from the asset
    # and start in charselect, where DOWN taps would move the character cursor instead of
    # the menu (corrected 2026-12-19: default "" = seat-default START nav chain confirms).
    [string]$P1Input = "",
    [string]$P2Input = "",
    # Seat log prefix base (forwarded to online_battle_start -LogPrefixBase). Empty =
    # legacy "probe_$ProbeMode". Callers that run several arms through one prefix
    # (f-1 OFF/ON, candb A/B) MUST pass a slug-unique base: the legacy prefix made a
    # later arm overwrite an earlier arm's seat logs (2026-12-19: f1 on3 overwrote
    # f1 off3). Orchestrator appends "_seat<n>".
    [string]$LogPrefixBase = "",
    [switch]$NoNav,            # omit PS2X_ONLINE_NAV (START presses) entirely
    [string]$NavValue = ""     # override PS2X_ONLINE_NAV schedule
)
$ErrorActionPreference = "Stop"
$root = "S:\Documents\Kilo_Commons\HokutoConvert"
Set-Location $root

# Battle-window state load (asset 4400 vs2p; runbook section 2.0). Identical in ON/OFF.
$env:PS2X_STATE_LOAD_AT = "$StateLoadAt"
$env:PS2X_STATE_LOAD_PATH = $StateLoadPath

# Determinism fingerprint (task 2026-12-18-dispatch-optimization-investigation;
# decision 2026-12-18-probe-verdict-dispatch-mainline item 3). PS2X_ONLINE_OBS_CHECKSUM=1
# enables only the per-frame [ggpo:state-checksum] rdram-hash log (KI-46 buffered;
# reuses the save-state hash, so cheap). Set in BOTH modes so the per-PC
# instrumentation nonimpedance is verified by an ON/OFF hash-sequence match.
$env:PS2X_ONLINE_OBS_CHECKSUM = "1"

# VS 2P mode (user corrections 2026-12-18/2026-12-19): measurement/verification must
# run in VS 2P mode, not arcade. Mode is determined by the state-load asset (charselect
# VS 2P asset = VS 2P provenance) and the menu selection; PS2X_ONLINE_CHARSELECT_SYNC=1
# is the character-select sync mechanism for 2P play (frame-tagged, TCP 25502 loopback;
# task 2026-12-16-vs2p-charselect-start-verification), NOT mode evidence. Set in BOTH
# modes (run config, not instrumentation) so the ON/OFF pair stays comparable.
# PS2X_ONLINE_SCENE_TRACE=1 logs the scene enum (0x30bfc1: 0=title/menu/charselect,
# 1=VS intro, 2=battle) on change = supplementary evidence. Capture evidence
# (PLAYER SELECT / menu highlight) is required in the report (user 2026-12-19).
$env:PS2X_ONLINE_CHARSELECT_SYNC = "1"
$env:PS2X_ONLINE_SCENE_TRACE = "1"

# Probe instrumentation env gates (runbook section 2). on = active; off = inert baseline.
#   PS2X_STEP_DEEP    -> [step-deep] one-shot dump (P2 battle snapshot + P1 perf_phase)
#   PS2X_FRAME_PROF   -> frame_prof accumulators (P2 transfer+GS battle delta)
#   PS2X_PERF_PROBE   -> scheduler dispatch/idle 1/61 sampling (P1)
#   PS2X_SAVE_PROFILE -> [step-prof] breakdown (P3 iopFlush ns)
#   PS2X_PERF_PC_TIME -> per-PC dispatch time probe ([step-deep] pc_time dump;
#                        task 2026-12-18-dispatch-optimization-investigation)
if ($ProbeMode -eq "on") {
    $env:PS2X_STEP_DEEP = "1"
    $env:PS2X_FRAME_PROF = "1"
    $env:PS2X_PERF_PROBE = "1"
    $env:PS2X_SAVE_PROFILE = "1"
    $env:PS2X_PERF_PC_TIME = "1"
}

Write-Output "probe-battle-run: mode=$ProbeMode target=$TargetFrames timeout=${TimeoutMs}ms portBase=$PortBase"
Write-Output "probe-battle-run: exe=$ExePath"
Write-Output "probe-battle-run: state-load-at=$StateLoadAt state-load-path=$StateLoadPath"
Write-Output "probe-battle-run: obs-checksum=ON (determinism fingerprint, both modes)"
Write-Output "probe-battle-run: mode=VS2P (charselect-sync=ON + scene-trace; user correction 2026-12-18)"
if ($ProbeMode -eq "on") {
    Write-Output "probe-battle-run: probe-env=ON (STEP_DEEP+FRAME_PROF+PERF_PROBE+SAVE_PROFILE+PERF_PC_TIME)"
} else {
    Write-Output "probe-battle-run: probe-env=OFF (inert baseline + obs-checksum)"
}

# Delegate to the orchestrator via in-process call: its output flows into this log and
# its exit code is captured in $LASTEXITCODE (pattern verified), then propagate it.
$orchArgs = @{
    TargetFrames  = $TargetFrames
    TimeoutMs     = $TimeoutMs
    PortBase      = $PortBase
    LogPrefixBase = $(if ($LogPrefixBase) { $LogPrefixBase } else { "probe_$ProbeMode" })
    ExePath       = $ExePath
}
if ($DevExe) { $orchArgs["DevExe"] = $true }
if ($NoNav) { $orchArgs["NoNav"] = $true }
if ($NavValue) { $orchArgs["NavValue"] = $NavValue }
if ($P1Input) { $orchArgs["P1Input"] = $P1Input }
if ($P2Input) { $orchArgs["P2Input"] = $P2Input }
& (Join-Path $root "tools/run/online_battle_start.ps1") @orchArgs
$code = $LASTEXITCODE
Write-Output "probe-battle-run: mode=$ProbeMode orchestrator-exit=$code"
exit $code