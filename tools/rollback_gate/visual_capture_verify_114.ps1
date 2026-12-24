# tools/rollback_gate/visual_capture_verify_114.ps1 - visual capture run
# (human/judgment image verification, not hash-only). 2-seat GGPO loopback
# from the VS 2P asset (StateLoadAt 4400, target 8500), PNG captures at
# spread vblank ticks via PS2X_ONLINE_CAPTURE_FRAMES. Seat 2 starts ~2s
# after seat 1 so seat 1 predicts and rolls back (rollback evidence in
# [ggpo:rollback] lines). -LoadDeltaPages selects the ON arm; without it
# the default-OFF configuration is captured.
param([int]$TargetFrames = 8500, [string]$VendorPrefix = "", [switch]$LoadDeltaPages)
$ErrorActionPreference = "Stop"
$root = "C:\Build\HokutoConvert"
Set-Location -LiteralPath $root
$tag = if ($LoadDeltaPages) { "on" } else { "off" }
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe"
$asset = Join-Path $root "scratch\runs\vs2p\asset_4400_vs2p_p2.bin"
$mash1 = Join-Path $root "tools\rollback_gate\vs2p_mash_p1.txt"
$mash2 = Join-Path $root "tools\rollback_gate\vs2p_mash_p2.txt"
$launcher = Join-Path $root "tools\run\online_seat_launch.ps1"
foreach ($req in @(@('exe', $exe), @('asset', $asset), @('mash1', $mash1), @('mash2', $mash2), @('launcher', $launcher))) {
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
$captureFrames = "4405,4450,4500,4600,4700,4800,5000,5500,6000,7000,8000,8499"
$common = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $launcher,
            '-TargetFrames', "$TargetFrames", '-ObsChecksum',
            '-StateLoadAt', '4400', '-StateLoadPath', $asset,
            '-ExePath', $exe, '-TimeoutMs', '600000', '-ConnectTimeoutMs', '600000',
            '-CaptureFrames', $captureFrames)
$aa1 = $common + @('-Seat', '1', '-InputScriptFile', $mash1, '-LogPrefix', "visual_capture_${tag}_seat1", '-CaptureDir', "scratch\visual_capture_${tag}\seat1")
$aa2 = $common + @('-Seat', '2', '-InputScriptFile', $mash2, '-LogPrefix', "visual_capture_${tag}_seat2", '-CaptureDir', "scratch\visual_capture_${tag}\seat2")
$p1 = Start-Process -FilePath "powershell" -ArgumentList $aa1 -PassThru -NoNewWindow
Start-Sleep -Seconds 2
$p2 = Start-Process -FilePath "powershell" -ArgumentList $aa2 -PassThru -NoNewWindow
$p1.WaitForExit(); $p2.WaitForExit()
$outDir = Join-Path $root "scratch\visual_capture_${tag}"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$allLines = @()
foreach ($seat in 1, 2) {
    $errLog = Join-Path $root "scratch\visual_capture_${tag}_seat${seat}_err.log"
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
