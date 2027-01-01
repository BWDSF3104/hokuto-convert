<#
.SYNOPSIS
    Canonical generic runner launcher: start a runner exe, bounded wait, propagate exit code.
.DESCRIPTION
    Launches a runner executable (e.g. ps2EntryRunner) with caller-supplied
    arguments, environment, bounded wait, and log redirection, then propagates
    the runner exit code (0 = success; non-zero = failure; no pre-specified
    success markers). Use it as the run phase of the unified heavy-run script
    (Common_Operations\scripts\heavy_build_run.ps1) or standalone.

    This is a canonical generic tool, not a per-run wrapper. Standalone use is
    supported. For local job submission, use tools/run/launch_job.ps1 with this
    script under tools/; do not use a docs/ai/tmp runner wrapper.

    All run-specific content (exe path, arguments, environment, timeout, log
    names) is passed as parameters; nothing run-specific is baked in.

    Result reporting (unified contract: Common_Operations
    docs/ai/decisions/2026-12-10-job-result-wording-contract.md): one
    machine-readable summary line per run:
      launch-runner: operation=run result=<success|failure> exit=<N>
        artifact=<err.log>|<out.log> [mtime|size per log] [fail_at=...]
    Artifacts are the runner logs this tool itself creates (generic, no caller
    pre-specification). One report is enough: exit code, artifacts, and failure
    location are all in the summary line.
.PARAMETER ExePath
    Runner executable (absolute, or project-root-relative). Required.
.PARAMETER Arguments
    Argument string passed to the runner (single string, as-is).
.PARAMETER EnvironmentJson
    JSON object of environment variables (e.g. '{"KEY":"value"}'); each entry
    is set before launch so the child inherits it. The ONLY environment form
    (hashtable literals cannot cross the native command-line boundary).
.PARAMETER EnvironmentJsonFile
    Path to a JSON object of environment variables. Alternative to EnvironmentJson
    for long command lines. The two options are mutually exclusive.
.PARAMETER NoNtfy
    Optional compatibility flag. Runner-start ntfy is off by default; this
    generic launcher does not send one. Job monitoring is unaffected.
.PARAMETER TimeoutMs
    Bounded wait in milliseconds. Required; no implicit default (a hidden cap
    would silently truncate long runs). On timeout the runner is KILLED (no
    longer orphaned) and the run is reported as a timeout failure; set
    TimeoutMs above the expected run time for long runs.
.PARAMETER LogPrefix
    Log file name prefix: <LogPrefix>_out.log / <LogPrefix>_err.log. Required.
.PARAMETER WorkingDirectory
    Runner working directory (absolute or root-relative). Default: project root.
.PARAMETER LogDirectory
    Log directory (absolute or root-relative). Default: <project root>\scratch.
.PARAMETER Help
    Print this help and exit.
.EXAMPLE
    pwsh -NoProfile -File launch_runner.ps1 -ExePath scratch\build\x\runner.exe `
      -Arguments "data.elf" -EnvironmentJson '{"MODE":"session"}' -TimeoutMs 780000 `
      -LogPrefix myrun_seat1
.LINK
    docs/ai/decisions/2026-12-10-job-result-wording-contract.md
#>
[CmdletBinding()]
param(
    [ValidateNotNullOrEmpty()]
    [string]$ExePath = "",
    [string]$Arguments = "",
    [string]$EnvironmentJson = "",
    [string]$EnvironmentJsonFile = "",
    [switch]$NoNtfy,
    [int]$TimeoutMs = 0,
    [ValidateNotNullOrEmpty()]
    [string]$LogPrefix = "",
    [string]$WorkingDirectory = "",
    [string]$LogDirectory = "",
    [switch]$Help
)

if ($Help) { Get-Help $PSCommandPath; exit 0 }

# Top-of-script misuse checks (things validation attributes cannot catch):
# clear error + help + immediate exit; never proceed with wrong usage.
# Required parameters are checked here instead of via [Parameter(Mandatory)]
# so that -Help works without them and every miss reports usage + help.
foreach ($required in @("ExePath", "LogPrefix")) {
    if ([string]::IsNullOrWhiteSpace((Get-Variable -Name $required -ValueOnly))) {
        Write-Output "launch-runner: misuse: -$required is required"
        Get-Help $PSCommandPath
        exit 1
    }
}
if ($TimeoutMs -le 0 -or $TimeoutMs -gt 86400000) {
    Write-Output "launch-runner: misuse: -TimeoutMs must be between 1 and 86400000 (got $TimeoutMs)"
    Get-Help $PSCommandPath
    exit 1
}
if ($EnvironmentJson -and $EnvironmentJsonFile) {
    Write-Output "launch-runner: misuse: -EnvironmentJson and -EnvironmentJsonFile are mutually exclusive"
    Get-Help $PSCommandPath
    exit 1
}
if ($EnvironmentJson) {
    $envProbe = $null
    try { $envProbe = $EnvironmentJson | ConvertFrom-Json } catch { $envProbe = $null }
    if ($null -eq $envProbe) {
        Write-Output "launch-runner: misuse: -EnvironmentJson is not valid JSON: $EnvironmentJson"
        Get-Help $PSCommandPath
        exit 1
    }
}

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)

function Resolve-ProjectPath {
    param([string]$Path)
    if ($Path -match '^[A-Za-z]:[\\/]') { return $Path }
    return (Join-Path $ProjectRoot $Path)
}

if ($EnvironmentJsonFile) {
    $envFile = Resolve-ProjectPath $EnvironmentJsonFile
    if (-not (Test-Path -LiteralPath $envFile -PathType Leaf)) {
        Write-Output "launch-runner: misuse: environment JSON file not found: $envFile"
        Get-Help $PSCommandPath
        exit 1
    }
    $envProbe = $null
    try {
        $EnvironmentJson = [System.IO.File]::ReadAllText($envFile, [System.Text.Encoding]::UTF8)
        $envProbe = $EnvironmentJson | ConvertFrom-Json
    } catch {
        $envProbe = $null
    }
    if ($null -eq $envProbe) {
        Write-Output "launch-runner: misuse: -EnvironmentJsonFile is not valid JSON: $envFile"
        Get-Help $PSCommandPath
        exit 1
    }
}

# Generic artifact report: the runner logs this tool creates (no caller
# pre-specification), with mtime and size for the summary line.
function Get-RunArtifacts {
    param([string[]]$Paths)
    @($Paths | ForEach-Object {
        if (Test-Path -LiteralPath $_ -PathType Leaf) {
            $item = Get-Item -LiteralPath $_
            "$($item.FullName)|mtime=$($item.LastWriteTime.ToString('yyyy-MM-ddTHH:mm:ss'))|size=$($item.Length)"
        } else {
            "$_|missing"
        }
    })
}

$exe = Resolve-ProjectPath $ExePath
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) {
    Write-Output "launch-runner: misuse: runner exe not found: $exe (build it first or pass -ExePath)"
    Get-Help $PSCommandPath
    exit 1
}
if ($WorkingDirectory) { $wd = Resolve-ProjectPath $WorkingDirectory } else { $wd = $ProjectRoot }
if (-not (Test-Path -LiteralPath $wd -PathType Container)) {
    Write-Output "launch-runner: misuse: working directory not found: $wd"
    Get-Help $PSCommandPath
    exit 1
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
    $p = Start-Process -FilePath $exe -ArgumentList $Arguments -WorkingDirectory $wd -RedirectStandardOutput $outLog -RedirectStandardError $errLog -PassThru -WindowStyle Hidden
} else {
    $p = Start-Process -FilePath $exe -WorkingDirectory $wd -RedirectStandardOutput $outLog -RedirectStandardError $errLog -PassThru -WindowStyle Hidden
}
try { $null = $p.Handle } catch { }
$exited = $p.WaitForExit($TimeoutMs)
if (-not $exited) {
    # Enforce the timeout: kill the runner instead of orphaning it. The old
    # behavior left the process running ("stop manually"), so it outlived the
    # cap, background_build tracked the orphan until it exited, and the run
    # could even finish later while already reported as a timeout failure
    # (false negative). Kill, then wait so the redirected log handles close and
    # the artifacts below reflect the final on-disk state.
    try { $p.Kill() } catch { }
    try { $p.WaitForExit() } catch { }
}
# Artifacts are read AFTER the wait/kill: reading before reports the pre-run
# (empty/stub) log sizes in the summary line (observed 2026-12-10 iso3: err
# size=0 / out size=22 while the runner was still booting).
$artifacts = (Get-RunArtifacts -Paths @($errLog, $outLog)) -join '; '
if (-not $exited) {
    "launch-runner: operation=run result=failure exit=2 fail_at=timeout pid=$($p.Id) artifact=$artifacts"
    "launch-runner timeout: pid=$($p.Id) killed after ${TimeoutMs}ms"
    exit 2
}
# ExitCode can be null after WaitForExit($TimeoutMs) when output is redirected:
# -RedirectStandardOutput/Error drain asynchronously, and the no-arg
# WaitForExit() is what caches the exit code (observed 2026-12-15 lan5_seat2: a
# success run reported "exit=" empty -> exit $null -> 0, mislabeling success as
# failure and masking real failures). On the success path the process has exited,
# so the no-arg call returns immediately; the timeout path already waited after
# the Kill above, so this flush is a no-op there.
try { $p.WaitForExit() } catch { }
$code = $p.ExitCode
if ($null -eq $code) {
    "launch-runner: operation=run result=failure exit=unknown fail_at=exitcode artifact=$artifacts"
    "launch-runner exit=unknown out=$outLog err=$errLog"
    exit 1
}
if ($code -eq 0) {
    "launch-runner: operation=run result=success exit=0 artifact=$artifacts"
} else {
    "launch-runner: operation=run result=failure exit=$code fail_at=runner artifact=$artifacts"
}
"launch-runner exit=$code out=$outLog err=$errLog"
exit $code