<#
.SYNOPSIS
    Tests for tools/run/visual_gate_check.ps1 using synthetic fixtures in
    %TEMP% (no runner, no build). Normal fixture must PASS; black-final,
    missing-rollback, tampered-hash and missing-menu fixtures must FAIL.
#>
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$gate = Join-Path $root "tools\run\visual_gate_check.ps1"
$failed = @()
function Assert([bool]$cond, [string]$name) {
    if ($cond) { Write-Output "PASS: $name" } else { Write-Output "FAIL: $name"; $script:failed += $name }
}
Add-Type -AssemblyName System.Drawing

function New-Png([string]$path, [string]$mode) {
    $bmp = New-Object System.Drawing.Bitmap 640, 478
    for ($y = 0; $y -lt $bmp.Height; $y++) {
        for ($x = 0; $x -lt $bmp.Width; $x++) {
            switch ($mode) {
                "black" { $c = [System.Drawing.Color]::Black }
                # Normal dark frame (fade mid-like): mean ~14, many colors, black_ratio 0.
                # Vary by sampled-grid index (step 4/3) so sampled colors stay > 8.
                "dark" { $c = [System.Drawing.Color]::FromArgb(10 + (($x / 4) % 8), 12 + (($y / 3) % 6), 11) }
                # Dark gray steady point: mean 9 < 10 -> must FAIL.
                "darkgray" { $c = [System.Drawing.Color]::FromArgb(9, 9, 9) }
                default { $c = [System.Drawing.Color]::FromArgb(40 + ($x % 160), 60 + ($y % 140), 120) }
            }
            $bmp.SetPixel($x, $y, $c)
        }
    }
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}

function New-Fixture([string]$name, [string[]]$frames, [string]$finalMode, [bool]$withRollback, [bool]$tamperHash) {
    $dir = Join-Path $env:TEMP "visual_gate_test_$name"
    if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
    New-Item -ItemType Directory -Force -Path (Join-Path $dir "seat1"), (Join-Path $dir "seat2") | Out-Null
    $manifest = [ordered]@{
        slug = $name; target_frames = 9000; nat_mode = "off"
        capture_frames = ($frames -join ",")
        exe = [ordered]@{ sha256 = ("A" * 64); size = 1 }
    }
    $manifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $dir "manifest.json") -Encoding utf8
    $seats = @()
    foreach ($seat in @(1, 2)) {
        $caps = @()
        foreach ($f in $frames) {
            $isFinal = ($f -eq $frames[-1])
            New-Png (Join-Path (Join-Path $dir "seat$seat") "capture_f$f.png") $(if ($isFinal) { $finalMode } else { "normal" })
            $file = Join-Path (Join-Path $dir "seat$seat") "capture_f$f.png"
            $caps += [ordered]@{ name = "capture_f$f.png"; sha256 = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash; size = (Get-Item -LiteralPath $file).Length }
        }
        if ($tamperHash -and $caps.Count -gt 0) { $caps[0].sha256 = "B" * 64 }
        $logLines = @("[online] loop end frames=9000 inBattle=1")
        if ($withRollback) { $logLines += "[ggpo:rollback] seat=$seat loaded=2 lastSaved=8 depth=6" }
        Set-Content -LiteralPath (Join-Path $dir "seat${seat}_err.log") -Value $logLines -Encoding utf8
        Set-Content -LiteralPath (Join-Path $dir "seat${seat}_out.log") -Value "[gs-backend] mode=gpu" -Encoding utf8
        $seats += [ordered]@{ seat = $seat; exit = 0; pass = $true; rollback_lines = $(if ($withRollback) { 1 } else { 0 }); loop_end_frames = 9000; captures = $caps }
    }
    $summary = [ordered]@{ slug = $name; result = "PASS"; seats = $seats }
    $summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "run_summary.json") -Encoding utf8
    return $dir
}

function Invoke-Gate([string]$dir) {
    & pwsh -NoProfile -File $gate -EvidenceDir $dir *> $null
    return $LASTEXITCODE
}

$goodFrames = @("4500", "6000", "6520", "6540", "6560", "6580", "6600", "6700", "8990")
$dir = New-Fixture "good" $goodFrames "normal" $true $false
Assert ((Invoke-Gate $dir) -eq 0) "normal fixture PASS"
$goodGate = Get-Content -LiteralPath (Join-Path $dir "gate_result.json") -Raw | ConvertFrom-Json
Assert ($goodGate.verdict -eq "PASS") "normal gate_result.json PASS"
# Representative-frame discrimination is only valid when every capture
# carries mechanical stats: 2 seats x 9 captures.
Assert (@($goodGate.png_stats.PSObject.Properties).Count -eq 18) "png_stats covers every capture (@($goodGate.png_stats.PSObject.Properties).Count/18)"

$dir = New-Fixture "blackfinal" $goodFrames "black" $true $false
Assert ((Invoke-Gate $dir) -ne 0) "black final frame FAIL"
Assert ((Get-Content -LiteralPath (Join-Path $dir "gate_result.json") -Raw | ConvertFrom-Json).verdict -eq "FAIL") "black final gate_result.json FAIL"

# Normal dark frame (fade-mid-like, mean ~14) must not false-FAIL.
$dir = New-Fixture "darknormal" $goodFrames "dark" $true $false
Assert ((Invoke-Gate $dir) -eq 0) "dark-but-normal final frame PASS"

# Dark-gray steady point (mean 9) must FAIL unconditionally.
$dir = New-Fixture "darkgray" $goodFrames "darkgray" $true $false
Assert ((Invoke-Gate $dir) -ne 0) "dark-gray final frame FAIL"

$dir = New-Fixture "norollback" $goodFrames "normal" $false $false
Assert ((Invoke-Gate $dir) -ne 0) "missing rollback log FAIL"

$dir = New-Fixture "tampered" $goodFrames "normal" $true $true
Assert ((Invoke-Gate $dir) -ne 0) "tampered capture hash FAIL"

$dir = New-Fixture "nomenue" @("6520", "6540", "6560", "6580", "6600", "6700", "8990") "normal" $true $false
Assert ((Invoke-Gate $dir) -ne 0) "missing menu capture FAIL"

if ($failed.Count -gt 0) { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
Write-Output "RESULT=ALL PASS"
exit 0
