<#
.SYNOPSIS
    One-procedure online battle start: prechecks -> launch both GGPO seats
    (GPU GS) -> bounded wait -> evidence summary (session established / loop
    end / drift / recovery) -> PASS/FAIL exit code.
.DESCRIPTION
    Reproducible entry point for "boot to online battle" (runbook:
    docs/ai/reference/online-match-runbook.md). Launches two seats via
    tools/run/online_seat_launch.ps1 (loopback pair, ports PortBase/PortBase+1)
    and verifies the run from their logs. GPU GS only: CPU GS is forbidden
    (user decision 2026-12-11) and this script has no CPU option; a missing GS
    DLL fails the precheck.
    PASS criteria: both seats exit 0, [gs-backend] mode=gpu present, battle
    entry + session established reached, loop end reached, no timeout kill.
.PARAMETER TargetFrames
    GGPO online target frames (default 8000; battle entry ~6501).
.PARAMETER TimeoutMs
    Per-seat launch_runner bounded wait in ms (default 600000 = 10 min).
    Expected wall time is roughly (TargetFrames-6500) * ~6.1ms + ~60s boot.
.PARAMETER PortBase
    Loopback port pair base (default 25500 -> seats use 25500/25501).
.LINK
    docs/ai/reference/online-match-runbook.md
    tools/run/online_seat_launch.ps1
#>
[CmdletBinding()]
param(
    [int]$TargetFrames = 8000,
    [int]$TimeoutMs = 600000,
    [int]$PortBase = 25500,
    [string]$LogPrefixBase = "online_battle",
    [string]$ExePath = "scratch/build/PS2Recomp_unified_dev_noltcg_ninja/ps2xRuntime/ps2EntryRunner.exe",
    [string]$IsoPath = "scratch/extracted/SLPM_666.60",
    [string]$GSDll = "scratch/build/pcsx2gs/Release/pcsx2gs.dll",
    [string]$GsResources = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources"
)
$ErrorActionPreference = "Stop"
$root = "S:\Documents\Kilo_Commons\HokutoConvert"
Set-Location $root

# ---- prechecks -------------------------------------------------------------
$fail = @()
foreach ($pair in @(@("exe", $ExePath), @("iso", $IsoPath), @("gs dll", $GSDll), @("gs resources", $GsResources))) {
    if (-not (Test-Path -LiteralPath $pair[1])) { $fail += "$($pair[0]) missing: $($pair[1])" }
}
foreach ($p in @($PortBase, $PortBase + 1)) {
    $udp = @(Get-NetUDPEndpoint -LocalPort $p -ErrorAction SilentlyContinue)
    $tcp = @(Get-NetTCPConnection -LocalPort $p -ErrorAction SilentlyContinue)
    if ($udp.Count -gt 0 -or $tcp.Count -gt 0) { $fail += "port $p already in use" }
}
if ($fail.Count -gt 0) {
    Write-Output "online-battle-start: PRECHECK FAILED"
    $fail | ForEach-Object { Write-Output "  - $_" }
    exit 2
}
Write-Output "online-battle-start: prechecks OK (target=$TargetFrames timeout=${TimeoutMs}ms portBase=$PortBase)"

# ---- launch both seats -----------------------------------------------------
$procs = @()
foreach ($seat in 1, 2) {
    $prefix = "${LogPrefixBase}_seat$seat"
    $argList = @("-NoProfile", "-File", "tools/run/online_seat_launch.ps1",
        "-Seat", "$seat", "-PortBase", "$PortBase", "-TargetFrames", "$TargetFrames",
        "-TimeoutMs", "$TimeoutMs", "-LogPrefix", $prefix)
    $p = Start-Process -FilePath "pwsh" -ArgumentList $argList -WorkingDirectory $root `
        -WindowStyle Hidden -PassThru
    $procs += [pscustomobject]@{ Seat = $seat; Prefix = $prefix; Proc = $p }
    Write-Output "online-battle-start: seat$seat launched pid=$($p.Id) prefix=$prefix"
}

# ---- bounded wait (seats' launch_runner kills the runner on its own timeout)
$waitWarn = @()
foreach ($entry in $procs) {
    # Process.WaitForExit(ms) returns false on timeout (Wait-Process is fragile
    # here: it can throw for already-exited wrappers and mislabels the cause).
    $exited = $false
    try { $exited = $entry.Proc.WaitForExit($TimeoutMs + 120000) } catch { }
    if (-not $exited) {
        $waitWarn += "seat$($entry.Seat)"
        Write-Output "online-battle-start: seat$($entry.Seat) wrapper wait timed out after $($TimeoutMs + 120000)ms"
    }
}

# ---- evidence summary ------------------------------------------------------
$allPass = $true
foreach ($entry in $procs) {
    $seat = $entry.Seat; $prefix = $entry.Prefix
    $outLog = "scratch/${prefix}_out.log"; $errLog = "scratch/${prefix}_err.log"
    $exitCode = -1
    try { $entry.Proc.WaitForExit(); $exitCode = $entry.Proc.ExitCode } catch { }
    $gpu = 0; $entryLine = 0; $loopEnd = 0; $rc4 = 0; $caughtUp = 0; $disc = 0; $maxAhead = 0
    if (Test-Path -LiteralPath $outLog) {
        $gpu = @(Select-String -Path $outLog -Pattern "\[gs-backend\] mode=gpu" -ErrorAction SilentlyContinue).Count
    }
    if (Test-Path -LiteralPath $errLog) {
        $entryLine = @(Select-String -Path $errLog -Pattern "session established" -ErrorAction SilentlyContinue).Count
        $loopEnd = @(Select-String -Path $errLog -Pattern "\[online\] loop end" -ErrorAction SilentlyContinue).Count
        $rc4 = @(Select-String -Path $errLog -Pattern "rc=4" -ErrorAction SilentlyContinue).Count
        $caughtUp = @(Select-String -Path $errLog -Pattern "peer caught up" -ErrorAction SilentlyContinue).Count
        $disc = @(Select-String -Path $errLog -Pattern "code=1004" -ErrorAction SilentlyContinue).Count
        $aheadMatches = Select-String -Path $errLog -Pattern "frames_ahead=(\d+)" -ErrorAction SilentlyContinue
        foreach ($m in $aheadMatches) {
            $v = [int]$m.Matches[0].Groups[1].Value
            if ($v -gt $maxAhead) { $maxAhead = $v }
        }
    }
    $seatPass = ($exitCode -eq 0) -and ($gpu -ge 1) -and ($entryLine -ge 1) -and ($loopEnd -ge 1)
    if (-not $seatPass) { $allPass = $false }
    Write-Output ("online-battle-start: seat{0} exit={1} gpu={2} session={3} loopend={4} rc4={5} caughtup={6} disc1004={7} max_ahead={8} => {9}" -f `
        $seat, $exitCode, $gpu, $entryLine, $loopEnd, $rc4, $caughtUp, $disc, $maxAhead, $(if ($seatPass) { "PASS" } else { "FAIL" }))
}
if ($allPass) {
    Write-Output "online-battle-start: RESULT=PASS (both seats: gpu gs, session established, loop end, exit 0)"
    exit 0
} else {
    Write-Output "online-battle-start: RESULT=FAIL (see per-seat lines and logs scratch/${LogPrefixBase}_seat*_*.log)"
    exit 1
}