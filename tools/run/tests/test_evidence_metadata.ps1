$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$helper = Join-Path $root "tools\run\evidence_metadata.ps1"
$failed = @()
function Assert([bool]$Condition, [string]$Name) {
    if ($Condition) { Write-Output "PASS: $Name" } else { Write-Output "FAIL: $Name"; $script:failed += $Name }
}
$tokens = $null; $errors = $null
[void][System.Management.Automation.Language.Parser]::ParseFile($helper, [ref]$tokens, [ref]$errors)
Assert ($errors.Count -eq 0) "syntax parse: $helper"
. $helper
$tempRoot = Join-Path $env:TEMP "evidence_metadata_unit_$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $tempRoot -Force | Out-Null
$good = [ordered]@{
    run_id = "unit-aaaaaaaaaaaaaaaaaaaaaaaa"
    mode = "single"
    source_state = [ordered]@{ commit = "76b0c8042987c2694fe5fd5f9b4b39fb5f8a155d"; date = "2026-12-18T19:20:49+09:00"; tree = "C:\Build\example" }
    exe = [ordered]@{ path = "C:\Build\example\ps2EntryRunner.exe"; sha256 = ("A" * 64); size = 1 }
    capture_conditions = [ordered]@{ frames = @(1000, 3000, 4500); count = 3; method = "test"; target_frames = 14000; state_load_at = 4200 }
    seat_configuration = [ordered]@{ seats = 1; port_base = 25600 }
    inputs = [ordered]@{ p1_file = "p1.txt"; p1_sha256 = ("B" * 64); p2_file = "p2.txt"; p2_sha256 = ("C" * 64) }
}
$bad = ($good | ConvertTo-Json -Depth 8 | ConvertFrom-Json)
$bad.exe.sha256 = "not-a-hash"
$badRun = Join-Path $tempRoot "good"
New-Item -ItemType Directory -Path $badRun -Force | Out-Null
Write-EvidenceMetadata -EvidenceDir $badRun -Conditions $good -Initialize
try {
    Write-EvidenceMetadata -EvidenceDir $badRun -Conditions $bad -Finalize -Judgment pending
    Assert $false "finalize rejects bad exe hash"
} catch {
    Assert $true "finalize rejects bad exe hash"
}
try {
    $noSource = ($good | ConvertTo-Json -Depth 8 | ConvertFrom-Json); $noSource.source_state.commit = ""
    Write-EvidenceMetadata -EvidenceDir $badRun -Conditions $noSource -Finalize -Judgment pending
    Assert $false "finalize rejects missing source commit"
} catch {
    Assert $true "finalize rejects missing source commit"
}
if ($failed.Count -eq 0) { Write-Output "RESULT=ALL PASS" } else { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
