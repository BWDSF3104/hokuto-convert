# tools/run/tests/test_input_delay.ps1 - PS2X_ONLINE_INPUT_DELAY_FRAMES
# shifts local script input by N frames; disabled (unset/0) matches
# current behavior. Runs two short 2-seat online runs with the dev exe
# and compares [input:script] press frames.
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$exe = Join-Path $root "scratch\build\PS2Recomp_unified_dev_noltcg_ninja\ps2xRuntime\ps2EntryRunner.exe"
if (-not (Test-Path -LiteralPath $exe)) { Write-Output "FAIL: dev exe missing: $exe"; exit 1 }
$scriptFile = Join-Path $root "docs\ai\tmp\vs2p_mash_p1.txt"
$outDir = Join-Path $root "docs\ai\tmp\input-delay-test"
if (Test-Path -LiteralPath $outDir) { Remove-Item -LiteralPath $outDir -Recurse -Force }
New-Item -ItemType Directory -Path $outDir -Force | Out-Null

function Run-Seat([int]$Seat, [int]$Delay, [string]$Prefix) {
    $env:PS2X_ONLINE_INPUT_DELAY_FRAMES = "$Delay"
    & pwsh -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "tools\run\online_seat_launch.ps1") `
        -Seat $Seat -PortBase 25500 -TargetFrames 3100 -TimeoutMs 600000 -ConnectTimeoutMs 60000 `
        -ExePath $exe -IsoPath "scratch\extracted\SLPM_666.60" -LogPrefix $Prefix `
        -InputScriptFile $scriptFile -InputLog -InputDelayFrames $Delay -NoNav -DevExe `
        -WorkingDirectory $root -LogDirectory $outDir | Out-Null
    return $LASTEXITCODE
}

# Seat 1 without delay and seat 2 with delay 4 (peer sees delayed input).
$rc1 = Run-Seat 1 0 "delay-test-seat1"
$rc2 = Run-Seat 2 4 "delay-test-seat2"
if ($rc1 -ne 0 -or $rc2 -ne 0) { Write-Output "FAIL: seat exits rc1=$rc1 rc2=$rc2"; exit 1 }
$log2 = Join-Path $outDir "delay-test-seat2_err.log"
$text = [System.IO.File]::ReadAllText($log2)
if ($text -notmatch "\[input:script\] status=delay seat=2 frames=4") {
    Write-Output "FAIL: delay status line missing in seat2 log"; exit 1
}
$press = Select-String -LiteralPath $log2 -Pattern "\[input:script\] seat=2 frame=(\d+) press" | Select-Object -First 1
if (-not $press) { Write-Output "FAIL: no press log in seat2"; exit 1 }
$pressFrame = [int]$press.Matches[0].Groups[1].Value
# First script entry starts at frame 3000 in vs2p_mash_p1.txt; with delay
# 4 the first press must be at 3004, not 3000.
if ($pressFrame -ne 3004) { Write-Output "FAIL: first press frame=$pressFrame, expected 3004 (delay 4)"; exit 1 }
Write-Output "PASS: input delay 4 shifts first press to frame 3004"
