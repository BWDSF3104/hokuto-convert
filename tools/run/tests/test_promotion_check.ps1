<#
.SYNOPSIS
    Tests for tools/run/promotion_check.ps1 (design v6 conditions 1, 3, 4):
    promotion requires a PASS gate, a recomputable run_binding matching the
    expected run ID, a ledger entry with the same run_id/binding_hash, and
    a visual_record covering every visual_selection point. Any gap blocks
    promotion and writes no receipt.
#>
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$promotion = Join-Path $root "tools\run\promotion_check.ps1"
$failed = @()
function Assert([bool]$cond, [string]$name) {
    if ($cond) { Write-Output "PASS: $name" } else { Write-Output "FAIL: $name"; $script:failed += $name }
}
. (Join-Path $root "tools\run\binding_util.ps1")

$dir = Join-Path $env:TEMP "promotion_test_evidence"
if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
New-Item -ItemType Directory -Force -Path (Join-Path $dir "seat1") | Out-Null
$ledger = Join-Path $env:TEMP "promotion_test_ledger.json"
if (Test-Path -LiteralPath $ledger) { Remove-Item -LiteralPath $ledger -Force }
$runId = "promo_fixture-$('c' * 24)"

# One real capture so visual point file-hash checks exercise real files.
Add-Type -AssemblyName System.Drawing
$bmp = New-Object System.Drawing.Bitmap 640, 478
for ($y = 0; $y -lt $bmp.Height; $y++) {
    for ($x = 0; $x -lt $bmp.Width; $x++) { $bmp.SetPixel($x, $y, [System.Drawing.Color]::FromArgb(40 + ($x % 160), 60 + ($y % 140), 120)) }
}
$capPath = Join-Path $dir "seat1\capture_f8990.png"
$bmp.Save($capPath, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
$capHash = (Get-FileHash -LiteralPath $capPath -Algorithm SHA256).Hash

$manifest = [ordered]@{ slug = "promo_fixture"; run_id = $runId; judgment = "normal"; exe = [ordered]@{ sha256 = ("A" * 64) } }
$manifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $dir "manifest.json") -Encoding utf8
$summary = [ordered]@{ slug = "promo_fixture"; run_id = $runId; result = "PASS"; seats = @() }
$summary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $dir "run_summary.json") -Encoding utf8
function Invoke-Promotion([string]$expected) {
    & pwsh -NoProfile -File $promotion -EvidenceDir $dir -ExpectedRunId $expected -Claim default-on -LedgerPath $ledger *> $null
    return $LASTEXITCODE
}
function Write-Binding {
    $binding = [ordered]@{
        run_id = $runId; slug = "promo_fixture"
        manifest_sha256 = (Get-FileHash -LiteralPath (Join-Path $dir "manifest.json") -Algorithm SHA256).Hash
        gate_result_sha256 = (Get-FileHash -LiteralPath (Join-Path $dir "gate_result.json") -Algorithm SHA256).Hash
        run_summary_sha256 = (Get-FileHash -LiteralPath (Join-Path $dir "run_summary.json") -Algorithm SHA256).Hash
        exe_sha256 = ("A" * 64); seat_logs = @(); captures = @([ordered]@{ seat = 1; name = "capture_f8990.png"; sha256 = $capHash; size = (Get-Item -LiteralPath $capPath).Length })
    }
    $binding["binding_hash"] = Get-BindingHash $binding
    $binding | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "run_binding.json") -Encoding utf8
    return $binding.binding_hash
}
function Write-Visual {
    ([ordered]@{ slug = "promo_fixture"; run_id = $runId; points = @([ordered]@{
        point_id = "seat1-final"; seat = 1; point = "final"; frame = 8990; capture = "capture_f8990.png"; sha256 = $capHash; black_ratio = 0.0
    }) }) | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "visual_selection.json") -Encoding utf8
    ([ordered]@{ slug = "promo_fixture"; run_id = $runId; records = @([ordered]@{
        point_id = "seat1-final"; verdict = "PASS"; sha256 = $capHash; run_id = $runId; reviewer = "test"; checked_at = "2026-12-25T00:00:00Z"
    }) }) | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "visual_record.json") -Encoding utf8
}
function Write-Ledger([string]$bindingHash) {
    ([ordered]@{ version = 1; entries = @([ordered]@{
        slug = "promo_fixture"; route_kind = "battle"; run_id = $runId; binding_hash = $bindingHash
        manifest_sha256 = (Get-FileHash -LiteralPath (Join-Path $dir "manifest.json") -Algorithm SHA256).Hash
    }) }) | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $ledger -Encoding utf8
}

Assert ((Invoke-Promotion $runId) -ne 0) "no gate_result.json FAIL"
Assert (-not (Test-Path -LiteralPath (Join-Path $dir "promotion_receipt.json"))) "no receipt on failure"

([ordered]@{ verdict = "FAIL"; failures = @("black final") }) | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $dir "gate_result.json") -Encoding utf8
Assert ((Invoke-Promotion $runId) -ne 0) "gate FAIL blocks promotion"

([ordered]@{ verdict = "PASS"; failures = @() }) | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $dir "gate_result.json") -Encoding utf8
Assert ((Invoke-Promotion $runId) -ne 0) "gate PASS but no binding FAIL"

$bh = Write-Binding
Assert ((Invoke-Promotion $runId) -ne 0) "binding but no ledger/visual FAIL"

Write-Visual
Assert ((Invoke-Promotion $runId) -ne 0) "binding+visual but no ledger FAIL"

Write-Ledger $bh
Assert ((Invoke-Promotion $runId) -eq 0) "all checks PASS"
Assert (Test-Path -LiteralPath (Join-Path $dir "promotion_receipt.json")) "receipt written on PASS"
$receipt = Get-Content -LiteralPath (Join-Path $dir "promotion_receipt.json") -Raw | ConvertFrom-Json
Assert ($receipt.run_id -eq $runId -and $receipt.binding_hash -eq $bh) "receipt records run_id and binding_hash"

Assert ((Invoke-Promotion "other-$('d' * 24)") -ne 0) "wrong expected run ID FAIL"

# Tamper visual_record verdict -> FAIL.
$rec = Get-Content -LiteralPath (Join-Path $dir "visual_record.json") -Raw | ConvertFrom-Json
$rec.records[0].verdict = "FAIL"
$rec | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "visual_record.json") -Encoding utf8
Assert ((Invoke-Promotion $runId) -ne 0) "visual_record FAIL blocks promotion"
$rec.records[0].verdict = "PASS"
$rec | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "visual_record.json") -Encoding utf8

# Tamper binding_hash -> FAIL.
$bind = Get-Content -LiteralPath (Join-Path $dir "run_binding.json") -Raw | ConvertFrom-Json
$bind.binding_hash = "0" * 64
$bind | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "run_binding.json") -Encoding utf8
Assert ((Invoke-Promotion $runId) -ne 0) "tampered binding_hash FAIL"

if ($failed.Count -gt 0) { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
Write-Output "RESULT=ALL PASS"
exit 0
