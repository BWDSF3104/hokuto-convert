$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$launcher = Join-Path $root "tools\run\launch_runner.ps1"
$launchJob = Join-Path $root "tools\run\launch_job.ps1"
$validEnv = Join-Path $root "tools\run\tests\launch_runner_env.json"
$invalidEnv = Join-Path $root "tools\run\tests\launch_runner_invalid.json"
$missingExe = "scratch/no_such_runner.exe"
$failed = @()

function Assert([bool]$Condition, [string]$Name) {
    if ($Condition) { Write-Output "PASS: $Name" } else { Write-Output "FAIL: $Name"; $script:failed += $Name }
}

function Invoke-Launch([string[]]$LaunchArgs) {
    $output = & pwsh -NoProfile -File $launcher @LaunchArgs 2>&1
    $code = $LASTEXITCODE
    return @{ Code = $code; Text = ($output -join "`n") }
}

$result = Invoke-Launch @("-ExePath", $missingExe, "-LogPrefix", "test", "-TimeoutMs", "1", "-EnvironmentJsonFile", $validEnv)
Assert ($result.Code -ne 0 -and $result.Text -match "runner exe not found") "valid JSON file reaches exe validation"

$result = Invoke-Launch @("-ExePath", $missingExe, "-LogPrefix", "test", "-TimeoutMs", "1", "-EnvironmentJsonFile", $invalidEnv)
Assert ($result.Code -ne 0 -and $result.Text -match "EnvironmentJsonFile is not valid JSON") "invalid JSON file fails fast"

$result = Invoke-Launch @("-ExePath", $missingExe, "-LogPrefix", "test", "-TimeoutMs", "1", "-EnvironmentJson", '{"TEST_KEY":"test"}', "-EnvironmentJsonFile", $validEnv)
Assert ($result.Code -ne 0 -and $result.Text -match "mutually exclusive") "inline JSON and JSON file are mutually exclusive"

$result = Invoke-Launch @("-ExePath", $missingExe, "-LogPrefix", "test", "-TimeoutMs", "1", "-EnvironmentJsonFile", "scratch/no_such_env.json")
Assert ($result.Code -ne 0 -and $result.Text -match "environment JSON file not found") "missing JSON file fails fast"

$output = & pwsh -NoProfile -File $launchJob -Slug test_launch_no_ntfy -Script tools/run/launch_runner.ps1 -Kind run -NoNtfy -DryRun 2>&1
$code = $LASTEXITCODE
Assert ($code -eq 0 -and ($output -join "`n") -match "DRY RUN PASS") "NoNtfy DryRun PASS"

$output = & pwsh -NoProfile -File $launchJob -Slug test_launch_default_no_flags -Script tools/run/launch_runner.ps1 -Kind run -DryRun 2>&1
$code = $LASTEXITCODE
Assert ($code -eq 0 -and ($output -join "`n") -match "DRY RUN PASS") "default launch without NotifyUser, Ntfy, or NoNtfy PASS"

$output = & pwsh -NoProfile -File $launchJob -Slug test_launch_explicit_notify_user -Script tools/run/ggpo_battle_visual_run.ps1 -Kind run -NotifyUser -DryRun 2>&1
$code = $LASTEXITCODE
Assert ($code -eq 0 -and ($output -join "`n") -match "DRY RUN PASS") "explicit NotifyUser DryRun PASS"

$output = & pwsh -NoProfile -File $launchJob -Slug test_launch_explicit_ntfy_alias -Script tools/run/ggpo_battle_visual_run.ps1 -Kind run -Ntfy -DryRun 2>&1
$code = $LASTEXITCODE
Assert ($code -eq 0 -and ($output -join "`n") -match "DRY RUN PASS") "Ntfy compatibility alias DryRun PASS"

$output = & pwsh -NoProfile -File $launchJob -Slug test_launch_notify_user_override -Script tools/run/ggpo_battle_visual_run.ps1 -Kind run -NotifyUser -NoNtfy -DryRun 2>&1
$code = $LASTEXITCODE
Assert ($code -eq 0 -and ($output -join "`n") -match "DRY RUN PASS") "NoNtfy compatibility override DryRun PASS"

if ($failed.Count -gt 0) { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
Write-Output "RESULT=ALL PASS"
exit 0
