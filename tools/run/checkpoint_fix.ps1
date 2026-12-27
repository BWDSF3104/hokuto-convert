<#
.SYNOPSIS
    One-shot checkpoint fix after a direct image review confirms normal
    display. Runs the existing scripts in order and fails fast at the
    first failure:
      1. visual_gate_check.ps1 (must PASS)
      2. checkpoint_register.ps1 -DryRun
      3. checkpoint_register.ps1
      4. checkpoint_verify.ps1 -Slug <manifest slug>
      5. promotion_check.ps1 (requires visual_record.json created from a
         direct image review; missing record blocks promotion, not the
         registration already performed)
    visual_record.json is never auto-created here: the caller must have
    directly read every visual_selection point and recorded verdicts.
.PARAMETER EvidenceDir
    Evidence directory with manifest.json, run_summary.json,
    gate_result.json, run_binding.json and seat*/capture_*.png.
.PARAMETER ExpectedRunId
    Run ID confirmed by the direct image review (must match the
    manifest run_id).
.PARAMETER Claim
    Promotion claim recorded in the receipt (default-on or performance).
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$EvidenceDir,
    [Parameter(Mandatory = $true)][string]$ExpectedRunId,
    [ValidateSet("default-on", "performance")][string]$Claim = "default-on",
    [string]$LedgerPath = "docs/ai/checkpoints/ledger.json"
)
$ErrorActionPreference = "Stop"
if (-not [System.IO.Path]::IsPathRooted($EvidenceDir)) { $EvidenceDir = Join-Path (Get-Location).Path $EvidenceDir }
if (-not [System.IO.Path]::IsPathRooted($LedgerPath)) { $LedgerPath = Join-Path (Get-Location).Path $LedgerPath }
function Fail([string]$msg) { Write-Output "checkpoint-fix: FAIL: $msg"; exit 1 }

$manifestPath = Join-Path $EvidenceDir "manifest.json"
if (-not (Test-Path -LiteralPath $manifestPath)) { Fail "manifest.json missing: $EvidenceDir" }
$manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
if ([string]$manifest.run_id -ne $ExpectedRunId) {
    Fail "manifest run_id '$($manifest.run_id)' != expected '$ExpectedRunId'"
}
$slug = [string]$manifest.slug
if (-not $slug) { Fail "manifest slug missing" }

# Re-running visual_gate_check rewrites gate_result.json (checked_at
# timestamp), which would invalidate run_binding.json's gate_result hash.
# Only re-run the gate when the recorded verdict is not already PASS.
$gatePath = Join-Path $EvidenceDir "gate_result.json"
$gateVerdict = if (Test-Path -LiteralPath $gatePath) { (Get-Content -LiteralPath $gatePath -Raw | ConvertFrom-Json).verdict } else { "" }
if ($gateVerdict -ne "PASS") {
    & pwsh -NoProfile -File (Join-Path $PSScriptRoot "visual_gate_check.ps1") -EvidenceDir $EvidenceDir
    if ($LASTEXITCODE -ne 0) { Fail "visual gate did not PASS; checkpoint registration refused" }
}
& pwsh -NoProfile -File (Join-Path $PSScriptRoot "checkpoint_register.ps1") -EvidenceDir $EvidenceDir -LedgerPath $LedgerPath -DryRun
if ($LASTEXITCODE -ne 0) { Fail "checkpoint_register DryRun failed" }
& pwsh -NoProfile -File (Join-Path $PSScriptRoot "checkpoint_register.ps1") -EvidenceDir $EvidenceDir -LedgerPath $LedgerPath
if ($LASTEXITCODE -ne 0) { Fail "checkpoint_register failed" }
& pwsh -NoProfile -File (Join-Path $PSScriptRoot "checkpoint_verify.ps1") -Slug $slug -LedgerPath $LedgerPath
if ($LASTEXITCODE -ne 0) { Fail "checkpoint_verify failed for slug $slug" }
if (-not (Test-Path -LiteralPath (Join-Path $EvidenceDir "visual_record.json"))) {
    Write-Output "checkpoint-fix: registered slug $slug; promotion blocked: visual_record.json missing (create it from a direct image review, then re-run promotion_check)"
    exit 2
}
& pwsh -NoProfile -File (Join-Path $PSScriptRoot "promotion_check.ps1") -EvidenceDir $EvidenceDir -ExpectedRunId $ExpectedRunId -Claim $Claim -LedgerPath $LedgerPath
if ($LASTEXITCODE -ne 0) { Fail "promotion_check failed" }
Write-Output "checkpoint-fix: OK slug=$slug run_id=$ExpectedRunId claim=$Claim"
