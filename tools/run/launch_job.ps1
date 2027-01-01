<#
.SYNOPSIS
    Single launch entry for local jobs: preflight validation, then
    background_build.ps1 start. Replaces direct background_build calls.
.DESCRIPTION
    Preflight (fail-fast, no C++ pre-compilation):
    1. The inner script must exist, live under tools/ (never
       docs/ai/tmp/), and parse cleanly. The canonical
       tools/run/launch_runner.ps1 is a valid inner script; no per-run tmp
       wrapper is needed.
      2. Workdir and command path length < 260.
      3. -RequiredFiles must exist.
      4. -EvidenceSlug, when given, must be unused in both evidence/
         and scratch/evidence/ (no overwrite / no mixing).
      5. When -SourceDir/-BuildDir are given, tools/build/prelaunch_check.ps1
         runs (path length, required files, build env, source list,
         script parse, generated/hand-written same-commit) and any
         failure aborts the launch.
      6. When -Kind build, cmake and vcvars64.bat must exist.
    On success the job is started with background_build.ps1 start and
    control returns immediately. -DryRun validates only.
    Remote (.114) jobs still go through background_build_remote.ps1;
    this entry covers .104-local builds and runs.
.PARAMETER Slug
    background_build job slug.
.PARAMETER Script
    Inner script, repo-relative, under tools/ (e.g. tools/run/online_battle_start.ps1).
.PARAMETER ScriptArguments
    Arguments passed to the inner script (string[]).
.PARAMETER Kind
    build or run (build adds cmake/vcvars preflight).
.PARAMETER DryRun
    Validate only; do not start anything.
.PARAMETER NotifyUser
    Explicitly enable runner-start Priority 3 user notification in an inner
    script that declares -NotifyUser (or compatible -Ntfy). Default is off.
.PARAMETER Ntfy
    Deprecated alias for -NotifyUser; compatibility only.
.PARAMETER NoNtfy
    Optional compatibility flag; not required. It does not affect job
    started/finished monitoring notifications. If a positive notification flag
    and NoNtfy are both supplied, NoNtfy wins.
.LINK
    tools/build/prelaunch_check.ps1
    docs/ai/rules/script-management-and-prelaunch-check.md
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Slug,
    [Parameter(Mandatory = $true)][string]$Script,
    [string[]]$ScriptArguments = @(),
    [ValidateSet("build", "run")][string]$Kind = "run",
    [string]$Workdir = "",
    [string[]]$RequiredFiles = @(),
    [string]$EvidenceSlug = "",
    [string]$SourceDir = "",
    [string]$BuildDir = "",
    [string[]]$ScriptPaths = @(),
    [switch]$NeedNinja,
    [switch]$DryRun,
    [switch]$NotifyUser,
    [switch]$Ntfy,
    [switch]$NoNtfy
)
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
if (-not $Workdir) { $Workdir = $root }
$refreshScript = Join-Path $root 'tools\run\refresh_artifact_index.ps1'
if (-not (Test-Path -LiteralPath $refreshScript -PathType Leaf)) {
    Write-Output "launch-job: FAIL: artifact index refresh script missing: $refreshScript"
    exit 2
}
function Fail([string]$msg) {
    # Record every rejected launch attempt (bypass/preflight evidence).
    try {
        $record = [ordered]@{ at = (Get-Date).ToString("o"); slug = $Slug; script = $Script; kind = $Kind; reason = $msg } | ConvertTo-Json -Compress
        Add-Content -LiteralPath (Join-Path $root "docs\ai\launch-attempts.jsonl") -Value $record -Encoding utf8
    } catch { }
    Write-Output "launch-job: FAIL: $msg"; exit 2
}

# 1. Inner script: tools/ only, exists, parses.
if ($Script -match '^(?i)docs[\\/]ai[\\/]tmp[\\/]') { Fail "inner script must not live in docs/ai/tmp/: $Script" }
$scriptFull = if ([System.IO.Path]::IsPathRooted($Script)) { $Script } else { Join-Path $root $Script }
$toolsPrefix = (Join-Path $root "tools") + [System.IO.Path]::DirectorySeparatorChar
if (-not $scriptFull.StartsWith($toolsPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
    Fail "inner script must be under tools/: $Script"
}
if (-not (Test-Path -LiteralPath $scriptFull -PathType Leaf)) { Fail "inner script missing: $scriptFull" }
$tokens = $null; $parseErrors = $null
$ast = [System.Management.Automation.Language.Parser]::ParseFile($scriptFull, [ref]$tokens, [ref]$parseErrors)
if ($parseErrors.Count -gt 0) { Fail "inner script parse error: $($parseErrors[0].Message)" }
$innerSupportsNotifyUser = $false
$innerSupportsNtfy = $false
$innerSupportsNoNtfy = $false
if ($ast.ParamBlock) {
    $innerSupportsNotifyUser = $ast.ParamBlock.FindAll({
        param($node)
        $node -is [System.Management.Automation.Language.ParameterAst] -and
            $node.Name.VariablePath.UserPath -ieq 'NotifyUser'
    }, $true).Count -gt 0
    $innerSupportsNtfy = $ast.ParamBlock.FindAll({
        param($node)
        $node -is [System.Management.Automation.Language.ParameterAst] -and
            $node.Name.VariablePath.UserPath -ieq 'Ntfy'
    }, $true).Count -gt 0
    $innerSupportsNoNtfy = $ast.ParamBlock.FindAll({
        param($node)
        $node -is [System.Management.Automation.Language.ParameterAst] -and
            $node.Name.VariablePath.UserPath -ieq 'NoNtfy'
    }, $true).Count -gt 0
}

# 2. Path length.
if ($Workdir.Length -ge 260) { Fail "workdir path length >= 260: $Workdir" }
$innerArguments = @($ScriptArguments)
if ($NoNtfy -and $innerSupportsNoNtfy) { $innerArguments += '-NoNtfy' }
if (($NotifyUser -or $Ntfy) -and -not $NoNtfy) {
    if (-not $innerSupportsNotifyUser -and -not $innerSupportsNtfy) {
        Fail "inner script does not declare -NotifyUser or compatible -Ntfy: $Script"
    }
    if ($innerSupportsNotifyUser) { $innerArguments += '-NotifyUser' }
    else { $innerArguments += '-Ntfy' }
}
$commandLine = "pwsh -NoProfile -File $Script $($innerArguments -join ' ')"
if ($commandLine.Length -ge 260) { Fail "command line length >= 260: $commandLine" }

# 3. Required files.
foreach ($rel in $RequiredFiles) {
    $p = if ([System.IO.Path]::IsPathRooted($rel)) { $rel } else { Join-Path $root $rel }
    if (-not (Test-Path -LiteralPath $p)) { Fail "required file missing: $rel" }
}

# 4. Evidence slug unused (both roots).
if ($EvidenceSlug) {
    foreach ($base in @("evidence", "scratch\evidence")) {
        $candidate = Join-Path $root (Join-Path $base $EvidenceSlug)
        if (Test-Path -LiteralPath $candidate) { Fail "evidence slug already used: $EvidenceSlug ($candidate)" }
    }
}

# 5. Build preflight.
if ($Kind -eq "build") {
    if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) { Fail "cmake not found on PATH" }
    $vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
    if (-not (Test-Path -LiteralPath $vcvars)) { Fail "vcvars64.bat not found: $vcvars" }
    if ($NeedNinja -and -not (Get-Command ninja -ErrorAction SilentlyContinue)) { Fail "ninja not found on PATH" }
}
if ($SourceDir -and $BuildDir) {
    $plArgs = @("-NoProfile", "-File", (Join-Path $root "tools\build\prelaunch_check.ps1"),
        "-SourceDir", $SourceDir, "-BuildDir", $BuildDir)
    if ($ScriptPaths.Count -gt 0) { $plArgs += @("-ScriptPaths") + $ScriptPaths }
    if ($NeedNinja) { $plArgs += "-NeedNinja" }
    & pwsh @plArgs
    if ($LASTEXITCODE -ne 0) { Fail "prelaunch_check failed (exit $LASTEXITCODE)" }
}

if ($DryRun) {
    Write-Output "launch-job: DRY RUN PASS slug=$Slug script=$Script kind=$Kind evidence=$EvidenceSlug"
    exit 0
}

$bgBuild = "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1"
if (-not (Test-Path -LiteralPath $bgBuild)) { Fail "background_build.ps1 not found: $bgBuild" }
$bgArgs = @('start', $Slug, '-Command', $commandLine, '-Workdir', $Workdir, '-OutputDir', 'scratch', '-IndexRoot', $root)
if ($EvidenceSlug) { $bgArgs += @('-EvidenceSlug', $EvidenceSlug) }
& pwsh -NoProfile -File $bgBuild @bgArgs
exit $LASTEXITCODE
