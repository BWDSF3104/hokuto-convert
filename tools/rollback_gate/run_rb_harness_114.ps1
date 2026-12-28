# tools/rollback_gate/run_rb_harness_114.ps1 - rollback harness on .114
# with the current judge exe (correctness + burst percentiles; exit code
# is the gate: 0 = all depths PASS). GS paths mirror online_seat_launch.
param([int]$Frames = 1200, [string]$Depths = "1,2,4,8", [int]$Delta = 1,
      [int]$Every = 32, [string]$Tag = "judge", [switch]$IopDelta, [switch]$SchedDelta, [switch]$PerfPcTime, [switch]$BaseSkip, [switch]$FinalRemainder, [switch]$IopFinal, [switch]$BaseDiff, [int]$DeepBack = 0, [switch]$Diag,
      # Exe to run (default: shared release build). Job-isolated builds land
      # in C:\Build\jobs\<slug>\build\...; pass -ExePath so the run uses the
      # just-built exe instead of a stale shared one (2026-12-28 diag miss).
      [string]$ExePath = "")
$ErrorActionPreference = "Stop"
$root = "C:\Build\HokutoConvert"
Set-Location -LiteralPath $root
if ($BaseDiff) { $env:PS2X_RB_HARNESS_BASEDIFF = "1"; $env:PS2X_LOAD_DELTA_PAGES = "1" }
if ($Diag) { $env:PS2X_RB_HARNESS_DIAG = "1" }
if ($DeepBack -gt 0) { $env:PS2X_RB_HARNESS_DEEP_BACK = "$DeepBack" }
if ($BaseSkip) { $env:PS2X_LOAD_BASE_SKIP = "1" }
if ($FinalRemainder) { $env:PS2X_LOAD_CHAIN_FINAL_REMAINDER = "1" }
if ($IopFinal) { $env:PS2X_LOAD_CHAIN_IOP_FINAL = "1" }
if ($IopDelta) { $env:PS2X_IOP_DELTA = "1" }
if ($SchedDelta) { $env:PS2X_SCHED_DELTA = "1" }
if ($PerfPcTime) { $env:PS2X_PERF_PC_TIME = "1"; $env:PS2X_PERF_PC_TIME_EXCL = "1" }
$env:PS2X_RB_HARNESS = "1"
$env:PS2X_SCHED_DETERMINISTIC = "1"
$env:PS2X_RB_HARNESS_FRAMES = "$Frames"
$env:PS2X_RB_HARNESS_DEPTHS = $Depths
$env:PS2X_RB_HARNESS_EVERY = "$Every"
$env:PS2X_RB_HARNESS_DELTA = "$Delta"
$env:PS2X_RB_HARNESS_ASSET = (Join-Path $root "scratch\runs\vs2p\asset_4400_vs2p_p2.bin")
$env:PS2X_RB_HARNESS_OUT = (Join-Path $root "scratch\rb_harness_${Tag}_delta${Delta}.json")
$env:PS2X_PCSX2GS_DLL = (Join-Path $root "scratch\build\pcsx2gs\Release\pcsx2gs.dll")
$env:PS2X_PCSX2GS_RESOURCES = (Join-Path $root "scratch\vendor_unified\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources")
$exeToRun = if ($ExePath) { $ExePath } else { Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe" }
& $exeToRun "scratch\extracted\SLPM_666.60"
exit $LASTEXITCODE
