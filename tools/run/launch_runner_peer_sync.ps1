<#
.SYNOPSIS
Launch a local seat runner, wait for its UDP socket to bind, then submit the peer seat job.

.DESCRIPTION
Fixes the boot-time stagger between GGPO seats on two machines: the local seat
(SeatScript, e.g. tools/run/launch_runner.ps1) can take minutes to reach session
start (boot variance observed 186-437s on .104), so a fixed-delay peer launch
cannot align the two connection-gate windows (iso5/iso6 evidence).

Flow:
  1. start the local seat as a child process (console inherited),
  2. poll netstat until UDP :LocalPort is bound (bind == GGPO session start),
  3. submit the peer job (PeerSubmitScript, e.g. background_build_remote.ps1
     -Detached) so the peer gate window opens right after the local seat's,
  4. wait for the local seat to exit and propagate its exit code.

Both seats keep their own connect timeout unchanged (condition-preserving:
the peer is launched late, not given a longer gate).

Exit codes:
  0 = seat exited 0 after successful bind + peer submit
  1 = usage error (bad/missing parameters; usage hint on stderr)
  2 = seat process failed to start
  3 = seat exited before binding LocalPort (peer submit never fired)
  7 = bind timeout (BindTimeoutSec elapsed without bind; seat exit awaited)
  N = seat exit code propagated (seat exited nonzero after bind + submit)

.PARAMETER SeatScript
Path to the local seat launcher script (e.g. tools/run/launch_runner.ps1). Required.

.PARAMETER SeatArgumentsJson
JSON object of seat-script flags (the ONLY argument form; composite values
render via ArgumentList with proper quoting). Required.

.PARAMETER LocalPort
UDP port (1-65535) whose local bind triggers the peer submit. Required.

.PARAMETER PeerSubmitScript
Path to the peer submit tool (e.g. background_build_remote.ps1). Required.

.PARAMETER PeerSubmitArgumentsJson
JSON object of peer-submit flags. Required.

.PARAMETER BindPollIntervalSec
Seconds between bind polls (default 2, 1-60).

.PARAMETER BindTimeoutSec
Seconds to wait for the seat bind before giving up (default 900, 10-7200).

.EXAMPLE
pwsh -NoProfile -File tools/run/launch_runner_peer_sync.ps1 -SeatScript tools/run/launch_runner.ps1 -SeatArgumentsJson '{"ExePath":"...","LogPrefix":"x","TimeoutMs":780000}' -LocalPort 25500 -PeerSubmitScript "S:\scripts\background_build_remote.ps1" -PeerSubmitArgumentsJson '{"Slug":"seat2","Profile":"p","Detached":true}'

.NOTES
Part of the GGPO LAN sync investigation (HokutoConvert). Boot-stagger fix (c).
#>
[CmdletBinding()]
param(
    [switch]$Help,
    [string]$SeatScript = "",
    [string]$SeatArgumentsJson = "",
    [int]$LocalPort = 0,
    [string]$PeerSubmitScript = "",
    [string]$PeerSubmitArgumentsJson = "",
    [int]$BindPollIntervalSec = 2,
    [int]$BindTimeoutSec = 900
)

$ErrorActionPreference = "Stop"

function Write-Usage([string]$Reason) {
    if ($Reason) { [Console]::Error.WriteLine("launch-runner-peer-sync: $Reason") }
    [Console]::Error.WriteLine("usage: launch_runner_peer_sync.ps1 -SeatScript <path> -SeatArgumentsJson <json> -LocalPort <1-65535> -PeerSubmitScript <path> -PeerSubmitArgumentsJson <json> [-BindPollIntervalSec <1-60>] [-BindTimeoutSec <10-7200>]")
    exit 1
}
function Stamp { (Get-Date).ToString("yyyy-MM-dd HH:mm:ss") }
function Log([string]$Message) { Write-Output "peer-sync: [$(Stamp)] $Message" }

if ($Help) {
    Get-Help $PSCommandPath -Detailed
    exit 0
}

# --- fail-fast validation ---
if (-not $SeatScript) { Write-Usage "SeatScript is required" }
if (-not $SeatArgumentsJson) { Write-Usage "SeatArgumentsJson is required" }
if ($LocalPort -lt 1 -or $LocalPort -gt 65535) { Write-Usage "LocalPort must be 1-65535 (got $LocalPort)" }
if (-not $PeerSubmitScript) { Write-Usage "PeerSubmitScript is required" }
if (-not $PeerSubmitArgumentsJson) { Write-Usage "PeerSubmitArgumentsJson is required" }
if ($BindPollIntervalSec -lt 1 -or $BindPollIntervalSec -gt 60) { Write-Usage "BindPollIntervalSec must be 1-60 (got $BindPollIntervalSec)" }
if ($BindTimeoutSec -lt 10 -or $BindTimeoutSec -gt 7200) { Write-Usage "BindTimeoutSec must be 10-7200 (got $BindTimeoutSec)" }

$seatPath = $null; $peerPath = $null
if (-not (Test-Path -LiteralPath $SeatScript -PathType Leaf)) { Write-Usage "SeatScript not found: $SeatScript" }
if (-not (Test-Path -LiteralPath $PeerSubmitScript -PathType Leaf)) { Write-Usage "PeerSubmitScript not found: $PeerSubmitScript" }
$seatPath = (Resolve-Path -LiteralPath $SeatScript).Path
$peerPath = (Resolve-Path -LiteralPath $PeerSubmitScript).Path

$seatArgsObj = $null; $peerArgsObj = $null
try { $seatArgsObj = $SeatArgumentsJson | ConvertFrom-Json } catch { Write-Usage "SeatArgumentsJson is not valid JSON: $($_.Exception.Message)" }
try { $peerArgsObj = $PeerSubmitArgumentsJson | ConvertFrom-Json } catch { Write-Usage "PeerSubmitArgumentsJson is not valid JSON: $($_.Exception.Message)" }

# Render a parsed JSON object into a ProcessStartInfo argument list.
# boolean true -> bare switch (-Name); boolean false -> skipped; others -> -Name value.
function Convert-JsonToArgList($Obj) {
    $list = New-Object 'System.Collections.Generic.List[string]'
    foreach ($prop in $Obj.PSObject.Properties) {
        $name = $prop.Name
        $value = $prop.Value
        if ($value -is [bool]) {
            if ($value) { $list.Add("-$name") }
            continue
        }
        $list.Add("-$name")
        $list.Add([string]$value)
    }
    return $list
}

$seatArgList = Convert-JsonToArgList $seatArgsObj
$peerArgList = Convert-JsonToArgList $peerArgsObj

$pwshExe = (Get-Process -Id $PID).Path
$bindPattern = 'UDP\s+\S*:' + $LocalPort + '\s'

# --- 1. start local seat ---
$seatPsi = New-Object System.Diagnostics.ProcessStartInfo
$seatPsi.FileName = $pwshExe
$seatPsi.UseShellExecute = $false
[void]$seatPsi.ArgumentList.Add('-NoProfile')
[void]$seatPsi.ArgumentList.Add('-File')
[void]$seatPsi.ArgumentList.Add($seatPath)
foreach ($a in $seatArgList) { [void]$seatPsi.ArgumentList.Add($a) }

$seatProc = $null
try { $seatProc = [System.Diagnostics.Process]::Start($seatPsi) } catch { Log "SEAT-START-FAILED error=$($_.Exception.Message)"; exit 2 }
Log "seat started pid=$($seatProc.Id) script=$seatPath port=$LocalPort"

# --- 2. poll for bind / seat exit ---
$deadline = (Get-Date).AddSeconds($BindTimeoutSec)
$bound = $false
while (-not $bound) {
    if ($seatProc.HasExited) {
        Log "seat exited before bind code=$($seatProc.ExitCode) — peer submit NOT fired"
        exit 3
    }
    $ns = (netstat -ano -p UDP 2>$null | Out-String)
    if ([regex]::IsMatch($ns, $bindPattern)) {
        $bound = $true
        break
    }
    if ((Get-Date) -ge $deadline) { break }
    Start-Sleep -Seconds $BindPollIntervalSec
}

# --- 3. submit peer on bind ---
$submitExit = -1
if ($bound) {
    Log "bound :$LocalPort detected — submitting peer seat"
    $peerPsi = New-Object System.Diagnostics.ProcessStartInfo
    $peerPsi.FileName = $pwshExe
    $peerPsi.UseShellExecute = $false
    [void]$peerPsi.ArgumentList.Add('-NoProfile')
    [void]$peerPsi.ArgumentList.Add('-File')
    [void]$peerPsi.ArgumentList.Add($peerPath)
    foreach ($a in $peerArgList) { [void]$peerPsi.ArgumentList.Add($a) }
    try {
        $peerProc = [System.Diagnostics.Process]::Start($peerPsi)
        $peerProc.WaitForExit()
        $submitExit = $peerProc.ExitCode
        Log "peer submit exit=$submitExit"
    } catch {
        Log "peer submit FAILED error=$($_.Exception.Message) (seat gate will time out)"
    }
} else {
    Log "BIND-TIMEOUT after ${BindTimeoutSec}s without :$LocalPort bind"
}

# --- 4. wait for seat and propagate ---
$seatProc.WaitForExit()
$seatExit = $seatProc.ExitCode
Log "seat exited code=$seatExit bound=$bound submit_exit=$submitExit"
if (-not $bound) { exit 7 }
if ($seatExit -ne 0) {
    Write-Output "launch-runner-peer-sync: operation=run result=failure exit=$seatExit fail_at=seat"
} else {
    Write-Output "launch-runner-peer-sync: operation=run result=success exit=0"
}
exit $seatExit