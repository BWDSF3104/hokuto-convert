# launch_runner.ps1 — Canonical generic runner launcher for the project.
#
# Launches a runner executable (e.g. ps2EntryRunner) with caller-supplied
# arguments, environment, bounded wait, and log redirection, then propagates the
# runner exit code. Use it as the run phase of the unified heavy-run script
# (Common_Operations\scripts\heavy_build_run.ps1) or standalone.
#
# All run-specific content (exe path, arguments, environment — including any
# session configuration — timeout, log names) is passed as parameters; nothing
# run-specific is baked into this tool.
#
# Exit codes:
#   0             runner completed with exit code 0
#   <runner code> runner exited non-zero (propagated verbatim)
#   2             bounded wait expired; the runner is still running (PID printed,
#                 NOT killed — stop it manually if needed)
#
# Logs: <LogDirectory>\<LogPrefix>_out.log / <LogPrefix>_err.log
#       (default LogDirectory = <project root>\scratch).
# Environment: -EnvironmentJson is a JSON object of environment variables
#       (e.g. '{"KEY":"value"}'); each entry is set in this process before launch
#       so the child inherits it (values are cast to string). JSON is used because
#       hashtable arguments cannot cross the native command-line boundary (they
#       stringify and fail parameter binding in the child process).
# English comments per the global rule; Windows PowerShell 5.1 compatible.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$ExePath,
    [string]$Arguments = "",
    [string]$EnvironmentJson = "",
    [Parameter(Mandatory = $true)]
    [int]$TimeoutMs,
    [Parameter(Mandatory = $true)]
    [string]$LogPrefix,
    [string]$WorkingDirectory = "",
    [string]$LogDirectory = ""
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

function Resolve-ProjectPath {
    param([string]$Path)
    if ($Path -match '^[A-Za-z]:[\\/]') { return $Path }
    return (Join-Path $ProjectRoot $Path)
}

$exe = Resolve-ProjectPath $ExePath
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    throw "runner exe not found: $exe (build it first or pass -ExePath)"
}
if ($WorkingDirectory) { $wd = Resolve-ProjectPath $WorkingDirectory } else { $wd = $ProjectRoot }
if (-not (Test-Path -LiteralPath $wd -PathType Container)) {
    throw "working directory not found: $wd"
}
if ($LogDirectory) { $logDir = Resolve-ProjectPath $LogDirectory } else { $logDir = Join-Path $ProjectRoot "scratch" }
if (-not (Test-Path -LiteralPath $logDir)) {
    New-Item -ItemType Directory -Path $logDir -Force | Out-Null
}

$outLog = Join-Path $logDir "${LogPrefix}_out.log"
$errLog = Join-Path $logDir "${LogPrefix}_err.log"

if ($EnvironmentJson) {
    $envTable = $EnvironmentJson | ConvertFrom-Json
    foreach ($prop in $envTable.PSObject.Properties) {
        Set-Item -Path ("Env:" + $prop.Name) -Value ([string]$prop.Value)
    }
}

"launch-runner start exe=$exe args=$Arguments timeout=${TimeoutMs}ms prefix=$LogPrefix wd=$wd"
if ($Arguments) {
    $p = Start-Process -FilePath $exe -ArgumentList $Arguments -WorkingDirectory $wd -RedirectStandardOutput $outLog -RedirectStandardError $errLog -PassThru -NoNewWindow
} else {
    $p = Start-Process -FilePath $exe -WorkingDirectory $wd -RedirectStandardOutput $outLog -RedirectStandardError $errLog -PassThru -NoNewWindow
}
$exited = $p.WaitForExit($TimeoutMs)
if (-not $exited) {
    "launch-runner timeout: pid=$($p.Id) still running after ${TimeoutMs}ms (not killed; stop manually)"
    exit 2
}
"launch-runner exit=$($p.ExitCode) out=$outLog err=$errLog"
exit $p.ExitCode