# Dense capture with the checkpoint Release exe on .114 (local play,
# no StateLoadAt, target 5000, capture every 250 frames 500..5000).
# Same conditions as the dev-exe render-start capture for a frame-by-frame
# presentation-pattern comparison. Collects capture sizes into summary.txt.
$ErrorActionPreference = "Stop"
$root = "C:\Build\HokutoConvert"
Set-Location -LiteralPath $root
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe"
$outDir = Join-Path $root "scratch\dense_capture_release_114"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$env:PS2X_LOCAL_PLAY = "1"
$env:PS2X_SCHED_DETERMINISTIC = "1"
$env:PS2X_LOCAL_TARGET_FRAMES = "5000"
$env:PS2X_ONLINE_INPUT_FILE = Join-Path $root "docs\ai\tmp\vs2p_mash_p1.txt"
$env:PS2X_ONLINE_INPUT_LOG = "1"
$env:PS2X_ONLINE_CAPTURE_FRAMES = "500,750,1000,1250,1500,1750,2000,2250,2500,2750,3000,3250,3500,3750,4000,4250,4500,4750,5000"
$env:PS2X_ONLINE_CAPTURE_DIR = Join-Path $outDir "seat1"
$env:PS2X_PCSX2GS_DLL = Join-Path $root "scratch\build\pcsx2gs\Release\pcsx2gs.dll"
$env:PS2X_PCSX2GS_RESOURCES = Join-Path $root "scratch\vendor_unified\PS2Recomp\ps2xRuntime\third_party\pcsx2gs_ref\pcsx2-gs\resources"
& $exe "scratch\extracted\SLPM_666.60"
$exit = $LASTEXITCODE
$lines = @("runner exit=$exit")
foreach ($f in (Get-ChildItem -LiteralPath (Join-Path $outDir "seat1") -Filter "capture_*.png" -ErrorAction SilentlyContinue | Sort-Object Name)) {
    $lines += "$($f.Name) size=$($f.Length)"
}
Set-Content -LiteralPath (Join-Path $outDir "summary.txt") -Value $lines -Encoding UTF8
Write-Output "summary written: $(Join-Path $outDir 'summary.txt')"
exit $exit
