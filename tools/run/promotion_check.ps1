<#
.SYNOPSIS
    Mechanical promotion gate for default-on / performance claims.
.DESCRIPTION
    A diagnostic run result may only be promoted to a default-on change
    or a performance claim when this script passes (design v6 conditions
    1, 3 and 4):
      - gate_result.json verdict is PASS;
      - run_binding.json exists, its binding_hash recomputes, and its
        run_id / binding_hash match the ledger entry;
      - the promotion target run ID, the run_binding run_id/binding_hash
        and the ledger entry run_id/binding_hash all match the expected
        run ID confirmed for this launch (-ExpectedRunId) -- old evidence
        cannot be substituted;
      - visual_record.json covers every point in visual_selection.json
        (fixed points plus danger images, no cap) with verdict PASS,
        image SHA256 matching the selection and the file on disk, and
        run_id matching the expected run ID.
    Without all of these the script exits 1 and writes no receipt.
    On PASS it writes promotion_receipt.json into the evidence dir.
.PARAMETER EvidenceDir
    Evidence directory with manifest.json, run_summary.json,
    gate_result.json, run_binding.json, visual_selection.json and
    visual_record.json.
.PARAMETER ExpectedRunId
    Run ID confirmed for this launch. Required: every run_id / binding
    check is made against this value.
.PARAMETER Claim
    default-on or performance (recorded in the receipt).
.LINK
    tools/run/visual_gate_check.ps1
    tools/run/checkpoint_register.ps1
    tools/run/binding_util.ps1
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$EvidenceDir,
    [Parameter(Mandatory = $true)][string]$ExpectedRunId,
    [ValidateSet("default-on", "performance")][string]$Claim = "default-on",
    [string]$LedgerPath = "docs/ai/checkpoints/ledger.json"
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "binding_util.ps1")
if (-not [System.IO.Path]::IsPathRooted($EvidenceDir)) { $EvidenceDir = Join-Path (Get-Location).Path $EvidenceDir }
if (-not [System.IO.Path]::IsPathRooted($LedgerPath)) { $LedgerPath = Join-Path (Get-Location).Path $LedgerPath }
function Fail([string]$msg) { Write-Output "promotion-check: FAIL: $msg"; exit 1 }

$gatePath = Join-Path $EvidenceDir "gate_result.json"
$manifestPath = Join-Path $EvidenceDir "manifest.json"
$summaryPath = Join-Path $EvidenceDir "run_summary.json"
$selectionPath = Join-Path $EvidenceDir "visual_selection.json"
$recordPath = Join-Path $EvidenceDir "visual_record.json"
foreach ($req in @($gatePath, $manifestPath, $summaryPath, $selectionPath, $recordPath)) {
    if (-not (Test-Path -LiteralPath $req)) { Fail "missing required file: $req (promotion blocked)" }
}
$gate = Get-Content -LiteralPath $gatePath -Raw | ConvertFrom-Json
if ($gate.verdict -ne "PASS") { Fail "gate verdict is $($gate.verdict), not PASS (promotion blocked)" }
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
if ([string]$manifest.judgment -notin @("normal", "abnormal")) { Fail "manifest judgment '$($manifest.judgment)' is not a direct image review verdict (promotion blocked)" }
$summary = Get-Content -LiteralPath $summaryPath -Raw | ConvertFrom-Json
if ([string]$manifest.run_id -ne $ExpectedRunId) { Fail "manifest run_id '$($manifest.run_id)' != expected run ID '$ExpectedRunId'" }
if ([string]$summary.run_id -ne $ExpectedRunId) { Fail "run_summary run_id '$($summary.run_id)' != expected run ID '$ExpectedRunId'" }

$binding = Test-BindingFile $EvidenceDir
if (-not $binding) { Fail "run_binding.json missing or binding_hash recomputation mismatch" }
if ($binding.run_id -ne $ExpectedRunId) { Fail "run_binding run_id '$($binding.run_id)' != expected run ID '$ExpectedRunId'" }

if (-not (Test-Path -LiteralPath $LedgerPath)) { Fail "ledger missing: $LedgerPath" }
$ledger = Get-Content -LiteralPath $LedgerPath -Raw | ConvertFrom-Json
$manifestHash = (Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash
$match = @($ledger.entries | Where-Object { $_.manifest_sha256 -eq $manifestHash }) | Select-Object -First 1
if (-not $match) { Fail "no ledger entry with manifest_sha256 $manifestHash (register the checkpoint first)" }
if ([string]$match.run_id -ne $ExpectedRunId) { Fail "ledger entry run_id '$($match.run_id)' != expected run ID '$ExpectedRunId'" }
if ([string]$match.binding_hash -ne [string]$binding.binding_hash) { Fail "ledger entry binding_hash differs from run_binding.json" }

# Visual confirmation: every selected point (no cap) must have a PASS
# record whose image hash matches both the selection and the file on disk.
$selection = Get-Content -LiteralPath $selectionPath -Raw | ConvertFrom-Json
$record = Get-Content -LiteralPath $recordPath -Raw | ConvertFrom-Json
$recordsById = @{}
foreach ($r in @($record.records)) { $recordsById[[string]$r.point_id] = $r }
foreach ($point in @($selection.points)) {
    $rec = $recordsById[[string]$point.point_id]
    if (-not $rec) { Fail "visual_record missing point $($point.point_id) (promotion blocked)" }
    if ($rec.verdict -ne "PASS") { Fail "visual_record $($point.point_id) verdict is $($rec.verdict), not PASS" }
    if ([string]$rec.run_id -ne $ExpectedRunId) { Fail "visual_record $($point.point_id) run_id '$($rec.run_id)' != expected run ID '$ExpectedRunId'" }
    if ([string]$rec.sha256 -ne [string]$point.sha256) { Fail "visual_record $($point.point_id) sha256 differs from visual_selection" }
    $file = Join-Path (Join-Path $EvidenceDir "seat$($point.seat)") $point.capture
    if (-not (Test-Path -LiteralPath $file)) { Fail "visual point capture missing: $file" }
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne [string]$point.sha256) { Fail "visual point capture $($point.capture) hash differs from visual_selection" }
}

$receipt = [ordered]@{
    claim = $Claim
    evidence_dir = $EvidenceDir
    run_id = $ExpectedRunId
    binding_hash = [string]$binding.binding_hash
    manifest_sha256 = $manifestHash
    gate_result_sha256 = (Get-FileHash -LiteralPath $gatePath -Algorithm SHA256).Hash
    ledger_slug = $match.slug
    route_kind = $match.route_kind
    checked_at = (Get-Date).ToString("o")
}
$receipt | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $EvidenceDir "promotion_receipt.json") -Encoding utf8
Write-Output "promotion-check: PASS claim=$Claim run_id=$ExpectedRunId slug=$($match.slug) route=$($match.route_kind)"
exit 0
