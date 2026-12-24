# tools/rollback_gate/tests/test_visual_gate_report.ps1 - Automated tests
# for tools/rollback_gate/visual_gate_report.ps1. Run from the repo root:
#   pwsh -NoProfile -File tools/rollback_gate/tests/test_visual_gate_report.ps1
# Fixtures are generated PNGs (noise > 10000 bytes for non-black, solid
# black ~2328 bytes); only size/hash/distinctness matter to the gate.
# Exits 0 only when every case behaves as expected.
$ErrorActionPreference = "Stop"
$ProjectRoot = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
Set-Location -LiteralPath $ProjectRoot
$gate = Join-Path $ProjectRoot "tools\rollback_gate\visual_gate_report.ps1"
$script:passed = 0; $script:failed = 0
function Assert-Case([string]$Name, [bool]$Condition, [string]$Detail = "") {
    if ($Condition) { Write-Output "PASS: $Name"; $script:passed++ }
    else { Write-Output "FAIL: $Name $Detail"; $script:failed++ }
}
function New-Png([string]$Path, [bool]$Black, [int]$Seed) {
    $rnd = New-Object System.Random $Seed
    $bmp = New-Object System.Drawing.Bitmap 640, 478
    for ($y = 0; $y -lt 478; $y++) {
        for ($x = 0; $x -lt 640; $x++) {
            if ($Black) { $bmp.SetPixel($x, $y, [System.Drawing.Color]::Black) }
            else { $bmp.SetPixel($x, $y, [System.Drawing.Color]::FromArgb($rnd.Next(256), $rnd.Next(256), $rnd.Next(256))) }
        }
    }
    $bmp.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}
function Invoke-Gate([string]$Dir) {
    $outFile = Join-Path $env:TEMP "visual_gate_test_out.txt"
    $errFile = Join-Path $env:TEMP "visual_gate_test_err.txt"
    $p = Start-Process -FilePath "pwsh" -ArgumentList @("-NoProfile", "-File", $gate, "-CaptureDir", $Dir) `
        -RedirectStandardOutput $outFile -RedirectStandardError $errFile -PassThru -NoNewWindow -Wait
    $out = ((Get-Content -LiteralPath $outFile -Raw -ErrorAction SilentlyContinue) +
            (Get-Content -LiteralPath $errFile -Raw -ErrorAction SilentlyContinue))
    return @{ ExitCode = $p.ExitCode; Output = $out }
}
$fixtureRoot = Join-Path $ProjectRoot "docs\ai\tmp\visual_gate_test"
try {
    # Good case: menu 5000, battle 9000, final 10000 distinct noise +
    # rollback set depth 4 with pre == post bytes.
    $good = Join-Path $fixtureRoot "good"
    New-Item -ItemType Directory -Force -Path $good | Out-Null
    New-Png (Join-Path $good "capture_f5000.png") $false 1
    New-Png (Join-Path $good "capture_f9000.png") $false 2
    New-Png (Join-Path $good "capture_f10000.png") $false 3
    New-Png (Join-Path $good "capture_rb_pre_9000.png") $false 4
    Copy-Item -LiteralPath (Join-Path $good "capture_rb_pre_9000.png") -Destination (Join-Path $good "capture_rb_post_9000.png") -Force
    New-Png (Join-Path $good "capture_rb_load_8996.png") $false 5
    $r = Invoke-Gate $good
    Assert-Case "good set passes mechanically" ($r.ExitCode -eq 0 -and $r.Output -match "mechanical: PASS") $r.Output

    # Black battle point must fail.
    $black = Join-Path $fixtureRoot "black"
    New-Item -ItemType Directory -Force -Path $black | Out-Null
    Copy-Item -Path (Join-Path $good "*") -Destination $black -Recurse -Force
    New-Png (Join-Path $black "capture_f9000.png") $true 6
    $r = Invoke-Gate $black
    Assert-Case "black battle rejected" ($r.ExitCode -eq 1 -and $r.Output -match "mechanical: FAIL") $r.Output

    # Missing battle point (>=9000) must fail.
    $missing = Join-Path $fixtureRoot "missing"
    New-Item -ItemType Directory -Force -Path $missing | Out-Null
    Copy-Item -Path (Join-Path $good "*") -Destination $missing -Recurse -Force
    Remove-Item -LiteralPath (Join-Path $missing "capture_f9000.png"), (Join-Path $missing "capture_f10000.png") -Force
    $r = Invoke-Gate $missing
    Assert-Case "missing battle rejected" ($r.ExitCode -eq 1 -and $r.Output -match "FAIL") $r.Output

    # Missing rollback set must fail.
    $noRb = Join-Path $fixtureRoot "no_rb"
    New-Item -ItemType Directory -Force -Path $noRb | Out-Null
    Copy-Item -Path (Join-Path $good "capture_f*.png") -Destination $noRb -Recurse -Force
    $r = Invoke-Gate $noRb
    Assert-Case "missing rollback set rejected" ($r.ExitCode -eq 1 -and $r.Output -match "mechanical: FAIL") $r.Output
} finally {
    Remove-Item -LiteralPath $fixtureRoot -Recurse -Force -ErrorAction SilentlyContinue
}
Write-Output "visual_gate_report tests: $($script:passed) passed, $($script:failed) failed"
if ($script:failed -gt 0) { exit 1 }
exit 0
