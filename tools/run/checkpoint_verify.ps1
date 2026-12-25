<#
.SYNOPSIS
    Verify ledger checkpoint entries against their evidence directories.
.DESCRIPTION
    For each entry (or only -Slug when given) recomputes hashes and fails
    (exit 1) on any missing file or mismatch: manifest sha256, gate_result
    sha256 + verdict PASS, run_summary capture hashes/sizes vs PNG files
    on disk, and manifest exe sha256 vs the ledger entry. Read-only.
.PARAMETER LedgerPath
    Ledger JSON (default docs/ai/checkpoints/ledger.json).
.PARAMETER Slug
    Verify only this entry; default = all entries.
.LINK
    tools/run/checkpoint_register.ps1
#>
[CmdletBinding()]
param(
    [string]$LedgerPath = "docs/ai/checkpoints/ledger.json",
    [string]$Slug = ""
)
$ErrorActionPreference = "Stop"
. (Join-Path $PSScriptRoot "binding_util.ps1")
if (-not [System.IO.Path]::IsPathRooted($LedgerPath)) { $LedgerPath = Join-Path (Get-Location).Path $LedgerPath }
if (-not (Test-Path -LiteralPath $LedgerPath)) { Write-Output "checkpoint-verify: FAIL: ledger missing: $LedgerPath"; exit 1 }
$ledger = Get-Content -LiteralPath $LedgerPath -Raw | ConvertFrom-Json
$entries = @($ledger.entries)
if ($Slug) { $entries = @($entries | Where-Object { $_.slug -eq $Slug }) }
if ($entries.Count -eq 0) { Write-Output "checkpoint-verify: FAIL: no entries to verify (slug='$Slug')"; exit 1 }
$failed = 0
foreach ($entry in $entries) {
    $dir = $entry.evidence_dir
    Write-Output "checkpoint-verify: checking $($entry.slug) ($($entry.route_kind)) at $dir"
    if (-not (Test-Path -LiteralPath $dir)) { Write-Output "  FAIL: evidence dir missing"; $failed++; continue }
    $manifestPath = Join-Path $dir "manifest.json"
    $gatePath = Join-Path $dir "gate_result.json"
    $summaryPath = Join-Path $dir "run_summary.json"
    foreach ($f in @($manifestPath, $summaryPath)) {
        if (-not (Test-Path -LiteralPath $f)) { Write-Output "  FAIL: missing $f"; $failed++ }
    }
    if ($entry.route_kind -eq "battle" -and -not (Test-Path -LiteralPath $gatePath)) {
        Write-Output "  FAIL: missing gate_result.json for battle entry"; $failed++
    }
    if ($failed -gt 0 -and -not (Test-Path -LiteralPath $manifestPath)) { continue }
    $ok = $true
    if (Test-Path -LiteralPath $manifestPath) {
        if ((Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash -ne $entry.manifest_sha256) { Write-Output "  FAIL: manifest hash mismatch"; $ok = $false }
        $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
        if ([string]$manifest.exe.sha256 -ne $entry.exe_sha256) { Write-Output "  FAIL: exe sha256 mismatch"; $ok = $false }
    }
    if (Test-Path -LiteralPath $gatePath) {
        if ((Get-FileHash -LiteralPath $gatePath -Algorithm SHA256).Hash -ne $entry.gate_result_sha256) { Write-Output "  FAIL: gate_result hash mismatch"; $ok = $false }
        $gate = Get-Content -LiteralPath $gatePath -Raw | ConvertFrom-Json
        if ($gate.verdict -ne "PASS") { Write-Output "  FAIL: gate verdict $($gate.verdict)"; $ok = $false }
    }
    if ($entry.route_kind -eq "battle") {
        # Design v6 condition 4: ledger run_id/binding_hash must match the
        # evidence run_binding.json, whose binding_hash must recompute.
        if ([string]::IsNullOrWhiteSpace($entry.run_id) -or [string]::IsNullOrWhiteSpace($entry.binding_hash)) {
            Write-Output "  FAIL: battle entry missing run_id/binding_hash"; $ok = $false
        } else {
            $binding = Test-BindingFile $dir
            if (-not $binding) { Write-Output "  FAIL: run_binding.json missing or binding_hash mismatch"; $ok = $false }
            elseif ($binding.run_id -ne $entry.run_id -or $binding.binding_hash -ne $entry.binding_hash) {
                Write-Output "  FAIL: binding run_id/binding_hash differ from ledger entry"; $ok = $false
            }
            if ($manifest -and $manifest.PSObject.Properties.Name -contains "run_id" -and [string]$manifest.run_id -ne $entry.run_id) {
                Write-Output "  FAIL: manifest run_id differs from ledger entry"; $ok = $false
            }
        }
    }
    if ($entry.generated_archive -and $manifest) {
        foreach ($part in @($manifest.generated_parts)) {
            $archived = Join-Path $entry.generated_archive $part.name
            if (-not (Test-Path -LiteralPath $archived)) { Write-Output "  FAIL: archived generated part missing: $archived"; $ok = $false; continue }
            if ((Get-FileHash -LiteralPath $archived -Algorithm SHA256).Hash -ne $part.sha256) { Write-Output "  FAIL: archived generated part hash mismatch: $archived"; $ok = $false }
        }
    }
    if (Test-Path -LiteralPath $summaryPath) {
        $summary = Get-Content -LiteralPath $summaryPath -Raw | ConvertFrom-Json
        foreach ($seat in @($summary.seats)) {
            foreach ($cap in @($seat.captures)) {
                $file = Join-Path (Join-Path $dir "seat$($seat.seat)") $cap.name
                if (-not (Test-Path -LiteralPath $file)) { Write-Output "  FAIL: capture missing: $file"; $ok = $false; continue }
                if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $cap.sha256) { Write-Output "  FAIL: capture hash mismatch: $file"; $ok = $false }
                if ((Get-Item -LiteralPath $file).Length -ne $cap.size) { Write-Output "  FAIL: capture size mismatch: $file"; $ok = $false }
            }
        }
    }
    if ($ok) { Write-Output "  PASS" } else { $failed++ }
}
if ($failed -gt 0) { Write-Output "checkpoint-verify: RESULT=FAIL ($failed)"; exit 1 }
Write-Output "checkpoint-verify: RESULT=PASS ($($entries.Count) entries)"
exit 0
