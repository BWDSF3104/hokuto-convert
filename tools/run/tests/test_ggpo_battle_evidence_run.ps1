$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$script = Join-Path $root "tools\run\ggpo_battle_evidence_run.ps1"
$helper = Join-Path $root "tools\run\evidence_metadata.ps1"
$launcher = Join-Path $root "tools\run\online_seat_launch.ps1"
$failed = @()
function Assert([bool]$Condition, [string]$Name) {
    if ($Condition) { Write-Output "PASS: $Name" } else { Write-Output "FAIL: $Name"; $script:failed += $Name }
}
foreach ($path in @($script, $helper, $launcher)) {
    $tokens = $null; $errors = $null
    [void][System.Management.Automation.Language.Parser]::ParseFile($path, [ref]$tokens, [ref]$errors)
    Assert ($errors.Count -eq 0) "syntax parse: $path"
}
$tempRoot = Join-Path $env:TEMP "evidence_metadata_test_$([guid]::NewGuid().ToString('N'))"
New-Item -ItemType Directory -Path $tempRoot -Force | Out-Null
$slug = "ggpo_2seat"
& pwsh -NoProfile -File $script -Slug $slug -Mode ggpo_2seat -EvidenceRoot $tempRoot -DryRun
Assert ($LASTEXITCODE -eq 0) "ggpo dryrun"
$evidenceDir = Join-Path $tempRoot $slug
$manifestPath = Join-Path $evidenceDir "manifest.json"
$summaryPath = Join-Path $evidenceDir "summary.txt"
Assert (Test-Path -LiteralPath $manifestPath) "manifest exists"
Assert (Test-Path -LiteralPath $summaryPath) "summary exists"
$manifest = [System.IO.File]::ReadAllText($manifestPath) | ConvertFrom-Json
Assert ($manifest.mode -eq "ggpo_2seat") "mode explicit"
Assert ($manifest.judgment -eq "pending") "initial judgment explicit"
Assert (-not [string]::IsNullOrWhiteSpace($manifest.source_state.commit)) "source commit explicit"
Assert (-not [string]::IsNullOrWhiteSpace($manifest.source_state.date)) "source date explicit"
Assert ($manifest.source_state.date_basis -eq "exe_manifest_created_at") "source date basis explicit"
Assert ($manifest.exe.sha256.Length -eq 64) "exe hash explicit"
    Assert ($manifest.capture_conditions.count -eq 17) "17 capture conditions"
$sourceImage = Join-Path $root "scratch\r013_head2_evidence\8000_frame.png"
if (Test-Path -LiteralPath $sourceImage) {
    for ($i = 0; $i -lt 15; $i++) {
        Copy-Item -LiteralPath $sourceImage -Destination (Join-Path $evidenceDir "seat1" "capture_f$($i + 1).png")
    }
    & pwsh -NoProfile -File $script -Slug $slug -EvidenceRoot $tempRoot -Finalize -Judgment normal
    Assert ($LASTEXITCODE -eq 0) "finalize schema 2"
    $manifest = [System.IO.File]::ReadAllText($manifestPath) | ConvertFrom-Json
    Assert ($manifest.judgment -eq "normal") "final judgment recorded"
    Assert (Test-Path -LiteralPath (Join-Path $evidenceDir "contact_sheet.png")) "contact sheet exists"
    Add-Type -AssemblyName System.Drawing
    $srcImage = [System.Drawing.Image]::FromFile($sourceImage)
    $sheetImage = [System.Drawing.Image]::FromFile((Join-Path $evidenceDir "contact_sheet.png"))
    try {
        $expectedThumbHeight = [int][Math]::Round(320 * $srcImage.Height / [double]$srcImage.Width)
        $expectedSheetHeight = 3 * ($expectedThumbHeight + 24)
        Assert ($sheetImage.Width -eq 1600 -and $sheetImage.Height -eq $expectedSheetHeight) "contact sheet preserves source aspect ratio"
    } finally {
        $srcImage.Dispose()
        $sheetImage.Dispose()
    }
    $summaryText = [System.IO.File]::ReadAllText($summaryPath)
    Assert ($summaryText.Contains("mode=ggpo_2seat") -and $summaryText.Contains("capture_count=17")) "summary conditions readable"
    Assert ($summaryText.Length -lt 10000) "summary remains compact"
    $runSummaryPath = Join-Path $evidenceDir "run_summary.json"
    [System.IO.File]::WriteAllText($runSummaryPath, (@{ result = "PASS"; run_id = $manifest.run_id } | ConvertTo-Json), [System.Text.UTF8Encoding]::new($false))
    [System.IO.File]::WriteAllText((Join-Path $evidenceDir "gate_result.json"), (@{ run_id = $manifest.run_id; verdict = "FAIL" } | ConvertTo-Json), [System.Text.UTF8Encoding]::new($false))
    & pwsh -NoProfile -File $script -Slug $slug -EvidenceRoot $tempRoot -Finalize -Judgment FAIL
    Assert ($LASTEXITCODE -eq 0) "finalize gate failure"
    $runSummary = [System.IO.File]::ReadAllText($runSummaryPath) | ConvertFrom-Json
    Assert ($runSummary.result -eq "FAIL") "finalize propagates gate failure"
    Assert ($runSummary.gate_verdict -eq "FAIL") "finalize records gate verdict"
    Assert ($runSummary.image_judgment -eq "FAIL") "finalize records image judgment"
} else {
    Write-Output "SKIP: source image missing"
}
$singleSlug = "single"
& pwsh -NoProfile -File $script -Slug $singleSlug -Mode single -EvidenceRoot $tempRoot -DryRun
Assert ($LASTEXITCODE -eq 0) "single dryrun"
$singleManifest = [System.IO.File]::ReadAllText((Join-Path $tempRoot $singleSlug "manifest.json")) | ConvertFrom-Json
Assert ($singleManifest.mode -eq "single") "single mode explicit"
Assert ($singleManifest.seat_configuration.seats -eq 1) "single seat configuration explicit"
$legacyDir = Join-Path $tempRoot "legacy"
New-Item -ItemType Directory -Path $legacyDir -Force | Out-Null
$legacyManifestPath = Join-Path $legacyDir "manifest.json"
[System.IO.File]::WriteAllText($legacyManifestPath, '{"run_id":"legacy-123","mode":"ggpo_2seat"}', [System.Text.UTF8Encoding]::new($false))
$before = (Get-FileHash -LiteralPath $legacyManifestPath -Algorithm SHA256).Hash
& pwsh -NoProfile -File $script -Slug legacy -EvidenceRoot $tempRoot -Finalize -Judgment normal *> $null
Assert ($LASTEXITCODE -ne 0) "legacy finalization refused"
$after = (Get-FileHash -LiteralPath $legacyManifestPath -Algorithm SHA256).Hash
Assert ($before -eq $after) "legacy manifest unchanged"
$env:PS2X_IOP_RAM_PAGE_DIFF = "2"
& pwsh -NoProfile -File $script -Slug preflight -Mode single -EvidenceRoot $tempRoot -DryRun *> $null
Assert ($LASTEXITCODE -ne 0) "invalid lever env rejected by preflight"
Remove-Item -Path "Env:PS2X_IOP_RAM_PAGE_DIFF" -ErrorAction SilentlyContinue
& pwsh -NoProfile -File $script -Slug "bad slug!" -Mode single -EvidenceRoot $tempRoot -DryRun *> $null
Assert ($LASTEXITCODE -ne 0) "invalid slug rejected by preflight"
if ($failed.Count -gt 0) { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
Write-Output "RESULT=ALL PASS"
exit 0
