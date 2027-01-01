# tools/run/tests/test_remote_input_hold.ps1 - PS2X_GGPO_REMOTE_INPUT_HOLD_FRAMES
# Forward path only: the remote slot fed to step() is the raw input from N
# synchronize_input calls ago. Runs two short 2-seat online runs with the
# dev exe and compares [ggpo:seat] in0 (seat 2, remote = P1) against
# seat 1's sent timeline, shifted by the hold.
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe"
if (-not (Test-Path -LiteralPath $exe)) { Write-Output "FAIL: dev exe missing: $exe"; exit 1 }
$scriptFile = Join-Path $root "docs\ai\tmp\vs2p_mash_p1.txt"

function Run-Pair([int]$Hold, [string]$OutDir, [string]$Prefix) {
    New-Item -ItemType Directory -Path $OutDir -Force | Out-Null
    # GGPO needs both seats live at once (peer sync at battle entry).
    $procs = @()
    foreach ($seat in 1, 2) {
        $holdArg = if ($seat -eq 2) { "$Hold" } else { "0" }
        $args = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
            (Join-Path $root "tools\run\online_seat_launch.ps1"),
            "-Seat", "$seat", "-PortBase", "25500", "-TargetFrames", "7200",
            "-TimeoutMs", "600000", "-ConnectTimeoutMs", "60000",
            "-ExePath", $exe, "-IsoPath", "scratch\extracted\SLPM_666.60",
            "-LogPrefix", "${Prefix}-seat$seat",
            "-InputScriptFile", $scriptFile, "-InputLog", "-SeatLog",
            "-RemoteInputHoldFrames", $holdArg, "-NoNav", "-DevExe",
            "-StateLoadAt", "4400", "-StateLoadPath", "scratch\runs\vs2p\asset_4400_vs2p_p2.bin",
            "-WorkingDirectory", $root, "-LogDirectory", $OutDir)
        $procs += Start-Process -FilePath "pwsh" -ArgumentList $args -PassThru -NoNewWindow
    }
    foreach ($p in $procs) { $p.WaitForExit() }
    foreach ($p in $procs) {
        if ($p.ExitCode -ne 0) { Write-Output "FAIL: seat process exit $($p.ExitCode) (hold=$Hold)"; exit 1 }
    }
}

function Get-SeatLines([string]$Log) {
    $map = @{}
    foreach ($line in @(Select-String -LiteralPath $Log -Pattern '^\[ggpo:seat\] frame=(\d+) .*sent=0x([0-9a-f]+) in0=0x([0-9a-f]+)')) {
        $m = $line.Matches[0]
        $map[[int]$m.Groups[1].Value] = [pscustomobject]@{ Sent = $m.Groups[2].Value; In0 = $m.Groups[3].Value }
    }
    return $map
}

# OFF: in0 of seat 2 must equal seat 1's sent at the same frame, or the
# previous frame's sent (GGPO prediction repeats the last known input).
$offDir = Join-Path $root "docs\ai\tmp\remote-hold-test-off"
Run-Pair 0 $offDir "hold-off"
$off1 = Get-SeatLines (Join-Path $offDir "hold-off-seat1_err.log")
$off2 = Get-SeatLines (Join-Path $offDir "hold-off-seat2_err.log")
$checked = 0
foreach ($f in $off1.Keys) {
    if ($off2.ContainsKey($f) -and $off1[$f].Sent -ne "ffff" -and $off2[$f].In0 -ne "ffff") {
        $checked++
        $prevOk = ($f -ge 1 -and $off1.ContainsKey($f - 1) -and $off2[$f].In0 -eq $off1[$f - 1].Sent)
        if ($off2[$f].In0 -ne $off1[$f].Sent -and -not $prevOk) {
            Write-Output "FAIL (off): frame $f seat2 in0=$($off2[$f].In0) != seat1 sent=$($off1[$f].Sent) (nor previous sent)"
            exit 1
        }
    }
}
if ($checked -lt 5) { Write-Output "FAIL (off): too few comparable frames ($checked)"; exit 1 }
Write-Output "ok: hold=0 in0 matches seat1 sent ($checked frames)"

# HOLD=4: in0 of seat 2 must equal seat 1's sent 4 frames earlier.
$holdDir = Join-Path $root "docs\ai\tmp\remote-hold-test-hold"
Run-Pair 4 $holdDir "hold-4"
$holdLog2 = Join-Path $holdDir "hold-4-seat2_err.log"
if (-not (Select-String -LiteralPath $holdLog2 -Pattern '\[ggpo:remote-hold\] seat=2 hold_frames=4' -Quiet)) {
    Write-Output "FAIL (hold): remote-hold status line missing in seat2 log"; exit 1
}
$h1 = Get-SeatLines (Join-Path $holdDir "hold-4-seat1_err.log")
$h2 = Get-SeatLines $holdLog2
$checked = 0
foreach ($f in $h1.Keys) {
    $src = $f - 4
    if ($src -ge 0 -and $h2.ContainsKey($f) -and $h1.ContainsKey($src) -and $h1[$src].Sent -ne "ffff" -and $h2[$f].In0 -ne "ffff") {
        $checked++
        $prevOk = ($src -ge 1 -and $h1.ContainsKey($src - 1) -and $h2[$f].In0 -eq $h1[$src - 1].Sent)
        if ($h2[$f].In0 -ne $h1[$src].Sent -and -not $prevOk) {
            Write-Output "FAIL (hold): frame $f seat2 in0=$($h2[$f].In0) != seat1 sent[$src]=$($h1[$src].Sent) (nor previous sent)"
            exit 1
        }
    }
}
if ($checked -lt 5) { Write-Output "FAIL (hold): too few comparable frames ($checked)"; exit 1 }
Write-Output "PASS: hold=4 delays remote input by 4 frames ($checked frames); hold=0 unchanged"
