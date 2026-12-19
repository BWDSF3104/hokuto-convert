<#
.SYNOPSIS
    Per-arm run manifest writer (measurement-control item 3, 2026-12-19).
    Records one JSON file per A/B arm with the exact run conditions so arms are
    provably comparable: exe path + SHA256 + size, git commits (main + vendor
    nested), sorted PS2X_* env list, asset path + SHA256 + size, StateLoadAt,
    capture frames, start time, slug.
.DESCRIPTION
    Called by the A/B run scripts (docs/ai/tmp/candb_ab_run.ps1 etc.) right before
    delegating to tools/run/probe_battle_run.ps1, or standalone for retro records.
    Hashes are computed at call time (before any run modifies anything). The manifest
    is written to scratch/runs/<Slug>/run_manifest.json by default.
.PARAMETER Slug
    Arm slug (directory name under scratch/runs).
.PARAMETER ExePath
    Runner exe path (repo-relative or absolute).
.PARAMETER AssetPath
    State-load asset path (repo-relative or absolute).
.PARAMETER StateLoadAt
    Frame at which the asset is loaded.
.PARAMETER CaptureFrames
    Capture frame list as written to PS2X_ONLINE_CAPTURE_FRAMES.
.PARAMETER OutPath
    Optional explicit manifest path (default scratch/runs/<Slug>/run_manifest.json).
.LINK
    docs/ai/tasks/2026-12-18-dispatch-optimization-investigation.md (measurement control)
#>
param(
    [Parameter(Mandatory = $true)]
    [string]$Slug,
    [Parameter(Mandatory = $true)]
    [string]$ExePath,
    [string]$AssetPath = "",
    [string]$StateLoadAt = "",
    [string]$CaptureFrames = "",
    [string]$OutPath = ""
)
$ErrorActionPreference = "Stop"
$root = "S:\Documents\Kilo_Commons\HokutoConvert"
Set-Location $root

function Get-HashInfo([string]$p) {
    if (-not $p) { return $null }
    $full = if ([System.IO.Path]::IsPathRooted($p)) { $p } else { Join-Path $root $p }
    if (-not (Test-Path -LiteralPath $full)) { return $null }
    $item = Get-Item -LiteralPath $full
    return @{
        path    = $full
        sha256  = (Get-FileHash -LiteralPath $full -Algorithm SHA256).Hash
        size    = $item.Length
        mtime   = $item.LastWriteTime.ToString("o")
    }
}

function Get-GitHead([string]$dir) {
    if (-not (Test-Path -LiteralPath (Join-Path $dir ".git"))) { return "" }
    return (git -C $dir rev-parse HEAD 2>$null)
}

$envMap = @{}
foreach ($item in Get-ChildItem Env:) {
    if ($item.Name.StartsWith("PS2X_")) { $envMap[$item.Name] = $item.Value }
}

$manifest = [ordered]@{
    slug           = $Slug
    started_at     = (Get-Date).ToString("o")
    exe            = Get-HashInfo $ExePath
    asset          = Get-HashInfo $AssetPath
    state_load_at  = $StateLoadAt
    capture_frames = $CaptureFrames
    env            = ($envMap.GetEnumerator() | Sort-Object Name | ForEach-Object { @{ name = $_.Key; value = $_.Value } })
    git_main_head  = Get-GitHead $root
    git_vendor_head = Get-GitHead (Join-Path $root "scratch/vendor_unified/PS2Recomp")
}

if (-not $OutPath) {
    $OutPath = Join-Path $root "scratch/runs/$Slug/run_manifest.json"
}
$dir = Split-Path -Parent $OutPath
if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
$manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $OutPath -Encoding utf8
Write-Output "arm-run-manifest: wrote $OutPath (exe sha256=$(if ($manifest.exe) { $manifest.exe.sha256 } else { 'n/a' }))"
exit 0