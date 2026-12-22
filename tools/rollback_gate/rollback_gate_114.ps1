# tools/rollback_gate/rollback_gate_114.ps1 - rollback regression gate (.114).
# Runs two online 2-seat loopback arms on the current judge exe with the
# same every-frame alternating input scripts (prediction is wrong on every
# frame change):
#   ref   : PS2X_GGPO_FRAME_DELAY=8 (remote input arrives before prediction
#           is needed on loopback => no-rollback reference)
#   forced: PS2X_GGPO_FRAME_DELAY=0 (prediction errors => rollbacks)
# Both arms log per-frame [ggpo:state-checksum] and [ggpo:rollback] depth.
# The local analyzer (analyze_rollback_gate.py) compares checksums
# frame-by-frame (mismatch=0 required), reports the rollback depth
# histogram, and estimates per-depth burst time vs the 16.67ms budget.
# Capture frames are requested for the forced arm (visual check, manual).
param([int]$TargetFrames = 12000, [string]$Prefix = "rollback_gate")
$ErrorActionPreference = "Stop"
$root = "C:\Build\HokutoConvert"
Set-Location -LiteralPath $root
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe"
$asset = Join-Path $root "scratch\runs\vs2p\asset_4400_vs2p_p2.bin"
$launcher = Join-Path $root "tools\run\online_seat_launch.ps1"
$alt1 = Join-Path $root "docs\ai\tmp\alt_p1.txt"
$alt2 = Join-Path $root "docs\ai\tmp\alt_p2.txt"
foreach ($req in @(@('exe', $exe), @('asset', $asset), @('launcher', $launcher), @('alt1', $alt1), @('alt2', $alt2))) {
    if (-not (Test-Path -LiteralPath $req[1])) { throw "missing $($req[0]): $($req[1])" }
}
function Invoke-Arm([string]$Arm, [int]$Delay, [string]$CaptureFrames) {
    $env:PS2X_GGPO_FRAME_DELAY = "$Delay"
    $env:PS2X_ONLINE_INPUT_LOG = "1"
    $common = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $launcher,
                '-TargetFrames', "$TargetFrames", '-ObsChecksum',
                '-StateLoadAt', '4400', '-StateLoadPath', $asset,
                '-ExePath', $exe, '-TimeoutMs', '900000', '-ConnectTimeoutMs', '600000')
    if ($CaptureFrames) {
        $common += @('-CaptureFrames', $CaptureFrames, '-CaptureDir', (Join-Path $root "scratch\${Prefix}_${Arm}_captures"))
    }
    $aa1 = $common + @('-Seat', '1', '-InputScriptFile', $alt1, '-LogPrefix', "${Prefix}_${Arm}_seat1")
    $aa2 = $common + @('-Seat', '2', '-InputScriptFile', $alt2, '-LogPrefix', "${Prefix}_${Arm}_seat2")
    $p1 = Start-Process -FilePath "powershell" -ArgumentList $aa1 -PassThru -NoNewWindow
    $p2 = Start-Process -FilePath "powershell" -ArgumentList $aa2 -PassThru -NoNewWindow
    $p1.WaitForExit(); $p2.WaitForExit()
    foreach ($seat in 1, 2) {
        $errLog = Join-Path $root "scratch\${Prefix}_${Arm}_seat${seat}_err.log"
        $text = Get-Content -Raw -LiteralPath $errLog
        if ($text -notmatch "\[online\] loop end frames=$TargetFrames ") { throw "$Arm seat ${seat}: loop end frames=$TargetFrames missing" }
        Write-Output "$Arm seat ${seat}: loop end + markers OK"
    }
}
Invoke-Arm -Arm ref -Delay 8 -CaptureFrames ""
Invoke-Arm -Arm forced -Delay 0 -CaptureFrames "6000,6010,7000,7010"
Write-Output "rollback gate arms done: $Prefix (target $TargetFrames)"
