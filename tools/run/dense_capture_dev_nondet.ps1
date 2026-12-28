# Dense capture with the dev exe WITHOUT PS2X_SCHED_DETERMINISTIC (wall-clock
# pacing enabled). Same scenario as dense_capture_dev_diag.ps1 otherwise.
$ErrorActionPreference = "Stop"
$root = "S:\Documents\Kilo_Commons\HokutoConvert"
Set-Location -LiteralPath $root
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe"
$outDir = Join-Path $root "scratch\dense_capture_dev_nondet"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
Remove-Item -Path "env:PS2X_SCHED_DETERMINISTIC" -ErrorAction SilentlyContinue
$env:PS2X_LOCAL_PLAY = "1"
$env:PS2X_LOCAL_TARGET_FRAMES = "5000"
$env:PS2X_ONLINE_INPUT_FILE = Join-Path $root "docs\ai\tmp\vs2p_mash_p1.txt"
$env:PS2X_ONLINE_INPUT_LOG = "1"
$env:PS2X_ONLINE_CAPTURE_FRAMES = "500,750,1000,1250,1500,1750,2000,2250,2500,2750,3000,3250,3500,3750,4000,4250,4500,4750,5000"
$env:PS2X_ONLINE_CAPTURE_DIR = Join-Path $outDir "seat1"
$env:PS2X_PCSX2GS_DLL = Join-Path $root "scratch\build\pcsx2gs\Release\pcsx2gs.dll"
$env:PS2X_PCSX2GS_RESOURCES = Join-Path $root "scratch\vendor_unified\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources"
& $exe "scratch\extracted\SLPM_666.60"
exit $LASTEXITCODE
