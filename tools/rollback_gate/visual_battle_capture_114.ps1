# tools/rollback_gate/visual_battle_capture_114.ps1 - battle visual capture
# (human image verification, not hash-only). 2-seat GGPO loopback from the
# charselect VS 2P asset (StateLoadAt 800, the image-verified battle-window
# entry in probe_battle_run.ps1), PNG captures at spread vblank ticks.
# Seat 2 starts ~2s after seat 1 so seat 1 predicts and rolls back.
# -LoadDeltaPages selects the ON arm; without it the default-OFF config
# is captured. Requires the charselect asset + .cdreg sidecar on .114
# (scratch\runs\vs2p\asset_vs2p_charselect_p2_judge2.bin).
param([int]$TargetFrames = 22000, [string]$VendorPrefix = "", [switch]$LoadDeltaPages, [switch]$NoFinalRemainder)
$ErrorActionPreference = "Stop"
$root = "C:\Build\HokutoConvert"
Set-Location -LiteralPath $root
$tag = if ($NoFinalRemainder) { "nofinal" } elseif ($LoadDeltaPages) { "on" } else { "off" }
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe"
$asset = Join-Path $root "scratch\runs\vs2p\asset_vs2p_charselect_p2_judge2.bin"
$launcher = Join-Path $root "tools\run\online_seat_launch.ps1"
foreach ($req in @(@('exe', $exe), @('asset', $asset), @('asset.cdreg', $asset + ".cdreg"), @('launcher', $launcher))) {
    if (-not (Test-Path -LiteralPath $req[1])) { throw "missing $($req[0]): $($req[1])" }
}
$m = Get-Content -Raw -LiteralPath (Join-Path (Split-Path $exe) "ps2EntryRunner.manifest.json") | ConvertFrom-Json
if ($VendorPrefix -ne "" -and -not $m.vendor.head.StartsWith($VendorPrefix)) { throw "manifest vendor head mismatch: $($m.vendor.head)" }
if ($m.generated.aggregate_sha256 -ne "11a334f2a4a490ace456eceb07785c3ae66914309bf2e786250146fd0061db55") {
    throw "manifest generated hash mismatch: $($m.generated.aggregate_sha256)"
}
if ($m.flagcheck -and -not $m.flagcheck.pass) { throw "flagcheck FAIL in sidecar manifest" }
Write-Output "manifest OK vendor=$($m.vendor.head) generated=$($m.generated.aggregate_sha256) loadDeltaPages=$($LoadDeltaPages.IsPresent)"

$env:PS2X_ONLINE_INPUT_LOG = "1"
if ($LoadDeltaPages) { $env:PS2X_LOAD_DELTA_PAGES = "1" }
# Screen-confirmation gate: rollback pre/load/post captures (depth >= 4),
# per-seat directories (set before each seat launch).
$env:PS2X_ROLLBACK_CAPTURE = "1"
$env:PS2X_ROLLBACK_CAPTURE_MIN_DEPTH = "4"
$env:PS2X_ROLLBACK_CAPTURE_DIR = "scratch\visual_battle_${tag}\seat1"
if ($NoFinalRemainder) {
    $env:PS2X_LOAD_CHAIN_FINAL_REMAINDER = "0"
    $env:PS2X_LOAD_CHAIN_IOP_FINAL = "0"
}
# Dense ticks: sparse lists missed ticks 900-4000 in the first run
# (vsyncTick does not advance exactly 1/step around the state load).
$captureFrames = ((1000..22000 | Where-Object { $_ % 250 -eq 0 }) -join ",")
$common = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $launcher,
            '-TargetFrames', "$TargetFrames", '-ObsChecksum',
            '-StateLoadAt', '800', '-StateLoadPath', $asset,
            '-ExePath', $exe, '-TimeoutMs', '900000', '-ConnectTimeoutMs', '600000',
            '-CaptureFrames', $captureFrames)
$aa1 = $common + @('-Seat', '1', '-LogPrefix', "visual_battle_${tag}_seat1", '-CaptureDir', "scratch\visual_battle_${tag}\seat1")
$aa2 = $common + @('-Seat', '2', '-LogPrefix', "visual_battle_${tag}_seat2", '-CaptureDir', "scratch\visual_battle_${tag}\seat2")
$p1 = Start-Process -FilePath "powershell" -ArgumentList $aa1 -PassThru -NoNewWindow
Start-Sleep -Seconds 2
$env:PS2X_ROLLBACK_CAPTURE_DIR = "scratch\visual_battle_${tag}\seat2"
$p2 = Start-Process -FilePath "powershell" -ArgumentList $aa2 -PassThru -NoNewWindow
$p1.WaitForExit(); $p2.WaitForExit()
$outDir = Join-Path $root "scratch\visual_battle_${tag}"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$allLines = @()
foreach ($seat in 1, 2) {
    $errLog = Join-Path $root "scratch\visual_battle_${tag}_seat${seat}_err.log"
    if (-not (Test-Path -LiteralPath $errLog)) { throw "seat ${seat}: err log missing" }
    $text = Get-Content -Raw -LiteralPath $errLog
    if ($text -notmatch "\[online\] loop end frames=$TargetFrames ") { throw "seat ${seat}: loop end frames=$TargetFrames missing" }
    $allLines += "===== seat ${seat} ====="
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[ggpo:rollback\] ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[r013:capture\] ' | ForEach-Object { $_.Line }
    $allLines += ""
    Write-Output "seat ${seat}: loop end + capture markers OK"
}
$summary = Join-Path $outDir "summary.txt"
Set-Content -LiteralPath $summary -Value $allLines -Encoding UTF8
Write-Output "summary written: $summary"
