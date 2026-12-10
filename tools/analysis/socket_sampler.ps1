<#
.SYNOPSIS
UDP socket sampler for netstat-based socket-level verification during runs.

.DESCRIPTION
Samples `netstat -ano -p UDP` at a fixed interval and logs every sample:
a match-count line plus each matching netstat line. Used to verify that a
process bound the expected UDP sockets while a diagnostic run is in flight
(e.g., GGPO seat runners on ports 25500/25501).

Output format (compatible with earlier iso-run sampling):
  [yyyy-MM-dd HH:mm:ss] sample=<i> matches=<n>
  [yyyy-MM-dd HH:mm:ss]   <netstat line>

Exit codes:
  0 = sampling completed
  1 = usage error (bad parameters, usage hint on stderr)

.PARAMETER IntervalSec
Seconds between samples (default 5, 1-3600).

.PARAMETER Count
Number of samples to take (default 80, 1-100000).

.PARAMETER Pattern
Regex pattern for netstat lines to record (default "25500|25501").

.PARAMETER OutFile
Log file path, appended to. Required.

.EXAMPLE
pwsh -NoProfile -File tools/analysis/socket_sampler.ps1 -IntervalSec 5 -Count 150 -OutFile scratch/evidence/socket_run.log

.NOTES
Part of the GGPO LAN sync investigation (HokutoConvert).
#>
[CmdletBinding()]
param(
    [switch]$Help,
    [int]$IntervalSec = 5,
    [int]$Count = 80,
    [string]$Pattern = "25500|25501",
    [string]$OutFile = ""
)

$ErrorActionPreference = "Stop"

function Write-Usage([string]$Reason) {
    if ($Reason) { [Console]::Error.WriteLine("socket-sampler: $Reason") }
    [Console]::Error.WriteLine("usage: socket_sampler.ps1 [-IntervalSec <1-3600>] [-Count <1-100000>] [-Pattern <regex>] -OutFile <log>")
    exit 1
}

if ($Help) {
    Get-Help $PSCommandPath -Detailed
    exit 0
}

if ($IntervalSec -lt 1 -or $IntervalSec -gt 3600) { Write-Usage "IntervalSec must be 1-3600 (got $IntervalSec)" }
if ($Count -lt 1 -or $Count -gt 100000) { Write-Usage "Count must be 1-100000 (got $Count)" }
if (-not $OutFile) { Write-Usage "OutFile is required" }
if (-not $Pattern) { Write-Usage "Pattern is required (non-empty regex)" }

Add-Content -LiteralPath $OutFile -Value "[$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')] SAMPLER-START interval=$IntervalSec count=$Count pattern=$Pattern pid=$PID"
for ($i = 0; $i -lt $Count; $i++) {
    $stamp = Get-Date -Format 'yyyy-MM-dd HH:mm:ss'
    $lines = @(netstat -ano -p UDP 2>$null | Select-String -Pattern $Pattern)
    Add-Content -LiteralPath $OutFile -Value "[$stamp] sample=$i matches=$($lines.Count)"
    foreach ($l in $lines) { Add-Content -LiteralPath $OutFile -Value "[$stamp]   $l" }
    if ($i -lt ($Count - 1)) { Start-Sleep -Seconds $IntervalSec }
}
Add-Content -LiteralPath $OutFile -Value "[$(Get-Date -Format 'yyyy-MM-dd HH:mm:ss')] SAMPLER-DONE count=$Count"
exit 0