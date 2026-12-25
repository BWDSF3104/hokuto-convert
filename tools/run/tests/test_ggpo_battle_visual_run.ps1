<#
.SYNOPSIS
    Tests for tools/run/ggpo_battle_visual_run.ps1: syntax parse, DryRun
    manifest (commits + exe + 17 generated parts), and capture-list
    validation rejects (non-increasing / no menu / no final).
#>
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$script = Join-Path $root "tools\run\ggpo_battle_visual_run.ps1"
$failed = @()

function Assert([bool]$cond, [string]$name) {
    if ($cond) { Write-Output "PASS: $name" } else { Write-Output "FAIL: $name"; $script:failed += $name }
}

# 1. syntax parse
$tokens = $null; $errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile($script, [ref]$tokens, [ref]$errors)
Assert ($errors.Count -eq 0) "syntax parse (errors=$($errors.Count))"

# 2. DryRun writes a full manifest and does not launch
$slug = "test_ggpo_battle_visual_dryrun_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
& pwsh -NoProfile -File $script -DryRun -Slug $slug
Assert ($LASTEXITCODE -eq 0) "dryrun exit 0"
$manifestPath = Join-Path $root "evidence\$slug\manifest.json"
Assert (Test-Path -LiteralPath $manifestPath) "dryrun manifest exists"
if (Test-Path -LiteralPath $manifestPath) {
    $m = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    Assert (-not [string]::IsNullOrWhiteSpace($m.git_main_head)) "manifest git_main_head"
    Assert (-not [string]::IsNullOrWhiteSpace($m.git_vendor_head)) "manifest git_vendor_head"
    Assert ($m.exe.sha256.Length -eq 64) "manifest exe sha256"
    Assert ($m.run_id -match "^.+-[0-9a-f]{24}$") "manifest run_id format (got $($m.run_id))"
    Assert ($m.generated_parts.Count -eq 17) "manifest 17 generated parts (got $($m.generated_parts.Count))"
    Assert ($m.nat_mode -eq "off") "manifest nat_mode off"
    Assert (-not (Test-Path -LiteralPath (Join-Path $root "scratch\${slug}_seat1_out.log"))) "dryrun did not launch seats"
}

# 3. capture-list validation rejects
& pwsh -NoProfile -File $script -DryRun -Slug "test_bad_capture_1" -CaptureFrames "6000,4500,9000" *> $null
Assert ($LASTEXITCODE -ne 0) "reject non-increasing capture list"
& pwsh -NoProfile -File $script -DryRun -Slug "test_bad_capture_2" -CaptureFrames "6600,6700,8990" *> $null
Assert ($LASTEXITCODE -ne 0) "reject capture list without menu frame"
& pwsh -NoProfile -File $script -DryRun -Slug "test_bad_capture_3" -CaptureFrames "4500,6600,7000" *> $null
Assert ($LASTEXITCODE -ne 0) "reject capture list without final frame"

# 4. NtfyOnly: a 429 on the primary server must not terminate the wrapper
$slugNtfy = "test_ggpo_battle_visual_ntfy_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
& pwsh -NoProfile -File $script -NtfyOnly -Slug $slugNtfy *> $null
Assert ($LASTEXITCODE -eq 0) "ntfyonly exit 0 despite primary-server 429"
$ntfyPath = Join-Path $root "evidence\$slugNtfy\ntfy_result.json"
Assert (Test-Path -LiteralPath $ntfyPath) "ntfyonly ntfy_result.json exists"
if (Test-Path -LiteralPath $ntfyPath) {
    $nr = Get-Content -LiteralPath $ntfyPath -Raw | ConvertFrom-Json
    Assert ($nr.sent -eq $true) "ntfyonly sent via fallback (server=$($nr.server))"
}

# 5. existing evidence dir aborts (no overwrite)
& pwsh -NoProfile -File $script -DryRun -Slug $slug *> $null
Assert ($LASTEXITCODE -ne 0) "reject existing evidence dir"

# 6. ReGate propagates a visual-gate FAIL into run_summary.result and exit code.
$src3 = Join-Path $root "evidence\ggpo_battle_visual_20261224_3"
$regateRoot = Join-Path $env:TEMP "regate_test_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
if (Test-Path -LiteralPath $src3) {
    Copy-Item -LiteralPath $src3 -Destination (Join-Path $regateRoot "ggpo_battle_visual_20261224_3") -Recurse
    & pwsh -NoProfile -File $script -ReGate -EvidenceRoot $regateRoot -Slug "ggpo_battle_visual_20261224_3" *> $null
    Assert ($LASTEXITCODE -ne 0) "regate on _3 (final pure black) exit non-zero"
    $s = Get-Content -LiteralPath (Join-Path $regateRoot "ggpo_battle_visual_20261224_3\run_summary.json") -Raw | ConvertFrom-Json
    Assert ($s.result -eq "FAIL") "regate on _3 flips run_summary.result to FAIL"
    Assert ($s.gate_verdict -eq "FAIL") "regate on _3 records gate_verdict=FAIL"
} else {
    Write-Output "SKIP: _3 evidence not present ($src3)"
}
# ReGate PASS case: reuse the good fixture built by the visual-gate test.
& pwsh -NoProfile -File (Join-Path $root "tools\run\tests\test_visual_gate_check.ps1") *> $null
Assert ($LASTEXITCODE -eq 0) "visual gate test suite PASS (prerequisite fixture)"
$goodSrc = Join-Path $env:TEMP "visual_gate_test_good"
if (Test-Path -LiteralPath $goodSrc) {
    Copy-Item -LiteralPath $goodSrc -Destination (Join-Path $regateRoot "visual_gate_test_good") -Recurse
    & pwsh -NoProfile -File $script -ReGate -EvidenceRoot $regateRoot -Slug "visual_gate_test_good" *> $null
    Assert ($LASTEXITCODE -eq 0) "regate on good fixture exit 0"
    $s = Get-Content -LiteralPath (Join-Path $regateRoot "visual_gate_test_good\run_summary.json") -Raw | ConvertFrom-Json
    Assert ($s.gate_verdict -eq "PASS") "regate on good fixture records gate_verdict=PASS"
}

if ($failed.Count -gt 0) { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
Write-Output "RESULT=ALL PASS"
exit 0
