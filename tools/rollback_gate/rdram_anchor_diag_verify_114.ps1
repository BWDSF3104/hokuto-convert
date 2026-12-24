# tools/rollback_gate/rdram_anchor_diag_verify_114.ps1 - PS2X_RDRAM_ANCHOR_DIAG
# (anchor lifetime / stale-load measurement; diagnostic only, default OFF).
# Same 2-seat recipe as pagediff_dirty_verify_114.ps1 (StateLoadAt 4400,
# target 8500). Collects [rdram-anchor-diag] and [page-diff-dirty] lines.
param([int]$TargetFrames = 8500)
$ErrorActionPreference = "Stop"
$root = "C:\Build\HokutoConvert"
Set-Location -LiteralPath $root
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe"
$asset = Join-Path $root "scratch\runs\vs2p\asset_4400_vs2p_p2.bin"
$mash1 = Join-Path $root "tools\rollback_gate\vs2p_mash_p1.txt"
$mash2 = Join-Path $root "tools\rollback_gate\vs2p_mash_p2.txt"
$launcher = Join-Path $root "tools\run\online_seat_launch.ps1"
foreach ($req in @(@('exe', $exe), @('asset', $asset), @('mash1', $mash1), @('mash2', $mash2), @('launcher', $launcher))) {
    if (-not (Test-Path -LiteralPath $req[1])) { throw "missing $($req[0]): $($req[1])" }
}
$m = Get-Content -Raw -LiteralPath (Join-Path (Split-Path $exe) "ps2EntryRunner.manifest.json") | ConvertFrom-Json
if (-not $m.vendor.head.StartsWith("96d3d2e")) { throw "manifest vendor head mismatch: $($m.vendor.head)" }
if ($m.generated.aggregate_sha256 -ne "11a334f2a4a490ace456eceb07785c3ae66914309bf2e786250146fd0061db55") {
    throw "manifest generated hash mismatch: $($m.generated.aggregate_sha256)"
}
if ($m.flagcheck -and -not $m.flagcheck.pass) { throw "flagcheck FAIL in sidecar manifest" }
Write-Output "manifest OK vendor=$($m.vendor.head) generated=$($m.generated.aggregate_sha256)"

# Pin the default configuration under test (ggpo_session.cpp: ggpoBaseInterval
# default 60, baseDeltaEnabled default ON -> anchor interval min(60*2,32)=32).
# Recorded in the summary so a diag run can never be misread as an N=10 run.
$env:PS2X_GGPO_BASE_INTERVAL = "60"
$env:PS2X_BASE_DELTA = "1"
$env:PS2X_ONLINE_INPUT_LOG = "1"
$env:PS2X_RDRAM_ANCHOR_DIAG = "1"
$env:PS2X_PAGE_DIFF_DIRTY_PROBE = "1"
$env:PS2X_STEP_TIMING_WINDOW = "0-100000"
$common = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $launcher,
            '-TargetFrames', "$TargetFrames", '-ObsChecksum',
            '-StateLoadAt', '4400', '-StateLoadPath', $asset,
            '-ExePath', $exe, '-TimeoutMs', '600000', '-ConnectTimeoutMs', '600000')
$aa1 = $common + @('-Seat', '1', '-InputScriptFile', $mash1, '-LogPrefix', "rdram_anchor_diag_verify_seat1")
$aa2 = $common + @('-Seat', '2', '-InputScriptFile', $mash2, '-LogPrefix', "rdram_anchor_diag_verify_seat2")
$p1 = Start-Process -FilePath "powershell" -ArgumentList $aa1 -PassThru -NoNewWindow
$p2 = Start-Process -FilePath "powershell" -ArgumentList $aa2 -PassThru -NoNewWindow
$p1.WaitForExit(); $p2.WaitForExit()
$outDir = Join-Path $root "scratch\rdram_anchor_diag_verify"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$allLines = @()
foreach ($seat in 1, 2) {
    $errLog = Join-Path $root "scratch\rdram_anchor_diag_verify_seat${seat}_err.log"
    if (-not (Test-Path -LiteralPath $errLog)) { throw "seat ${seat}: err log missing" }
    $text = Get-Content -Raw -LiteralPath $errLog
    if ($text -notmatch "\[online\] loop end frames=$TargetFrames ") { throw "seat ${seat}: loop end frames=$TargetFrames missing" }
    $allLines += "===== seat ${seat} ====="
    $allLines += "effective env: PS2X_GGPO_BASE_INTERVAL=$($env:PS2X_GGPO_BASE_INTERVAL) PS2X_BASE_DELTA=$($env:PS2X_BASE_DELTA) (anchor_interval expected 32)"
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[ggpo:cfg\] ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[ggpo:timing\] (step|save|load|step_window|step_window_resim) ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[rdram-anchor-diag\] ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[page-diff-dirty\] ' | ForEach-Object { $_.Line }
    $allLines += ""
    Write-Output "seat ${seat}: loop end + timing markers OK"
}
$summary = Join-Path $outDir "summary.txt"
Set-Content -LiteralPath $summary -Value $allLines -Encoding UTF8
Write-Output "summary written: $summary"
