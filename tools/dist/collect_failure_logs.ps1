<#
.SYNOPSIS
    Bundle tonight-external-connection FAILURE evidence into one zip (read-only).
.DESCRIPTION
    Collects: both seat err/out logs, settings.ini, runner exe SHA256/size, and the
    connection method + result lines ([nat], [ggpo:event], [online], launch-runner
    result/exit) from a run, into scratch/dist/failure_<ts>.zip. Use when an external
    (hole-punch/relay) connection attempt fails, to triage without re-running.
.PARAMETER RunDir   dir containing <tag>_seat1_err.log/_seat1_out.log/_seat2_* logs
.PARAMETER ExePath  the ps2EntryRunner.exe used (for hash/version)
.PARAMETER OutZip   output zip (default scratch/dist/failure_<yyyyMMdd_HHmm>.zip)
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][string]$RunDir,
    [Parameter(Mandatory=$true)][string]$ExePath,
    [string]$OutZip = ""
)
$ErrorActionPreference = "Stop"
$root = "S:\Documents\Kilo_Commons\HokutoConvert"
if (-not $OutZip) { $OutZip = Join-Path $root ("scratch/dist/failure_" + (Get-Date -Format "yyyyMMdd_HHmm") + ".zip") }
$stage = Join-Path $env:TEMP ("failure_" + (Get-Date -Format "yyyyMMdd_HHmm"))
New-Item -ItemType Directory -Path $stage -Force | Out-Null

# logs
Get-ChildItem -LiteralPath $RunDir -Filter "*_seat*_*.log" -File | ForEach-Object {
    Copy-Item -LiteralPath $_.FullName -Destination $stage
}
# settings.ini if present next to exe or in RunDir
foreach ($cand in @((Join-Path (Split-Path $ExePath) "settings.ini"), (Join-Path $RunDir "settings.ini"))) {
    if (Test-Path -LiteralPath $cand) { Copy-Item -LiteralPath $cand -Destination $stage; break }
}
# exe hash/version summary
$exeItem = Get-Item -LiteralPath $ExePath
$exeHash = (Get-FileHash -LiteralPath $ExePath -Algorithm SHA256).Hash
@"
exe=$ExePath
size=$($exeItem.Length)
sha256=$exeHash
lastwrite=$($exeItem.LastWriteTime)
"@ | Set-Content -LiteralPath (Join-Path $stage "exe_info.txt") -Encoding ASCII

# connection method + result evidence lines (concatenated summary)
$summary = @()
Get-ChildItem -LiteralPath $stage -Filter "*_seat*_err.log" -File | ForEach-Object {
    $summary += "### $($_.Name)"
    Select-String -Path $_.FullName -Pattern "\[nat\]|\[ggpo:event\]|\[online\]|\[gs-backend\]|battle entry|loop end" |
        ForEach-Object { $summary += $_.Line }
}
$summary | Set-Content -LiteralPath (Join-Path $stage "connection_summary.txt") -Encoding UTF8

if (Test-Path -LiteralPath $OutZip) { Remove-Item -LiteralPath $OutZip -Force }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($stage, $OutZip)
Write-Output ("collect_failure_logs: zip -> {0}" -f $OutZip)
Write-Output ("collect_failure_logs: items = {0}" -f (Get-ChildItem -LiteralPath $stage -File).Count)