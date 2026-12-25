<#
.SYNOPSIS
    Register a visual-confirmation checkpoint into the ledger.
.DESCRIPTION
    Appends one entry to docs/ai/checkpoints/ledger.json (default) with the
    evidence slug, route kind, run_id, binding_hash, manifest/exe/gate
    hashes, git commits and per-capture hashes. Battle entries require a
    run_binding.json whose binding_hash recomputes and whose run_id matches
    the manifest (design v6 condition 4). When the manifest lists generated_parts, those
    files are archived into <EvidenceDir>/archive/generated/ (new only,
    no overwrite) so the checkpoint can be restored from the archive,
    not from tags/hashes alone.

    Route kind is NOT self-declared: it is derived from runner metadata
    (session established per seat, [ggpo:rollback] lines, loop-end
    inBattle=1, battle capture >6501) and compared with -RouteKind when
    given. Mismatch fails. Demo requires manifest.route=demo and no
    GGPO session evidence. Refuses (exit 1) when manifest.json /
    run_summary.json / gate_result.json is missing, gate verdict is not
    PASS, or slug/evidence dir is already registered.
.PARAMETER EvidenceDir
    Evidence directory containing manifest.json, run_summary.json,
    gate_result.json and seat*/capture_*.png.
.PARAMETER RouteKind
    Optional expected route (battle or demo). When omitted, the derived
    route is recorded. When given and different from the derived route,
    registration fails.
.LINK
    tools/run/visual_gate_check.ps1
    tools/run/checkpoint_verify.ps1
    tools/run/checkpoint_tag.ps1
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$EvidenceDir,
    [ValidateSet("battle", "demo")][string]$RouteKind = "",
    [string]$LedgerPath = "docs/ai/checkpoints/ledger.json",
    [string]$GeneratedDir = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated",
    [string]$RegisterPath = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/register_functions.cpp",
    [switch]$DryRun
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "binding_util.ps1")
if (-not [System.IO.Path]::IsPathRooted($EvidenceDir)) { $EvidenceDir = Join-Path (Get-Location).Path $EvidenceDir }
if (-not [System.IO.Path]::IsPathRooted($LedgerPath)) { $LedgerPath = Join-Path (Get-Location).Path $LedgerPath }
function Fail([string]$msg) { Write-Output "checkpoint-register: FAIL: $msg"; exit 1 }

foreach ($f in @("manifest.json", "run_summary.json")) {
    if (-not (Test-Path -LiteralPath (Join-Path $EvidenceDir $f))) { Fail "evidence missing ${f}: $EvidenceDir" }
}
$manifest = Get-Content -LiteralPath (Join-Path $EvidenceDir "manifest.json") -Raw | ConvertFrom-Json
$summary = Get-Content -LiteralPath (Join-Path $EvidenceDir "run_summary.json") -Raw | ConvertFrom-Json
$gate = $null
$gatePath = Join-Path $EvidenceDir "gate_result.json"
if (Test-Path -LiteralPath $gatePath) {
    $gate = Get-Content -LiteralPath $gatePath -Raw | ConvertFrom-Json
}

# ---- derive route kind from runner metadata (not self-declared) ----
$manifestRoute = $null
if ($manifest.PSObject.Properties.Name -contains "route") { $manifestRoute = [string]$manifest.route }
$frames = @()
if ($manifest.capture_frames) { $frames = @($manifest.capture_frames -split "," | ForEach-Object { [int]$_.Trim() }) }
$sessionSeats = 0; $rollbackTotal = 0; $inBattle = $false
foreach ($seat in @($summary.seats)) {
    if ([int]$seat.session_established -ge 1) { $sessionSeats++ }
    $rollbackTotal += [int]$seat.rollback_lines
    $errLog = Join-Path $EvidenceDir "seat$($seat.seat)_err.log"
    if ((Test-Path -LiteralPath $errLog) -and (Select-String -Path $errLog -Pattern "\[online\] loop end frames=\d+ inBattle=1" -ErrorAction SilentlyContinue)) {
        $inBattle = $true
    }
}
$derivedRoute = $null
if ($sessionSeats -ge 2 -and $rollbackTotal -ge 1 -and $inBattle -and ($frames | Where-Object { $_ -gt 6501 })) {
    $derivedRoute = "battle"
} elseif ($manifestRoute -eq "demo" -and $sessionSeats -eq 0 -and $rollbackTotal -eq 0) {
    $derivedRoute = "demo"
}
if (-not $derivedRoute) {
    Fail "route kind cannot be derived from runner metadata (session_seats=$sessionSeats rollback=$rollbackTotal inBattle=$inBattle battle_capture=$(($frames | Where-Object { $_ -gt 6501 }).Count) manifest_route=$manifestRoute)"
}
if ($RouteKind -and $RouteKind -ne $derivedRoute) {
    Fail "requested route_kind=$RouteKind does not match metadata-derived route=$derivedRoute"
}
$RouteKind = $derivedRoute
# Battle checkpoints require a PASS gate; demo checkpoints are recorded
# as demo only (no recovery tag) and do not require the battle gate.
if ($RouteKind -eq "battle") {
    if (-not $gate) { Fail "battle checkpoint requires gate_result.json (run visual_gate_check.ps1 first)" }
    if ($gate.verdict -ne "PASS") { Fail "gate_result verdict is $($gate.verdict), not PASS" }
    if (-not (Test-Path -LiteralPath (Join-Path $EvidenceDir "visual_selection.json"))) { Fail "battle checkpoint requires visual_selection.json (run visual_gate_check.ps1 first)" }
    $binding = Test-BindingFile $EvidenceDir
    if (-not $binding) { Fail "run_binding.json missing or binding_hash recomputation mismatch" }
    $manifestRunId = if ($manifest.PSObject.Properties.Name -contains "run_id") { [string]$manifest.run_id } else { "" }
    $summaryRunId = if ($summary.PSObject.Properties.Name -contains "run_id") { [string]$summary.run_id } else { "" }
    if ([string]::IsNullOrWhiteSpace($manifestRunId) -or $binding.run_id -ne $manifestRunId -or ($summaryRunId -and $summaryRunId -ne $manifestRunId)) {
        Fail "run_id mismatch: manifest=$manifestRunId summary=$summaryRunId binding=$($binding.run_id)"
    }
    $runIdToRecord = $manifestRunId
    $bindingHashToRecord = [string]$binding.binding_hash
} else {
    $runIdToRecord = if ($manifest.PSObject.Properties.Name -contains "run_id") { [string]$manifest.run_id } else { "" }
    $bindingHashToRecord = ""
}

$slug = if ($manifest.slug) { [string]$manifest.slug } else { Split-Path $EvidenceDir -Leaf }
$entry = [ordered]@{
    slug = $slug
    route_kind = $RouteKind
    run_id = $runIdToRecord
    binding_hash = $bindingHashToRecord
    evidence_dir = $EvidenceDir
    registered_at = (Get-Date).ToString("o")
    gate_verdict = if ($gate) { $gate.verdict } else { "n/a-demo" }
    gate_result_sha256 = if ($gate) { (Get-FileHash -LiteralPath $gatePath -Algorithm SHA256).Hash } else { "" }
    manifest_sha256 = (Get-FileHash -LiteralPath (Join-Path $EvidenceDir "manifest.json") -Algorithm SHA256).Hash
    exe_sha256 = [string]$manifest.exe.sha256
    git_main_head = [string]$manifest.git_main_head
    git_vendor_head = [string]$manifest.git_vendor_head
    capture_frames = [string]$manifest.capture_frames
    summary_result = [string]$summary.result
    generated_archive = $null
    captures = [ordered]@{}
}
foreach ($seat in @($summary.seats)) {
    $byName = [ordered]@{}
    foreach ($cap in @($seat.captures)) { $byName[$cap.name] = $cap.sha256 }
    $entry.captures["seat$($seat.seat)"] = $byName
}

# ---- archive generated parts (restore from archive, not hashes alone) ----
$genParts = if ($manifest.PSObject.Properties.Name -contains "generated_parts") { @($manifest.generated_parts | Where-Object { $_ }) } else { @() }
if ($genParts.Count -gt 0) {
    $archiveDir = Join-Path $EvidenceDir "archive\generated"
    if (-not $DryRun) {
        if (Test-Path -LiteralPath $archiveDir) { Fail "generated archive already exists (no overwrite): $archiveDir" }
        New-Item -ItemType Directory -Path $archiveDir -Force | Out-Null
        $genRoot = if ([System.IO.Path]::IsPathRooted($GeneratedDir)) { $GeneratedDir } else { Join-Path (Get-Location).Path $GeneratedDir }
        foreach ($part in $genParts) {
            $src = Join-Path $genRoot $part.name
            if (-not (Test-Path -LiteralPath $src)) { Fail "generated part not found for archive: $($part.name) in $genRoot" }
            if ((Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash -ne $part.sha256) {
                Fail "generated part hash mismatch at archive time: $($part.name) (live tree moved on; archive from the run-time source instead)"
            }
            Copy-Item -LiteralPath $src -Destination (Join-Path $archiveDir $part.name)
        }
        $registerSrc = if ([System.IO.Path]::IsPathRooted($RegisterPath)) { $RegisterPath } else { Join-Path (Get-Location).Path $RegisterPath }
        if (Test-Path -LiteralPath $registerSrc) { Copy-Item -LiteralPath $registerSrc -Destination (Join-Path $archiveDir "register_functions.cpp") }
    }
    $entry.generated_archive = $archiveDir
}

if ($DryRun) {
    Write-Output "checkpoint-register: DRY RUN - would append:"
    $entry | ConvertTo-Json -Depth 6
    exit 0
}

$ledger = $null
if (Test-Path -LiteralPath $LedgerPath) {
    $ledger = Get-Content -LiteralPath $LedgerPath -Raw | ConvertFrom-Json
} else {
    $ledger = [ordered]@{ version = 1; description = "Visual checkpoint ledger."; entries = @() }
}
foreach ($existing in @($ledger.entries)) {
    if ($existing.slug -eq $slug) { Fail "slug already registered: $slug" }
    if ($existing.evidence_dir -eq $EvidenceDir) { Fail "evidence dir already registered: $EvidenceDir" }
}
$ledger.entries = @($ledger.entries) + $entry
$dir = Split-Path -Parent $LedgerPath
if (-not (Test-Path -LiteralPath $dir)) { New-Item -ItemType Directory -Path $dir -Force | Out-Null }
$ledger | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $LedgerPath -Encoding utf8
Write-Output "checkpoint-register: appended $slug (route=$RouteKind, derived) to $LedgerPath"
exit 0
