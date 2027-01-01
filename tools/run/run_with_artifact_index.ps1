<#
.SYNOPSIS
    Run an inner tools/ script, then regenerate the bounded artifact index.
.DESCRIPTION
    The inner script runs in a separate pwsh process. Its exit code is preserved
    after a successful index refresh. An index refresh failure is reported and
    becomes the wrapper exit code. This allows evidence finalization and job
    completion paths to refresh the index without editing existing evidence.
.PARAMETER Script
    Inner script path under the project tools/ directory.
.PARAMETER ScriptArguments
    Arguments passed to the inner script.
.PARAMETER Root
    Project root. Defaults to the parent of tools/.
.PARAMETER IndexScript
    Optional artifact_index.py path, primarily for isolated tests.
.PARAMETER Help
    Show help without running the inner script.
.EXAMPLE
    pwsh -NoProfile -File tools/run/run_with_artifact_index.ps1 -Script tools/run/ggpo_battle_evidence_run.ps1 -ScriptArguments @('-Finalize','-Slug','example','-Judgment','normal')
#>
[CmdletBinding()]
param(
    [string]$Script = "",
    [string[]]$ScriptArguments = @(),
    [string]$Root = "",
    [string]$IndexScript = "",
    [string]$EvidenceDir = "",
    [string]$EvidenceRoot = "",
    [string]$EvidenceSlug = "",
    [switch]$Help
)

if ($Help) { Get-Help $PSCommandPath; exit 0 }
if ([string]::IsNullOrWhiteSpace($Script)) {
    Write-Output "artifact-index-wrapper: -Script is required"
    Get-Help $PSCommandPath
    exit 2
}
$ErrorActionPreference = "Stop"
$defaultRoot = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
$root = if ($Root) {
    if ([System.IO.Path]::IsPathRooted($Root)) { $Root } else { Join-Path (Get-Location).Path $Root }
} else { $defaultRoot }
$scriptFull = if ([System.IO.Path]::IsPathRooted($Script)) { $Script } else { Join-Path $root $Script }
$toolsPrefix = (Join-Path $root "tools") + [System.IO.Path]::DirectorySeparatorChar
if (-not $scriptFull.StartsWith($toolsPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
    Write-Output "artifact-index-wrapper: inner script must be under tools/: $scriptFull"
    exit 2
}
if (-not (Test-Path -LiteralPath $scriptFull -PathType Leaf)) {
    Write-Output "artifact-index-wrapper: inner script missing: $scriptFull"
    exit 2
}
$indexFull = if ($IndexScript) {
    if ([System.IO.Path]::IsPathRooted($IndexScript)) { $IndexScript } else { Join-Path $root $IndexScript }
} else { Join-Path $root "tools\analysis\artifact_index.py" }
if (-not (Test-Path -LiteralPath $indexFull -PathType Leaf)) {
    Write-Output "artifact-index-wrapper: index script missing: $indexFull"
    exit 2
}
if ($EvidenceRoot -and -not $EvidenceSlug) {
    Write-Output "artifact-index-wrapper: -EvidenceSlug is required with -EvidenceRoot"
    exit 2
}
$pwshExe = (Get-Process -Id $PID).Path
& $pwshExe -NoProfile -File $scriptFull @ScriptArguments
$runExit = $LASTEXITCODE
$refreshFull = Join-Path $PSScriptRoot "refresh_artifact_index.ps1"
if (-not (Test-Path -LiteralPath $refreshFull -PathType Leaf)) {
    Write-Output "artifact-index-wrapper: refresh script missing: $refreshFull"
    exit 2
}
$evidenceSource = ""
if ($EvidenceDir) {
    $evidenceSource = if ([System.IO.Path]::IsPathRooted($EvidenceDir)) { $EvidenceDir } else { Join-Path $root $EvidenceDir }
} elseif ($EvidenceRoot -and $EvidenceSlug) {
    $evidenceRootFull = if ([System.IO.Path]::IsPathRooted($EvidenceRoot)) { $EvidenceRoot } else { Join-Path $root $EvidenceRoot }
    $evidenceSource = Join-Path $evidenceRootFull $EvidenceSlug
} elseif ($EvidenceSlug) {
    $evidenceSource = Join-Path $root (Join-Path "evidence" $EvidenceSlug)
}
$refreshArgs = @("-NoProfile", "-File", $refreshFull, "-Root", $root, "-IndexScript", $indexFull)
if ($evidenceSource) { $refreshArgs += @("-EvidenceDir", $evidenceSource) }
if ($EvidenceSlug) { $refreshArgs += @("-EvidenceSlug", $EvidenceSlug) }
& $pwshExe @refreshArgs
$indexExit = $LASTEXITCODE
if ($indexExit -ne 0) {
    Write-Output "artifact-index-wrapper: index refresh failed exit=$indexExit"
    exit $indexExit
}
Write-Output "artifact-index-wrapper: refreshed root=$root inner_exit=$runExit"
exit $runExit
