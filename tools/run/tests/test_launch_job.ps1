<#
.SYNOPSIS
    Tests for tools/run/launch_job.ps1 preflight (DryRun only; no job
    is ever started). Bad path, tmp script, duplicate evidence slug,
    missing required file and unparsable script must fail; a valid
    tools/ script must pass DryRun.
#>
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$launch = Join-Path $root "tools\run\launch_job.ps1"
$failed = @()
function Assert([bool]$cond, [string]$name) {
    if ($cond) { Write-Output "PASS: $name" } else { Write-Output "FAIL: $name"; $script:failed += $name }
}
function Invoke-Launch([string[]]$LaunchArgs) {
    & pwsh -NoProfile -File $launch @LaunchArgs *> $null
    return $LASTEXITCODE
}

Assert ((Invoke-Launch @("-Slug", "test_launch_ok", "-Script", "tools/run/online_battle_start.ps1", "-DryRun")) -eq 0) "valid tools script DryRun PASS"
Assert ((Invoke-Launch @("-Slug", "test_launch_badpath", "-Script", "tools/run/does_not_exist.ps1", "-DryRun")) -ne 0) "nonexistent script FAIL"
Assert ((Invoke-Launch @("-Slug", "test_launch_tmp", "-Script", "docs/ai/tmp/throwaway.ps1", "-DryRun")) -ne 0) "tmp script FAIL"
Assert ((Invoke-Launch @("-Slug", "test_launch_outside", "-Script", "scratch/evil.ps1", "-DryRun")) -ne 0) "non-tools script FAIL"
Assert ((Invoke-Launch @("-Slug", "test_launch_missing", "-Script", "tools/run/online_battle_start.ps1", "-RequiredFiles", "scratch/nope.bin", "-DryRun")) -ne 0) "missing required file FAIL"
Assert ((Invoke-Launch @("-Slug", "test_launch_slug", "-Script", "tools/run/online_battle_start.ps1", "-EvidenceSlug", "ggpo_battle_visual_20261224_2", "-DryRun")) -ne 0) "used evidence slug FAIL"

# Unparsable script inside tools/ (create, test, remove - test-owned file).
$badScript = Join-Path $root "tools\run\_test_unparsable.ps1"
Set-Content -LiteralPath $badScript -Value "function Broken( { " -Encoding utf8
try {
    Assert ((Invoke-Launch @("-Slug", "test_launch_parse", "-Script", "tools/run/_test_unparsable.ps1", "-DryRun")) -ne 0) "unparsable script FAIL"
} finally {
    Remove-Item -LiteralPath $badScript -Force -ErrorAction SilentlyContinue
}

# Rejected attempts are recorded (bypass/preflight evidence).
$attempts = Join-Path $root "docs\ai\launch-attempts.jsonl"
$before = if (Test-Path -LiteralPath $attempts) { @(Get-Content -LiteralPath $attempts).Count } else { 0 }
$null = Invoke-Launch @("-Slug", "test_launch_recorded", "-Script", "docs/ai/tmp/throwaway.ps1", "-DryRun")
$after = @(Get-Content -LiteralPath $attempts).Count
Assert ($after -gt $before) "rejected launch recorded in launch-attempts.jsonl"

if ($failed.Count -gt 0) { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
Write-Output "RESULT=ALL PASS"
exit 0
