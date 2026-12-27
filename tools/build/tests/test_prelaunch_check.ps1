# tools/build/tests/test_prelaunch_check.ps1 - Automated tests for
# tools/build/prelaunch_check.ps1. Run from the repo root:
#   pwsh -NoProfile -File tools/build/tests/test_prelaunch_check.ps1
# Exits 0 only when every case behaves as expected (fail cases exit 1
# from the validator, pass cases exit 0). No pre-compilation involved.
$ErrorActionPreference = "Stop"
$ProjectRoot = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
Set-Location -LiteralPath $ProjectRoot
$validator = Join-Path $ProjectRoot "tools\build\prelaunch_check.ps1"
$script:passed = 0; $script:failed = 0
function Assert-Case([string]$Name, [bool]$Condition, [string]$Detail = "") {
    if ($Condition) { Write-Output "PASS: $Name"; $script:passed++ }
    else { Write-Output "FAIL: $Name $Detail"; $script:failed++ }
}
function Invoke-Validator([string[]]$ValidatorArgs) {
    # Native executables do not support PowerShell splatting; use
    # Start-Process with an argument list instead. (Parameter must not be
    # named $Args: it is a reserved automatic variable.)
    $outFile = Join-Path $env:TEMP "prelaunch_test_out.txt"
    $errFile = Join-Path $env:TEMP "prelaunch_test_err.txt"
    $p = Start-Process -FilePath "pwsh" -ArgumentList (@("-NoProfile", "-File", $validator) + $ValidatorArgs) `
        -RedirectStandardOutput $outFile -RedirectStandardError $errFile -PassThru -NoNewWindow -Wait
    $out = ((Get-Content -LiteralPath $outFile -Raw -ErrorAction SilentlyContinue) +
            (Get-Content -LiteralPath $errFile -Raw -ErrorAction SilentlyContinue))
    return @{ ExitCode = $p.ExitCode; Output = $out }
}

# 1. Long build-dir path must fail.
$r = Invoke-Validator @("-SourceDir", "scratch/vendor_unified/PS2Recomp", "-BuildDir", "scratch/build/PS2Recomp_unified_release_ltcg_d09ce14")
Assert-Case "long path rejected" ($r.ExitCode -eq 1 -and $r.Output -match "path length") $r.Output

# 2 + 3. Fresh worktree: missing generated files, then mixed-commit.
$demoWt = Join-Path $ProjectRoot "docs\ai\tmp\prelaunch_test_wt"
try {
    & git -C "scratch/vendor_unified/PS2Recomp" worktree add --detach $demoWt d09ce14 | Out-Null
    $r = Invoke-Validator @("-SourceDir", $demoWt, "-BuildDir", "scratch/build/PS2Recomp_d09ce14")
    Assert-Case "missing generated files rejected" ($r.ExitCode -eq 1 -and $r.Output -match "required file missing") $r.Output
    $r = Invoke-Validator @("-SourceDir", $demoWt, "-BuildDir", "scratch/build/PS2Recomp_d09ce14", "-GeneratedSourceDir", "scratch/vendor_unified/PS2Recomp")
    Assert-Case "mixed-commit rejected" ($r.ExitCode -eq 1 -and $r.Output -match "mixed-commit") $r.Output
} finally {
    & git -C "scratch/vendor_unified/PS2Recomp" worktree remove --force $demoWt 2>$null | Out-Null
}

# 4. Reserved automatic variable assignment must fail.
$badScript = Join-Path $ProjectRoot "tools\build\_test_bad_reserved.ps1"
"foreach (`$pid in @(1, 2)) { Write-Output `$pid }" | Set-Content -LiteralPath $badScript -Encoding ascii
try {
    $r = Invoke-Validator @("-SourceDir", "scratch/vendor_unified/PS2Recomp", "-BuildDir", "scratch/build/PS2Recomp_unified_release_ltcg", "-ScriptPaths", $badScript)
    Assert-Case "reserved variable rejected" ($r.ExitCode -eq 1 -and $r.Output -match "script static error") $r.Output
} finally {
    Remove-Item -LiteralPath $badScript -Force -ErrorAction SilentlyContinue
}

# 5. GLOB staleness: synthetic source + build dir referencing only one cpp.
$tmpRoot = Join-Path $ProjectRoot "docs\ai\tmp\prelaunch_glob_test"
try {
    $srcRunner = Join-Path $tmpRoot "src\ps2xRuntime\src\runner"
    $buildCMake = Join-Path $tmpRoot "build\CMakeFiles"
    New-Item -ItemType Directory -Force -Path $srcRunner, $buildCMake | Out-Null
    Set-Content -LiteralPath (Join-Path $srcRunner "a.cpp") -Value "// a" -Encoding ascii
    Set-Content -LiteralPath (Join-Path $srcRunner "b.cpp") -Value "// b" -Encoding ascii
    Set-Content -LiteralPath (Join-Path $buildCMake "build.make") -Value "a.cpp" -Encoding ascii
    $r = Invoke-Validator @("-SourceDir", (Join-Path $tmpRoot "src"), "-BuildDir", (Join-Path $tmpRoot "build"), "-SkipGeneratedCheck")
    Assert-Case "GLOB staleness rejected" ($r.ExitCode -eq 1 -and $r.Output -match "GLOB stale") $r.Output
} finally {
    Remove-Item -LiteralPath $tmpRoot -Recurse -Force -ErrorAction SilentlyContinue
}

# 5b. Script in docs/ai/tmp/ must fail (long-term scripts belong in tools/).
$tmpScript = Join-Path $ProjectRoot "docs\ai\tmp\prelaunch_test_tmp_entry.ps1"
try {
    Set-Content -LiteralPath $tmpScript -Value 'Write-Output "ok"' -Encoding ascii
    $r = Invoke-Validator @("-SourceDir", "scratch/vendor_unified/PS2Recomp", "-BuildDir", "scratch/build/PS2Recomp_unified_release_ltcg", "-ScriptPaths", $tmpScript)
    Assert-Case "tmp script rejected" ($r.ExitCode -eq 1 -and $r.Output -match "docs/ai/tmp") $r.Output
} finally {
    Remove-Item -LiteralPath $tmpScript -Force -ErrorAction SilentlyContinue
}

# 6. Live-origin: a live dir missing the generated parts must fail.
$liveTmp = Join-Path $ProjectRoot "docs\ai\tmp\prelaunch_live_test"
try {
    New-Item -ItemType Directory -Force -Path (Join-Path $liveTmp "ps2xRuntime\src\runner\generated") | Out-Null
    $r = Invoke-Validator @("-SourceDir", "scratch/vendor_unified/PS2Recomp", "-BuildDir", "scratch/build/PS2Recomp_unified_release_ltcg", "-LiveGeneratedDir", $liveTmp)
    Assert-Case "stale live-origin rejected" ($r.ExitCode -eq 1 -and $r.Output -match "live-origin") $r.Output
} finally {
    Remove-Item -LiteralPath $liveTmp -Recurse -Force -ErrorAction SilentlyContinue
}

# 7. Control: canonical tree + canonical build dir must pass.
if (Test-Path -LiteralPath "scratch\build\PS2Recomp_unified_release_ltcg\CMakeCache.txt") {
    $r = Invoke-Validator @("-SourceDir", "scratch/vendor_unified/PS2Recomp", "-BuildDir", "scratch/build/PS2Recomp_unified_release_ltcg")
    Assert-Case "canonical control passes" ($r.ExitCode -eq 0 -and $r.Output -match "PASS") $r.Output
} else {
    Write-Output "SKIP: canonical build dir absent"
}

Write-Output "prelaunch_check tests: $($script:passed) passed, $($script:failed) failed"
if ($script:failed -gt 0) { exit 1 }
exit 0
