# tools/run/tests/test_finalize_result_rule.ps1 - summary.result requires
# BOTH gate PASS and judgment normal. Uses the depth1-only fixture
# (gate FAIL) with judgment normal: result must stay FAIL.
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$dir = Join-Path $root "docs\ai\tmp\gate-depth-fixture\depth1-only"
if (-not (Test-Path -LiteralPath (Join-Path $dir "gate_result.json"))) {
    Write-Output "FAIL: depth1-only fixture missing (run test_visual_gate_depth_conditions.ps1 first)"
    exit 1
}
# Ensure gate_result is the FAIL verdict from the depth test.
$gate = [System.IO.File]::ReadAllText((Join-Path $dir "gate_result.json")) | ConvertFrom-Json
if ([string]$gate.verdict -ne "FAIL") { Write-Output "FAIL: fixture gate verdict is $($gate.verdict), expected FAIL"; exit 1 }
& pwsh -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "tools\run\ggpo_battle_evidence_run.ps1") `
    -Mode ggpo_2seat -Slug depth1-only -EvidenceRoot (Join-Path $root "docs\ai\tmp\gate-depth-fixture") `
    -Finalize -Judgment normal
if ($LASTEXITCODE -ne 0) { Write-Output "FAIL: Finalize exit $LASTEXITCODE"; exit 1 }
$summary = [System.IO.File]::ReadAllText((Join-Path $dir "run_summary.json")) | ConvertFrom-Json
if ($summary.result -ne "FAIL") { Write-Output "FAIL: result=$($summary.result), expected FAIL (gate FAIL + judgment normal)"; exit 1 }
if (-not $summary.result_reason) { Write-Output "FAIL: result_reason missing"; exit 1 }
Write-Output "PASS: gate FAIL + judgment normal keeps result FAIL (reason: $($summary.result_reason))"
