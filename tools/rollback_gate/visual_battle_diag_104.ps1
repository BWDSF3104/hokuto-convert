# tools/rollback_gate/visual_battle_diag_104.ps1 - KI-20261224-01 root-cause
# diagnostic on .104: scene trace + step timing + dense captures around the
# f7750 (intro OK) -> f8000 (black) transition. Same recipe as
# visual_battle_capture_104.ps1 (StateLoadAt 800, target 22000).
param([int]$TargetFrames = 22000, [string]$VendorPrefix = "", [switch]$NoIopDelta, [switch]$NoLoadChainFinal, [string]$ExePath = "")
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
Set-Location -LiteralPath $root
$tag = if ($ExePath) { "bisect" } else { "diag" }
$exe = if ($ExePath) { $ExePath } else { Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg\ps2xRuntime\Release\ps2EntryRunner.exe" }
$asset = Join-Path $root "scratch\runs\vs2p\asset_vs2p_charselect_p2_judge2.bin"
$launcher = Join-Path $root "tools\run\online_seat_launch.ps1"
foreach ($req in @(@('exe', $exe), @('asset', $asset), @('asset.cdreg', $asset + ".cdreg"), @('launcher', $launcher))) {
    if (-not (Test-Path -LiteralPath $req[1])) { throw "missing $($req[0]): $($req[1])" }
}
$m = Get-Content -Raw -LiteralPath (Join-Path (Split-Path $exe) "ps2EntryRunner.manifest.json") | ConvertFrom-Json
if ($m.flagcheck -and -not $m.flagcheck.pass) { throw "flagcheck FAIL in sidecar manifest" }
Write-Output "manifest OK vendor=$($m.vendor.head) (exe built from ef3a601; sidecar records current HEAD)"

$env:PS2X_ONLINE_INPUT_LOG = "1"
if ($NoIopDelta) { $env:PS2X_IOP_DELTA = "0" }
if ($NoLoadChainFinal) { $env:PS2X_LOAD_CHAIN_FINAL_REMAINDER = "0"; $env:PS2X_LOAD_CHAIN_IOP_FINAL = "0" }
$env:PS2X_ONLINE_SCENE_TRACE = "1"
$env:PS2X_STEP_TIMING_WINDOW = "0-22000"
# Dense window around the blackout onset plus coarse coverage elsewhere.
$captureFrames = ((1000..22000 | Where-Object { $_ % 500 -eq 0 }) + (7700..8100 | Where-Object { $_ % 50 -eq 0 }) | Sort-Object -Unique) -join ","
$common = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $launcher,
            '-TargetFrames', "$TargetFrames", '-ObsChecksum',
            '-StateLoadAt', '800', '-StateLoadPath', $asset,
            '-ExePath', $exe, '-TimeoutMs', '900000', '-ConnectTimeoutMs', '600000',
            '-CaptureFrames', $captureFrames)
$aa1 = $common + @('-Seat', '1', '-LogPrefix', "visual_battle_104_${tag}_seat1", '-CaptureDir', "scratch\visual_battle_104_${tag}\seat1")
$aa2 = $common + @('-Seat', '2', '-LogPrefix', "visual_battle_104_${tag}_seat2", '-CaptureDir', "scratch\visual_battle_104_${tag}\seat2")
$p1 = Start-Process -FilePath "powershell" -ArgumentList $aa1 -PassThru -NoNewWindow
Start-Sleep -Seconds 2
$p2 = Start-Process -FilePath "powershell" -ArgumentList $aa2 -PassThru -NoNewWindow
$p1.WaitForExit(); $p2.WaitForExit()
$outDir = Join-Path $root "scratch\visual_battle_104_${tag}"
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$allLines = @()
foreach ($seat in 1, 2) {
    $errLog = Join-Path $root "scratch\visual_battle_104_${tag}_seat${seat}_err.log"
    if (-not (Test-Path -LiteralPath $errLog)) { throw "seat ${seat}: err log missing" }
    $text = Get-Content -Raw -LiteralPath $errLog
    if ($text -notmatch "\[online\] loop end frames=$TargetFrames ") { throw "seat ${seat}: loop end frames=$TargetFrames missing" }
    $allLines += "===== seat ${seat} ====="
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[scene-trace\] ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[ggpo:timing\] (step|step_window|step_window_resim) ' | ForEach-Object { $_.Line }
    $allLines += Select-String -LiteralPath $errLog -Pattern '\[r013:capture\] ' | ForEach-Object { $_.Line }
    $allLines += ""
    Write-Output "seat ${seat}: loop end + trace markers OK"
}
$summary = Join-Path $outDir "summary.txt"
Set-Content -LiteralPath $summary -Value $allLines -Encoding UTF8
Write-Output "summary written: $summary"
