<#
.SYNOPSIS
    Create (annotated) and push a visual checkpoint tag from a ledger entry.
.DESCRIPTION
    Tag names:
      battle -> checkpoint/recovery-battle-visual-YYYYMMDD
      demo   -> checkpoint/demo-visual-YYYYMMDD
    The annotated message records evidence slug, evidence dir, manifest
    sha256, exe sha256, route kind, gate verdict and capture frame list.
    A demo entry can never produce a recovery (battle) tag. Fails when
    the ledger entry is missing, its gate verdict is not PASS, or the tag
    already exists (no overwrite). -DryRun prints the tag name and full
    message without creating or pushing. Real runs create the tag at the
    entry's git_main_head commit and push it (unless -NoPush).
.PARAMETER Slug
    Ledger entry slug.
.PARAMETER Date
    Tag date suffix YYYYMMDD (default today).
.PARAMETER LedgerPath
    Ledger JSON (default docs/ai/checkpoints/ledger.json).
.LINK
    tools/run/checkpoint_register.ps1
    tools/run/checkpoint_verify.ps1
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Slug,
    [string]$Date = (Get-Date -Format "yyyyMMdd"),
    [string]$LedgerPath = "docs/ai/checkpoints/ledger.json",
    [switch]$DryRun,
    [switch]$NoPush
)
$ErrorActionPreference = "Stop"
if (-not [System.IO.Path]::IsPathRooted($LedgerPath)) { $LedgerPath = Join-Path (Get-Location).Path $LedgerPath }
function Fail([string]$msg) { Write-Output "checkpoint-tag: FAIL: $msg"; exit 1 }
if ($Date -notmatch '^\d{8}$') { Fail "date must be YYYYMMDD: $Date" }
if (-not (Test-Path -LiteralPath $LedgerPath)) { Fail "ledger missing: $LedgerPath" }
$ledger = Get-Content -LiteralPath $LedgerPath -Raw | ConvertFrom-Json
$entry = @($ledger.entries | Where-Object { $_.slug -eq $Slug }) | Select-Object -First 1
if (-not $entry) { Fail "ledger entry not found: $Slug" }
if ($entry.route_kind -eq "battle" -and $entry.gate_verdict -ne "PASS") { Fail "battle entry gate_verdict is $($entry.gate_verdict), not PASS" }
$tagName = if ($entry.route_kind -eq "battle") { "checkpoint/recovery-battle-visual-$Date" } else { "checkpoint/demo-visual-$Date" }
$message = @"
Visual checkpoint: $($entry.slug)
Route kind: $($entry.route_kind)
Evidence dir: $($entry.evidence_dir)
Manifest SHA256: $($entry.manifest_sha256)
Exe SHA256: $($entry.exe_sha256)
Gate verdict: $($entry.gate_verdict)
Capture frames: $($entry.capture_frames)
Summary result: $($entry.summary_result)
Registered at: $($entry.registered_at)
"@
if ($DryRun) {
    Write-Output "checkpoint-tag: DRY RUN tag=$tagName commit=$($entry.git_main_head)"
    Write-Output $message
    exit 0
}
$existing = git tag --list $tagName
if ($existing) { Fail "tag already exists: $tagName (no overwrite)" }
git tag -a $tagName -m $message $entry.git_main_head
if ($LASTEXITCODE -ne 0) { Fail "git tag failed (exit $LASTEXITCODE)" }
Write-Output "checkpoint-tag: created $tagName at $($entry.git_main_head)"
if (-not $NoPush) {
    git push origin $tagName
    if ($LASTEXITCODE -ne 0) { Fail "git push failed (exit $LASTEXITCODE)" }
    Write-Output "checkpoint-tag: pushed $tagName"
}
exit 0
