# tools/run/tests/test_evidence_manifest_metadata.ps1 - manifest scenario
# metadata must be recorded for every new evidence run (DryRun only).
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$outRoot = Join-Path $root "docs\ai\tmp\manifest-metadata-test"
if (Test-Path -LiteralPath $outRoot) { Remove-Item -LiteralPath $outRoot -Recurse -Force }
& pwsh -NoProfile -File (Join-Path $root "tools\run\ggpo_battle_evidence_run.ps1") `
    -Mode ggpo_2seat -Slug manifest_metadata_test `
    -ExePath "scratch\build\PS2Recomp_unified_release_ltcg_114\ps2xRuntime\Release\ps2EntryRunner.exe" `
    -SourceCommit ef3a601457b229ed0fd11f0c8a36eb60f879d088 -SourceDate 2026-12-24T14:35:34+09:00 `
    -EvidenceRoot $outRoot -TargetFrames 14000 -TimeoutMs 900000 -PortBase 25502 `
    -FrameDelay 8 -Scenario vs2p-charselect-state-load-4200-depth48 -DryRun
if ($LASTEXITCODE -ne 0) { Write-Output "FAIL: DryRun exit $LASTEXITCODE"; exit 1 }
$manifestPath = Join-Path $outRoot "manifest_metadata_test\manifest.json"
if (-not (Test-Path -LiteralPath $manifestPath)) { Write-Output "FAIL: manifest missing"; exit 1 }
$m = [System.IO.File]::ReadAllText($manifestPath) | ConvertFrom-Json
$failures = @()
if (-not $m.scenario) { $failures += "scenario missing" }
if (-not $m.recipe -or -not $m.recipe.script.sha256 -or -not $m.recipe.seat_launcher.sha256 -or -not $m.recipe.runner_launcher.sha256) { $failures += "recipe hashes missing" }
if (-not $m.state_asset -or -not $m.state_asset.sha256 -or -not $m.state_asset.path) { $failures += "state_asset missing" }
if (-not $m.environment -or -not $m.environment.run_params -or $m.environment.run_params.frame_delay -ne 8) { $failures += "environment/run_params missing" }
if ($failures.Count -gt 0) { Write-Output "FAIL: $($failures -join '; ')"; exit 1 }
Write-Output "PASS: manifest scenario/recipe/state_asset/environment recorded"
