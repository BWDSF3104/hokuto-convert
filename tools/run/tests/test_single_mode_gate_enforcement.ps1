<#
.SYNOPSIS
    Tests that single mode in ggpo_battle_evidence_run.ps1 runs the
    mechanical screen-confirmation gate (visual_gate_check) and forces
    FAIL on gate failure, instead of the old PENDING_IMAGE_REVIEW path.
#>
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$script = Join-Path $root "tools\run\ggpo_battle_evidence_run.ps1"
$failed = @()

function Assert([bool]$cond, [string]$name) {
    if ($cond) { Write-Output "PASS: $name" } else { Write-Output "FAIL: $name"; $script:failed += $name }
}

$tokens = $null; $errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile($script, [ref]$tokens, [ref]$errors)
Assert ($errors.Count -eq 0) "syntax parse (errors=$($errors.Count))"

$text = Get-Content -LiteralPath $script -Raw
Assert (-not $text.Contains('gate_verdict = "PENDING_IMAGE_REVIEW"')) "no PENDING_IMAGE_REVIEW gate verdict assignment remains"
Assert ($text.Contains('Mechanical screen-confirmation gate, same as ggpo_2seat')) "single mode invokes visual_gate_check"
Assert ($text.Contains('if ($gateExit -ne 0) { $summary.result = "FAIL" }')) "gate failure forces FAIL in single mode"
Assert ($text.Contains('if (-not [string]::IsNullOrWhiteSpace($ReferenceDir)) { $gateArgs += @("-ReferenceDir", $ReferenceDir) }')) "single mode passes -ReferenceDir through"

if ($failed.Count -gt 0) { Write-Output "FAILURES: $($failed.Count)"; exit 1 }
Write-Output "ALL PASS"
exit 0
