<#
.SYNOPSIS
UDP probe tool for network delivery isolation tests (Listen / Send modes).

.DESCRIPTION
Listen mode binds a UDP socket on 0.0.0.0:Port and logs every received
datagram, then exits when Count datagrams arrived or TimeoutSec elapsed.
Send mode sends Count datagrams to Target:Port and logs each send.

Designed to isolate where UDP packets stop (NIC vs socket delivery) without
involving the game runner. Bind failures are reported loudly (BIND-FAILED,
exit 4) so a broken listener can never masquerade as NO-DATA.

Exit codes:
  0 = success (Listen: at least one datagram received / Send: all sent)
  1 = usage error (bad parameters, shown with usage hint)
  3 = Listen finished with zero datagrams (NO-DATA)
  4 = Listen bind failed (BIND-FAILED)
  5 = Send failed (SEND-FAILED)

.PARAMETER Mode
Listen or Send (case-insensitive). Required.

.PARAMETER Port
UDP port, 1-65535. Required in both modes (Listen: local bind port; Send: target port).

.PARAMETER Target
Target IPv4 address (dotted quad). Required in Send mode.

.PARAMETER Count
Listen: max datagrams to receive before exiting early (default 5, 1-100).
Send: number of datagrams to send (default 5, 1-1000).

.PARAMETER TimeoutSec
Listen mode only: total listen window in seconds (default 60, 1-3600).

.PARAMETER IntervalMs
Send mode only: milliseconds between datagrams (default 1000, 0-60000).

.PARAMETER OutFile
Log file path, appended to. Required in both modes.

.EXAMPLE
pwsh -NoProfile -File tools/analysis/udp_probe.ps1 -Mode Listen -Port 25500 -TimeoutSec 90 -OutFile scratch/evidence/listen.log

.EXAMPLE
pwsh -NoProfile -File tools/analysis/udp_probe.ps1 -Mode Send -Target 192.168.2.114 -Port 25501 -Count 5 -OutFile scratch/evidence/send.log

.NOTES
Part of the GGPO LAN sync drop-layer investigation (HokutoConvert).
#>
[CmdletBinding()]
param(
    [switch]$Help,
    [string]$Mode = "",
    [int]$Port = 0,
    [string]$Target = "",
    [int]$Count = 5,
    [int]$TimeoutSec = 60,
    [int]$IntervalMs = 1000,
    [string]$OutFile = ""
)

$ErrorActionPreference = "Stop"

function Write-Usage([string]$Reason) {
    if ($Reason) { [Console]::Error.WriteLine("udp-probe: $Reason") }
    [Console]::Error.WriteLine("usage: udp_probe.ps1 -Mode Listen -Port <1-65535> [-TimeoutSec <s>] [-Count <n>] -OutFile <log>")
    [Console]::Error.WriteLine("       udp_probe.ps1 -Mode Send -Target <ipv4> -Port <1-65535> [-Count <n>] [-IntervalMs <ms>] -OutFile <log>")
    exit 1
}

if ($Help) {
    Get-Help $PSCommandPath -Detailed
    exit 0
}

if (-not $Mode) { Write-Usage "Mode is required (Listen or Send)" }
if ($Mode -notin @("Listen", "Send")) { Write-Usage "Mode must be Listen or Send (got '$Mode')" }
if ($Port -lt 1 -or $Port -gt 65535) { Write-Usage "Port must be 1-65535 (got $Port)" }
if (-not $OutFile) { Write-Usage "OutFile is required" }
if ($Count -lt 1) { Write-Usage "Count must be >= 1 (got $Count)" }

if ($Mode -eq "Send") {
    if (-not $Target) { Write-Usage "Target is required in Send mode" }
    $parsed = [System.Net.IPAddress]::None
    if (-not [System.Net.IPAddress]::TryParse($Target, [ref]$parsed) -or $parsed.AddressFamily -ne [System.Net.Sockets.AddressFamily]::InterNetwork) {
        Write-Usage "Target must be an IPv4 dotted-quad address (got '$Target')"
    }
    if ($Count -gt 1000) { Write-Usage "Count must be <= 1000 in Send mode (got $Count)" }
    if ($IntervalMs -lt 0 -or $IntervalMs -gt 60000) { Write-Usage "IntervalMs must be 0-60000 (got $IntervalMs)" }
} else {
    if ($TimeoutSec -lt 1 -or $TimeoutSec -gt 3600) { Write-Usage "TimeoutSec must be 1-3600 in Listen mode (got $TimeoutSec)" }
    if ($Count -gt 100) { Write-Usage "Count must be <= 100 in Listen mode (got $Count)" }
}

function Stamp { (Get-Date).ToString("yyyy-MM-dd HH:mm:ss") }

if ($Mode -eq "Listen") {
    $udp = $null
    try {
        $udp = [System.Net.Sockets.UdpClient]::new([System.Net.IPEndPoint]::new([System.Net.IPAddress]::Any, $Port))
    } catch {
        Add-Content -LiteralPath $OutFile -Value "[$(Stamp)] BIND-FAILED port=$Port error=$($_.Exception.Message)"
        exit 4
    }
    Add-Content -LiteralPath $OutFile -Value "[$(Stamp)] LISTENING port=$($udp.Client.LocalEndPoint) protocol=udp4 pid=$PID"
    $received = 0
    $deadline = (Get-Date).AddSeconds($TimeoutSec)
    try {
        while ($received -lt $Count -and (Get-Date) -lt $deadline) {
            if ($udp.Available -gt 0) {
                $remote = [System.Net.IPEndPoint]::new([System.Net.IPAddress]::Any, 0)
                $bytes = $udp.Receive([ref]$remote)
                if ($bytes -and $bytes.Length -gt 0) {
                    $received += 1
                    Add-Content -LiteralPath $OutFile -Value "[$(Stamp)] RECV from=$($remote) len=$($bytes.Length)"
                }
            } else {
                Start-Sleep -Milliseconds 200
            }
        }
    } finally {
        $udp.Close()
    }
    if ($received -eq 0) {
        Add-Content -LiteralPath $OutFile -Value "[$(Stamp)] NO-DATA received=0 port=$Port"
        exit 3
    }
    Add-Content -LiteralPath $OutFile -Value "[$(Stamp)] DONE received=$received port=$Port"
    exit 0
}

# Send mode
$udp = $null
try {
    $udp = [System.Net.Sockets.UdpClient]::new()
    for ($i = 0; $i -lt $Count; $i++) {
        $bytes = [System.Text.Encoding]::ASCII.GetBytes("probe$i")
        [void]$udp.Send($bytes, $bytes.Length, $Target, $Port)
        Add-Content -LiteralPath $OutFile -Value "[$(Stamp)] SENT $i to ${Target}:$Port"
        if ($IntervalMs -gt 0 -and $i -lt ($Count - 1)) { Start-Sleep -Milliseconds $IntervalMs }
    }
} catch {
    Add-Content -LiteralPath $OutFile -Value "[$(Stamp)] SEND-FAILED target=${Target}:$Port error=$($_.Exception.Message)"
    exit 5
} finally {
    if ($udp) { $udp.Close() }
}
Add-Content -LiteralPath $OutFile -Value "[$(Stamp)] DONE sent=$Count to ${Target}:$Port"
exit 0