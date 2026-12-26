<#
.SYNOPSIS
    One-procedure online battle start: prechecks -> launch both GGPO seats
    (GPU GS) -> wait -> PASS/FAIL from exit codes and log evidence only.
.DESCRIPTION
    Reproducible entry point for "boot to online battle" (runbook:
    docs/ai/reference/online-match-runbook.md). Judgment is deliberately
    simple (user instruction 2026-12-11): per seat = exit code + log evidence
    ([gs-backend] mode=gpu, session established, loop end with frames >=
    target). The wrapper wait is a simple cap (TimeoutMs + margin) that never
    decides the verdict; no indirect FAIL inference.
    GPU GS only: CPU GS is forbidden (user decision 2026-12-11); a missing GS
    DLL fails the precheck.
.PARAMETER TargetFrames
    GGPO online target frames (default 8000; battle entry ~6501). Values below
    ~7000 never reach battle entry, so session/loopend evidence cannot appear.
.PARAMETER TimeoutMs
    Per-seat launch_runner bounded wait in ms (default 600000). Must exceed the
    expected run time: roughly (TargetFrames-6500) * ~6.1ms + ~60s boot.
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
    # -DevExe: explicit development escape for the seat-level release-exe gate
    # (tools/build/check_run_exe.py). Judgment runs (speed/GGPO/production) must
    # NOT pass it; it exists only for deliberate dev-exe debugging (2026-12-14 gate).
    [switch]$DevExe,
    # Default exe = Release LTCG line (gate 1, user instruction 2026-12-14).
    # Dev/Custom/no-LTCG exes are blocked by the seat gate unless -DevExe is explicit.
    [string]$ExePath = "scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe",
    [string]$IsoPath = "scratch/extracted/SLPM_666.60",
    [string]$GSDll = "scratch/build/pcsx2gs/Release/pcsx2gs.dll",
    [string]$GsResources = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources",
    [ValidateSet("", "off", "punch", "relay", "auto")]
    [string]$NatMode = "",
    [string]$NatServer = "",
    [string]$NatRoom = "",
    # Early kill (user approval 2026-12-17, stall-countermeasure batch): when a
    # seat wrapper exits non-zero (e.g. D2 stall-guard fire, exit 3), kill the
    # surviving seat's process tree instead of waiting out the cap. ON by
    # default; pass -NoEarlyKill for the legacy sequential wait. -EarlyKill is
    # an explicit-ON no-op (ON is the default), kept for clarity.
    [switch]$EarlyKill,
    [switch]$NoEarlyKill,
    # Per-seat frame-locked input scripts (forwarded to online_seat_launch -InputScript).
    # P1Input is used for menu navigation (e.g. DOWN presses to move the highlight to
    # VS 2P before the START menu confirm); empty = seat default nav only.
    # (user correction 2026-12-19: menu default highlight is ARCADE; VS 2P needs DOWN x2).
    [string]$P1Input = "",
    [string]$P2Input = "",
    [switch]$NoNav,
    [string]$NavValue = ""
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
# ---- firewall preflight (user instruction 2026-12-14) -----------------------
# Read-only: inbound Allow Private UDP rules must cover PortBase and
# PortBase+1 with scoped RemoteAddress (LocalSubnet or peer IP) BEFORE any
# seat launches. The wrapper never modifies the firewall (changes only after
# explicit user approval); missing rules abort here with the exact
# New-NetFirewallRule commands printed by tools/run/check_ggpo_firewall.ps1.
& (Join-Path $root "tools/run/check_ggpo_firewall.ps1") -PortBase $PortBase
if ($LASTEXITCODE -ne 0) {
    Write-Output "online-battle-start: FIREWALL PREFLIGHT FAILED (exit $LASTEXITCODE) - seats NOT launched"
    exit 2
}
Write-Output "online-battle-start: prechecks OK (target=$TargetFrames timeout=${TimeoutMs}ms portBase=$PortBase)"

# Early-kill gates (user approval 2026-12-17): ON by default; -NoEarlyKill
# restores the legacy sequential wait. $launchTime anchors EARLY-KILL wall_s.
$earlyKillOn = -not $NoEarlyKill
$launchTime = Get-Date

# ---- launch both seats -----------------------------------------------------
$procs = @()
foreach ($seat in 1, 2) {
    $prefix = "${LogPrefixBase}_seat$seat"
    # Forward exe/iso/gs paths to the seat wrapper (2026-12-14 fix: previously
    # -ExePath/-IsoPath/-GSDll/-GsResources only affected the orchestrator precheck
    # and seats silently launched their own defaults; runbook documents them as
    # overridable). Defaults are identical strings, so behavior is unchanged when
    # the parameters are not given.
    $argList = @("-NoProfile", "-File", "tools/run/online_seat_launch.ps1",
        "-Seat", "$seat", "-PortBase", "$PortBase", "-TargetFrames", "$TargetFrames",
        "-TimeoutMs", "$TimeoutMs", "-LogPrefix", $prefix,
        "-ExePath", $ExePath, "-IsoPath", $IsoPath, "-GSDll", $GSDll, "-GsResources", $GsResources)
    if ($DevExe) { $argList += "-DevExe" }
    if ($seat -eq 1 -and $P1Input) { $argList += @("-InputScript", $P1Input) }
    if ($seat -eq 2 -and $P2Input) { $argList += @("-InputScript", $P2Input) }
    if ($NoNav) { $argList += "-NoNav" }
    if ($NavValue) { $argList += @("-NavValue", $NavValue) }
    if ($NatMode) {
        $argList += @("-NatMode", $NatMode)
        if ($NatServer) { $argList += @("-NatServer", $NatServer) }
        if ($NatRoom)   { $argList += @("-NatRoom", $NatRoom) }
    }
    $p = Start-Process -FilePath "pwsh" -ArgumentList $argList -WorkingDirectory $root `
        -WindowStyle Hidden -PassThru
    $procs += [pscustomobject]@{ Seat = $seat; Prefix = $prefix; Proc = $p }
    Write-Output "online-battle-start: seat$seat launched pid=$($p.Id) prefix=$prefix"
}

# ---- bounded wait (+ early kill, default ON; -NoEarlyKill = legacy) --------
# Cap = seat launch_runner timeout + margin, single overall cap (seats run in
# parallel). The cap never decides PASS/FAIL; verdict stays exit-code + log
# evidence (user instruction 2026-12-11). Early kill (user approval
# 2026-12-17): when a seat wrapper exits non-zero (e.g. D2 stall-guard fire,
# exit 3), kill the surviving seat's tree (taskkill /T /F) instead of waiting
# out the cap. exit 0 never triggers a kill: a normally finished seat's
# counterpart completes on its own or hits its own launch_runner timeout
# (existing behavior preserved; design self-review (d)).
$waitCapMs = $TimeoutMs + 120000
$killedSeats = @{}       # seat -> killed pid
$unknownDetect = @{}   # seat -> $true (ExitCode null; trigger skipped, logged once)
$failSeat = -1         # seat whose non-zero exit triggered the kill
$failCode = 0
if ($earlyKillOn) {
    $deadline = (Get-Date).AddMilliseconds($waitCapMs)
    while ($true) {
        foreach ($entry in $procs) {
            if (-not $entry.Proc.HasExited) { continue }
            if ($killedSeats.ContainsKey($entry.Seat) -or $unknownDetect.ContainsKey($entry.Seat)) { continue }
            $ec = $entry.Proc.ExitCode
            if ($null -eq $ec) {
                # Self-review (b): no-arg WaitForExit caches the ExitCode of an
                # already-exited process; re-read once before giving up.
                $null = $entry.Proc.WaitForExit()
                $ec = $entry.Proc.ExitCode
            }
            if ($null -eq $ec) {
                # Still null: conservatively skip this trigger (do not kill the
                # survivor on an unknown code; its launch_runner timeout handles
                # it). Logged once, not every poll.
                Write-Output ("online-battle-start: EARLY-KILL-DETECT-UNKNOWN seat={0} (ExitCode null after wait; no early-kill from this trigger; its launch_runner timeout is the fallback)" -f $entry.Seat)
                $unknownDetect[$entry.Seat] = $true
                continue
            }
            if ($ec -ne 0) { $failSeat = $entry.Seat; $failCode = $ec; break }
        }
        if ($failSeat -ge 0) { break }
        $pending = @($procs | Where-Object { -not $_.Proc.HasExited })
        if ($pending.Count -eq 0) { break }
        if ((Get-Date) -gt $deadline) { break }
        Start-Sleep -Milliseconds 500
    }
    if ($failSeat -ge 0) {
        foreach ($entry in $procs) {
            if ($entry.Seat -eq $failSeat -or $entry.Proc.HasExited) { continue } # race guard: skip already-exited (PID-reuse safe)
            $targetPid = $entry.Proc.Id
            $tkOut = $null; $tkExit = 0
            try { $tkOut = & taskkill /PID $targetPid /T /F 2>&1; $tkExit = $LASTEXITCODE } catch { $tkOut = "$_"; $tkExit = -1 }
            if ($tkExit -ne 0) {
                # Self-review (c): log the failure, retry once after 1s, then
                # continue (never abort; the seat's own timeout is the fallback).
                Write-Output ("online-battle-start: EARLY-KILL-FAILED seat={0} pid={1} taskkill_exit={2} error={3} (retrying once)" -f $entry.Seat, $targetPid, $tkExit, ($tkOut -join ' '))
                Start-Sleep -Milliseconds 1000
                try { $tkOut = & taskkill /PID $targetPid /T /F 2>&1; $tkExit = $LASTEXITCODE } catch { $tkOut = "$_"; $tkExit = -1 }
            }
            if ($tkExit -ne 0) {
                Write-Output ("online-battle-start: EARLY-KILL-FAILED seat={0} pid={1} taskkill_exit={2} error={3} (giving up; its launch_runner timeout is the fallback)" -f $entry.Seat, $targetPid, $tkExit, ($tkOut -join ' '))
            } else {
                # Self-review (a): bounded wait so HasExited/ExitCode and the
                # wrapper's log writes converge before the judge reads them.
                $null = $entry.Proc.WaitForExit(5000)
                Write-Output ("online-battle-start: EARLY-KILL seat={0} pid={1} killed (due to seat={2} exit={3}) wall_s={4}" -f `
                    $entry.Seat, $targetPid, $failSeat, $failCode, [int](((Get-Date) - $launchTime).TotalSeconds))
            }
            $killedSeats[$entry.Seat] = $targetPid
        }
    }
} else {
    foreach ($entry in $procs) { $null = $entry.Proc.WaitForExit($waitCapMs) }
}

# ---- judge: exit code + log evidence only ----------------------------------
$allPass = $true
foreach ($entry in $procs) {
    $seat = $entry.Seat
    $outLog = "scratch/$($entry.Prefix)_out.log"
    $errLog = "scratch/$($entry.Prefix)_err.log"
    $exitCode = -1
    try { $exitCode = $entry.Proc.ExitCode } catch { }
    $killed = $killedSeats.ContainsKey($seat)
    $exitLabel = if ($killed) { "killed" } else { [string]$exitCode }
    $gpu = 0; $session = 0; $loopFrames = 0
    if (Test-Path -LiteralPath $outLog) {
        $gpu = @(Select-String -Path $outLog -Pattern "\[gs-backend\] mode=gpu" -ErrorAction SilentlyContinue).Count
    }
    if (Test-Path -LiteralPath $errLog) {
        $session = @(Select-String -Path $errLog -Pattern "session established" -ErrorAction SilentlyContinue).Count
        $loopMatch = Select-String -Path $errLog -Pattern "\[online\] loop end frames=(\d+)" -ErrorAction SilentlyContinue | Select-Object -Last 1
        if ($loopMatch) { $loopFrames = [int]$loopMatch.Matches[0].Groups[1].Value }
    }
    $pass = (-not $killed) -and ($exitCode -eq 0) -and ($gpu -ge 1) -and ($session -ge 1) -and ($loopFrames -ge $TargetFrames)
    if (-not $pass) { $allPass = $false }
    Write-Output ("online-battle-start: seat{0} exit={1} gpu={2} session={3} loopend_frames={4} => {5}" -f `
        $seat, $exitLabel, $gpu, $session, $loopFrames, $(if ($pass) { "PASS" } else { "FAIL" }))
}
$indexScript = Join-Path $root "tools\analysis\artifact_index.py"
if (-not (Test-Path -LiteralPath $indexScript -PathType Leaf)) {
    Write-Output "online-battle-start: ARTIFACT-INDEX missing: $indexScript"
    exit 2
}
& python $indexScript --root $root
$indexExit = $LASTEXITCODE
if ($indexExit -ne 0) {
    Write-Output "online-battle-start: ARTIFACT-INDEX FAIL exit=$indexExit"
    exit $indexExit
}
if ($allPass) {
    Write-Output "online-battle-start: RESULT=PASS"
    exit 0
} else {
    if ($failSeat -ge 0) {
        Write-Output "online-battle-start: RESULT=FAIL (early-kill: seat=$failSeat exit=$failCode; logs: scratch/${LogPrefixBase}_seat*_out.log / _err.log)"
    } else {
        Write-Output "online-battle-start: RESULT=FAIL (logs: scratch/${LogPrefixBase}_seat*_out.log / _err.log)"
    }
    exit 1
}