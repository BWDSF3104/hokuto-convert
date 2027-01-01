<#
.SYNOPSIS
    Tests for tools/run/ggpo_battle_visual_run.ps1: syntax parse, DryRun
    manifest, DevExe gate/seat propagation, default-off and one-shot ntfy,
    and capture-list validation rejects.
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

$devExe = Join-Path $root "scratch\build\PS2Recomp_d09ce14_dev_ninja\ps2xRuntime\ps2EntryRunner.exe"
if (Test-Path -LiteralPath $devExe) {
    $slugDefaultDev = "test_ggpo_battle_visual_default_dev_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
    & pwsh -NoProfile -File $script -DryRun -Slug $slugDefaultDev -ExePath $devExe *> $null
    Assert ($LASTEXITCODE -ne 0) "default dev exe remains blocked"
    $slugDev = "test_ggpo_battle_visual_dev_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
    & pwsh -NoProfile -File $script -DryRun -Slug $slugDev -ExePath $devExe -DevExe *> $null
    Assert ($LASTEXITCODE -eq 0) "explicit DevExe dryrun passes"
    $devManifestPath = Join-Path $root "evidence\$slugDev\manifest.json"
    if (Test-Path -LiteralPath $devManifestPath) {
        $dm = Get-Content -LiteralPath $devManifestPath -Raw | ConvertFrom-Json
        Assert ($dm.dev_exe -eq $true) "manifest records explicit DevExe"
    }
} else {
    Write-Output "SKIP: d09ce14 dev exe not present ($devExe)"
}
$scriptText = Get-Content -LiteralPath $script -Raw
Assert ($scriptText.Contains('if ($DevExe) { $argList += "-DevExe" }')) "DevExe propagated to seat launch"
Assert ($scriptText.Contains('$loopEndFound = $false')) "missing loop end is tracked"
Assert ($scriptText.Contains('$captures.Count -gt 0')) "zero captures fail seat judgment"
Assert ($scriptText.Contains('loop_end_found = $loopEndFound')) "summary records loop end presence"
Assert ($scriptText.Contains('$pwshExe = (Get-Process -Id $PID).Path')) "uses current PowerShell executable path"
Assert ($scriptText.Contains('Start-Process -FilePath $pwshExe')) "seat launch does not require pwsh on PATH"
Assert ($scriptText.Contains('& $pwshExe -NoProfile -File')) "visual gate uses current PowerShell executable path"
Assert ($scriptText.Contains('Get-Command kilo-ntfy-send.ps1')) "ntfy resolves the canonical PS1 sender"

# 3. capture-list validation rejects
& pwsh -NoProfile -File $script -DryRun -Slug "test_bad_capture_1" -CaptureFrames "6000,4500,9000" *> $null
Assert ($LASTEXITCODE -ne 0) "reject non-increasing capture list"
& pwsh -NoProfile -File $script -DryRun -Slug "test_bad_capture_2" -CaptureFrames "6600,6700,8990" *> $null
Assert ($LASTEXITCODE -ne 0) "reject capture list without menu frame"
& pwsh -NoProfile -File $script -DryRun -Slug "test_bad_capture_3" -CaptureFrames "4500,6600,7000" *> $null
Assert ($LASTEXITCODE -ne 0) "reject capture list without final frame"

$slugNtfyDefault = "test_ggpo_battle_visual_ntfy_default_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
& pwsh -NoProfile -File $script -NtfyOnly -Slug $slugNtfyDefault *> $null
Assert ($LASTEXITCODE -eq 0) "default NtfyOnly exit 0"
$defaultNtfyPath = Join-Path $root "evidence\$slugNtfyDefault\ntfy_result.json"
Assert (Test-Path -LiteralPath $defaultNtfyPath) "default NtfyOnly result exists"
if (Test-Path -LiteralPath $defaultNtfyPath) {
    $nr = Get-Content -LiteralPath $defaultNtfyPath -Raw | ConvertFrom-Json
    Assert ($nr.sent -eq $false -and $nr.attempts -eq 0 -and $nr.priority -eq 3) "default NtfyOnly does not send"
}

$mockDir = Join-Path $env:TEMP "ggpo_ntfy_mock_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
$mockLog = Join-Path $mockDir "calls.jsonl"
$mockScript = Join-Path $mockDir "kilo-ntfy-send.ps1"
New-Item -ItemType Directory -Path $mockDir -Force | Out-Null
@'
param([string]$Message, [int]$Priority, [string]$Server)
[ordered]@{ message = $Message; priority = $Priority; server = $Server } | ConvertTo-Json -Compress | Add-Content -LiteralPath $env:PS2X_TEST_NTFY_LOG -Encoding utf8
exit 0
'@ | Set-Content -LiteralPath $mockScript -Encoding utf8
$oldPath = $env:PATH
$oldNtfyLog = $env:PS2X_TEST_NTFY_LOG
$env:PATH = "$mockDir;$oldPath"
$env:PS2X_TEST_NTFY_LOG = $mockLog
$slugNtfyExplicit = "test_ggpo_battle_visual_ntfy_explicit_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
try {
    & pwsh -NoProfile -File $script -NotifyUser -NtfyOnly -Slug $slugNtfyExplicit *> $null
    Assert ($LASTEXITCODE -eq 0) "explicit NotifyUserOnly exit 0"
    $calls = @(Get-Content -LiteralPath $mockLog -ErrorAction SilentlyContinue)
    Assert ($calls.Count -eq 1) "explicit NotifyUser makes one call"
    if ($calls.Count -eq 1) {
        $call = $calls[0] | ConvertFrom-Json
        Assert ($call.priority -eq 3) "explicit NotifyUser uses Priority 3"
    }
} finally {
    $env:PATH = $oldPath
    $env:PS2X_TEST_NTFY_LOG = $oldNtfyLog
}

$slugNtfySuppressed = "test_ggpo_battle_visual_ntfy_suppressed_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
& pwsh -NoProfile -File $script -NotifyUser -NoNtfy -NtfyOnly -Slug $slugNtfySuppressed *> $null
Assert ($LASTEXITCODE -eq 0) "NoNtfy suppression exit 0"
$suppressedNtfyPath = Join-Path $root "evidence\$slugNtfySuppressed\ntfy_result.json"
if (Test-Path -LiteralPath $suppressedNtfyPath) {
    $nr = Get-Content -LiteralPath $suppressedNtfyPath -Raw | ConvertFrom-Json
    Assert ($nr.sent -eq $false -and $nr.attempts -eq 0) "NoNtfy overrides explicit NotifyUser"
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
