# tools/rollback_gate/load_decomp_verify_off_114.ps1 - OFF arm of load_decomp_verify_114.ps1:
# all probe env vars unset (PS2X_LOAD_DECOMP / PS2X_GS_DIRTY_PROBE /
# PS2X_LOAD_BASE_SKIP). Same 2-seat recipe (StateLoadAt 4400, target 8500) so
# [ggpo:timing] load avg and determinism are directly comparable to the ON arm.
# Expected: no [load-decomp] / [gs-dirty] lines. See docs/ai/reference/load-decomp-probe.md.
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
if (-not $m.vendor.head.StartsWith("c8bfb94")) { throw "manifest vendor head mismatch: $($m.vendor.head)" }
if ($m.generated.aggregate_sha256 -ne "11a334f2a4a490ace456eceb07785c3ae66914309bf2e786250146fd0061db55") {
    throw "manifest generated hash mismatch: $($m.generated.aggregate_sha256)"
}
if ($m.flagcheck -and -not $m.flagcheck.pass) { throw "flagcheck FAIL in sidecar manifest" }
Write-Output "manifest OK vendor=$($m.vendor.head) generated=$($m.generated.aggregate_sha256)"

$env:PS2X_ONLINE_INPUT_LOG = "1"
Remove-Item Env:PS2X_LOAD_DECOMP -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_GS_DIRTY_PROBE -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_LOAD_BASE_SKIP -ErrorAction SilentlyContinue
$common = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $launcher,
            '-TargetFrames', "$TargetFrames", '-ObsChecksum',
            '-StateLoadAt', '4400', '-StateLoadPath', $asset,
            '-ExePath', $exe, '-TimeoutMs', '600000', '-ConnectTimeoutMs', '600000')
$aa1 = $common + @('-Seat', '1', '-InputScriptFile', $mash1, '-LogPrefix', "load_decomp_verify_off_seat1")
$aa2 = $common + @('-Seat', '2', '-InputScriptFile', $mash2, '-LogPrefix', "load_decomp_verify_off_seat2")
$p1 = Start-Process -FilePath "powershell" -ArgumentList $aa1 -PassThru -NoNewWindow
$p2 = Start-Process -FilePath "powershell" -ArgumentList $aa2 -PassThru -NoNewWindow
$p1.WaitForExit(); $p2.WaitForExit()
$outDir = Join-Path $root "scratch\load_decomp_verify_off"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$allLines = @()
foreach ($seat in 1, 2) {
    $errLog = Join-Path $root "scratch\load_decomp_verify_off_seat${seat}_err.log"
    if (-not (Test-Path -LiteralPath $errLog)) { throw "seat ${seat}: err log missing" }
    $text = Get-Content -Raw -LiteralPath $errLog
    if ($text -notmatch "\[online\] loop end frames=$TargetFrames ") { throw "seat ${seat}: loop end frames=$TargetFrames missing" }
    $allLines += "===== seat ${seat} ====="
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[ggpo:timing\] (step|save|load) ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[load-decomp\] ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[gs-dirty\] ' | ForEach-Object { $_.Line }
    $allLines += ""
    Write-Output "seat ${seat}: loop end + timing markers OK"
}
$summary = Join-Path $outDir "summary.txt"
Set-Content -LiteralPath $summary -Value $allLines -Encoding UTF8
Write-Output "summary written: $summary"
