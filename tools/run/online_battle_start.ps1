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
    [string]$NatRoom = ""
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

# ---- bounded wait (simple cap only; verdict stays exit-code + log evidence)
# Cap = seat launch_runner timeout + margin. The cap never decides PASS/FAIL;
# if a wrapper is still alive at the cap we simply move on and judge from the
# exit code and logs (user instruction 2026-12-11: keep waits simple).
$waitCapMs = $TimeoutMs + 120000
foreach ($entry in $procs) { $null = $entry.Proc.WaitForExit($waitCapMs) }

# ---- judge: exit code + log evidence only ----------------------------------
$allPass = $true
foreach ($entry in $procs) {
    $seat = $entry.Seat
    $outLog = "scratch/$($entry.Prefix)_out.log"
    $errLog = "scratch/$($entry.Prefix)_err.log"
    $exitCode = -1
    try { $exitCode = $entry.Proc.ExitCode } catch { }
    $gpu = 0; $session = 0; $loopFrames = 0
    if (Test-Path -LiteralPath $outLog) {
        $gpu = @(Select-String -Path $outLog -Pattern "\[gs-backend\] mode=gpu" -ErrorAction SilentlyContinue).Count
    }
    if (Test-Path -LiteralPath $errLog) {
        $session = @(Select-String -Path $errLog -Pattern "session established" -ErrorAction SilentlyContinue).Count
        $loopMatch = Select-String -Path $errLog -Pattern "\[online\] loop end frames=(\d+)" -ErrorAction SilentlyContinue | Select-Object -Last 1
        if ($loopMatch) { $loopFrames = [int]$loopMatch.Matches[0].Groups[1].Value }
    }
    $pass = ($exitCode -eq 0) -and ($gpu -ge 1) -and ($session -ge 1) -and ($loopFrames -ge $TargetFrames)
    if (-not $pass) { $allPass = $false }
    Write-Output ("online-battle-start: seat{0} exit={1} gpu={2} session={3} loopend_frames={4} => {5}" -f `
        $seat, $exitCode, $gpu, $session, $loopFrames, $(if ($pass) { "PASS" } else { "FAIL" }))
}
if ($allPass) {
    Write-Output "online-battle-start: RESULT=PASS"
    exit 0
} else {
    Write-Output "online-battle-start: RESULT=FAIL (logs: scratch/${LogPrefixBase}_seat*_out.log / _err.log)"
    exit 1
}