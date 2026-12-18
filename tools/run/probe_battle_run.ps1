<#
.SYNOPSIS
    Perf-probe battle-run wrapper (runbook docs/ai/reference/semantic-evidence-probe-runbook.md section 2).
    Sets the probe instrumentation env gates and the battle-window state load, then
    delegates to online_battle_start.ps1 (loopback 2-seat, bounded wait, exit-code +
    log-evidence verdict).
.DESCRIPTION
    -ProbeMode on:  sets PS2X_STEP_DEEP/FRAME_PROF/PERF_PROBE/SAVE_PROFILE=1
                    (P2+P1+P3 instrumentation active).
    -ProbeMode off: leaves the probe env unset (instrumentation inert baseline).
    The ON/OFF pair is identical except the probe env vars, which the nonimpedance
    overhead (<=3% of step) and state-hash determinism gates require (runbook 2.0/2.5).
    Battle-window state load (asset 4400 vs2p) and target frames are set for both modes.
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
    Frame at which the state snapshot is loaded (default 4400).
.PARAMETER StateLoadPath
    State snapshot asset path (default asset_4400_vs2p_p2.bin).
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
    [uint64]$StateLoadAt = 4400,
    [string]$StateLoadPath = "scratch/runs/vs2p/asset_4400_vs2p_p2.bin"
)
$ErrorActionPreference = "Stop"
$root = "S:\Documents\Kilo_Commons\HokutoConvert"
Set-Location $root

# Battle-window state load (asset 4400 vs2p; runbook section 2.0). Identical in ON/OFF.
$env:PS2X_STATE_LOAD_AT = "$StateLoadAt"
$env:PS2X_STATE_LOAD_PATH = $StateLoadPath

# Probe instrumentation env gates (runbook section 2). on = active; off = inert baseline.
#   PS2X_STEP_DEEP    -> [step-deep] one-shot dump (P2 battle snapshot + P1 perf_phase)
#   PS2X_FRAME_PROF   -> frame_prof accumulators (P2 transfer+GS battle delta)
#   PS2X_PERF_PROBE   -> scheduler dispatch/idle 1/61 sampling (P1)
#   PS2X_SAVE_PROFILE -> [step-prof] breakdown (P3 iopFlush ns)
if ($ProbeMode -eq "on") {
    $env:PS2X_STEP_DEEP = "1"
    $env:PS2X_FRAME_PROF = "1"
    $env:PS2X_PERF_PROBE = "1"
    $env:PS2X_SAVE_PROFILE = "1"
}

Write-Output "probe-battle-run: mode=$ProbeMode target=$TargetFrames timeout=${TimeoutMs}ms portBase=$PortBase"
Write-Output "probe-battle-run: exe=$ExePath"
Write-Output "probe-battle-run: state-load-at=$StateLoadAt state-load-path=$StateLoadPath"
if ($ProbeMode -eq "on") {
    Write-Output "probe-battle-run: probe-env=ON (STEP_DEEP+FRAME_PROF+PERF_PROBE+SAVE_PROFILE)"
} else {
    Write-Output "probe-battle-run: probe-env=OFF (inert baseline)"
}

# Delegate to the orchestrator via in-process call: its output flows into this log and
# its exit code is captured in $LASTEXITCODE (pattern verified), then propagate it.
$orchArgs = @{
    TargetFrames  = $TargetFrames
    TimeoutMs     = $TimeoutMs
    PortBase      = $PortBase
    LogPrefixBase = "probe_$ProbeMode"
    ExePath       = $ExePath
}
& (Join-Path $root "tools/run/online_battle_start.ps1") @orchArgs
$code = $LASTEXITCODE
Write-Output "probe-battle-run: mode=$ProbeMode orchestrator-exit=$code"
exit $code