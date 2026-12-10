# ggpo_live_seat1_launcher.ps1 — Canonical launcher for GGPO live online session
# seat 1 (.104 local side), used by the heavy cross-machine 60fps re-measurement.
#
# Thin wrapper around tools/ggpo/ggpo_session_live_seat.ps1 (single-seat live
# harness) that fixes the canonical heavy live-run conditions (user decision
# 2026-12-10) so every seat-1 leg is reproducible and its exit code propagates
# to the caller (e.g., the heavy worker's terminal .status):
#   - heavy exe: scratch\build\PS2Recomp_ggpo_release\ps2xRuntime\ps2EntryRunner.exe
#     (Release+LTO /fp:fast /arch:AVX2 — NOT the ninja dev build)
#   - 200 target frames, frame delay 2, test input Bit 1 / Period 15
#   - connect timeout 180000 ms (absorbs .114 relay start latency)
#   - peer 192.168.2.114:25501 — seat 2 runs on .114 via relay profile
#     ggpo-live-seat2-heavy, submitted separately (background_build_remote.ps1)
#   - GGPO packet logging OFF: logging-on runs correlated with sync-completion
#     crashes (2/2 with logging vs 0/5 without); re-enable only for sync forensics
#   - delta gate OFF (PS2X_GGPO_DELTA unset = pooled full save)
#
# Exit codes (propagated from the harness): 0 = runner completed,
# 1 = runner failed, 2 = overall timeout (connect timeout + 600 s safety net).
#
# Seat logs: scratch\<LogPrefix>_seat1_out.log / <LogPrefix>_seat1_err.log.
# Pass a run-specific -LogPrefix (e.g., ggpo_strata_1) so runs do not overwrite
# each other.
#
# Example (seat-1 leg inside a heavy worker -Command; seat 2 submitted first):
#   pwsh -NoProfile -File tools\ggpo\ggpo_live_seat1_launcher.ps1 -LogPrefix ggpo_strata_1
#
# Windows PowerShell 5.1 compatible; comments in English per the global rule.
[CmdletBinding()]
param(
    [int]$Seat = 1,
    [ValidateRange(1, 65535)]
    [int]$Port = 25500,
    [string]$Peer = "192.168.2.114:25501",
    [ValidateRange(1, 100000)]
    [int]$TargetFrames = 200,
    [ValidateRange(0, 100)]
    [int]$FrameDelay = 2,
    [ValidateRange(0, 31)]
    [int]$Bit = 1,
    [ValidateRange(1, 1000)]
    [int]$Period = 15,
    [ValidateRange(1000, 600000)]
    [int]$ConnectTimeoutMs = 180000,
    [string]$ExeRel = "scratch\build\PS2Recomp_ggpo_release\ps2xRuntime\ps2EntryRunner.exe",
    [string]$ElfRel = "scratch\extracted\SLPM_666.60",
    [string]$LogPrefix = "ggpo_live",
    [switch]$DebugHash,
    [switch]$SeatLog
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location -LiteralPath $root

# Fail fast with an explicit message before invoking the harness (the harness
# re-checks, but this names the heavy exe directly).
$exe = Join-Path $root $ExeRel
$exeDir = Split-Path -Parent $exe
if (-not (Test-Path -LiteralPath $exe)) {
    throw "heavy exe not found: $exe (build it first or pass -ExeRel)"
}
if (-not (Test-Path -LiteralPath (Join-Path $exeDir "GGPO.dll"))) {
    throw "GGPO.dll not found next to exe: $exeDir"
}

"ggpo-live-seat1 start seat=$Seat port=$Port peer=$Peer target=${TargetFrames}f delay=$FrameDelay bit=$Bit period=$Period timeout=${ConnectTimeoutMs}ms prefix=$LogPrefix exe=$ExeRel"
& pwsh -NoProfile -File (Join-Path $PSScriptRoot "ggpo_session_live_seat.ps1") `
    -Seat $Seat `
    -Port $Port `
    -Peer $Peer `
    -TargetFrames $TargetFrames `
    -FrameDelay $FrameDelay `
    -Bit $Bit `
    -Period $Period `
    -ConnectTimeoutMs $ConnectTimeoutMs `
    -ExeRel $ExeRel `
    -ElfRel $ElfRel `
    -LogPrefix $LogPrefix `
    -DebugHash:$DebugHash `
    -SeatLog:$SeatLog
$code = $LASTEXITCODE
"ggpo-live-seat1 exit=$code"
exit $code