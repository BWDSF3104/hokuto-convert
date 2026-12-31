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
        slug = $name; run_id = "$name-$('a' * 24)"; mode = "ggpo_2seat"; target_frames = 9000; nat_mode = "off"
        capture_frames = ($frames -join ",")
        capture_conditions = [ordered]@{ frames = $frames; count = $frames.Count; target_frames = 9000; state_load_at = 4200; state_load_path = "C:\Build\HokutoConvert\scratch\runs\vs2p\asset_vs2p_charselect_p2.bin" }
        seat_configuration = [ordered]@{ seats = 2; frame_delay = 2 }
        inputs = [ordered]@{ p1_sha256 = ("A" * 64); p2_sha256 = ("B" * 64) }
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
        # Settled captures: resim=true (final capture during re-simulation).
        $tagLines = @($frames | ForEach-Object { '{"frame":' + $_ + ',"predicted":false,"resim":true}' })
        Set-Content -LiteralPath (Join-Path (Join-Path $dir "seat$seat") "capture_tags.json") -Value $tagLines -Encoding utf8
        if ($tamperHash -and $caps.Count -gt 0) { $caps[0].sha256 = "B" * 64 }
        $logLines = @("[ggpo:event] code=1003", "[online] battle entry frame=6000 session established", "[online] loop end frames=9000 inBattle=1")
        if ($withRollback) {
            $logLines += "[ggpo:rollback] seat=$seat loaded=6560 lastSaved=6570 depth=6"
            $logLines += "[ggpo:rollback] seat=$seat loaded=6600 lastSaved=6607 depth=7"
        }
        Set-Content -LiteralPath (Join-Path $dir "seat${seat}_err.log") -Value $logLines -Encoding utf8
        Set-Content -LiteralPath (Join-Path $dir "seat${seat}_out.log") -Value "[gs-backend] mode=gpu" -Encoding utf8
        $seats += [ordered]@{ seat = $seat; exit = 0; pass = $true; rollback_lines = $(if ($withRollback) { 1 } else { 0 }); loop_end_frames = 9000; captures = $caps }
    }
    $summary = [ordered]@{ slug = $name; run_id = "$name-$('a' * 24)"; result = "PASS"; seats = $seats }
    $summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "run_summary.json") -Encoding utf8
    return $dir
}

function Invoke-Gate([string]$dir, [string]$refDir = "") {
    $args = @("-NoProfile", "-File", $gate, "-EvidenceDir", $dir)
    if (-not [string]::IsNullOrWhiteSpace($refDir)) { $args += @("-ReferenceDir", $refDir) }
    & pwsh @args *> $null
    return $LASTEXITCODE
}

$goodFrames = @("4500", "6000", "6520", "6540", "6559", "6560", "6561", "6571", "6580", "6599", "6600", "6601", "6608", "6700", "8990")
$dir = New-Fixture "good" $goodFrames "normal" $true $false
$refDir = New-Fixture "ref" $goodFrames "normal" $true $false
Assert ((Invoke-Gate $dir $refDir) -eq 0) "normal fixture PASS (with reference)"
$goodGate = Get-Content -LiteralPath (Join-Path $dir "gate_result.json") -Raw | ConvertFrom-Json
Assert ((Invoke-Gate $dir) -ne 0) "no reference dir -> FAIL (comparison required)"
$divRef = New-Fixture "divref" $goodFrames "darkgray" $true $false
Assert ((Invoke-Gate $dir $divRef) -ne 0) "divergent reference -> FAIL"
# CPU-battle (non-VS2P) scenario must FAIL: wrong asset / StateLoadAt.
$cpuDir = Join-Path $env:TEMP "visual_gate_test_cpu"
if (Test-Path -LiteralPath $cpuDir) { Remove-Item -LiteralPath $cpuDir -Recurse -Force }
Copy-Item -LiteralPath $dir -Destination $cpuDir -Recurse
$cpuManifest = Get-Content -LiteralPath (Join-Path $cpuDir "manifest.json") -Raw | ConvertFrom-Json
$cpuManifest.capture_conditions.state_load_at = 4400
$cpuManifest.capture_conditions.state_load_path = "C:\Build\HokutoConvert\scratch\runs\vs2p\asset_4400_vs2p_p2.bin"
$cpuManifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $cpuDir "manifest.json") -Encoding utf8
Assert ((Invoke-Gate $cpuDir $refDir) -ne 0) "non-VS2P (4400 asset) -> FAIL"
# Scenario mismatch: same images, but reference target_frames differs.
$mismatchRef = Join-Path $env:TEMP "visual_gate_test_mismatchref_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
Copy-Item -LiteralPath $refDir -Destination $mismatchRef -Recurse
$mismatchManifest = Get-Content -LiteralPath (Join-Path $mismatchRef "manifest.json") -Raw | ConvertFrom-Json
$mismatchManifest.target_frames = 8000
$mismatchManifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $mismatchRef "manifest.json") -Encoding utf8
Assert ((Invoke-Gate $dir $mismatchRef) -ne 0) "scenario target_frames mismatch -> FAIL"
Assert ($goodGate.verdict -eq "PASS") "normal gate_result.json PASS"
# Representative-frame discrimination is only valid when every capture
# carries mechanical stats: 2 seats x 13 captures.
Assert (@($goodGate.png_stats.PSObject.Properties).Count -eq 30) "png_stats covers every capture (@($goodGate.png_stats.PSObject.Properties).Count/30)"
Assert ($goodGate.run_id -eq "good-$('a' * 24)") "gate_result records run_id"
$selPath = Join-Path $dir "visual_selection.json"
Assert (Test-Path -LiteralPath $selPath) "visual_selection.json written"
if (Test-Path -LiteralPath $selPath) {
    $sel = Get-Content -LiteralPath $selPath -Raw | ConvertFrom-Json
    $ids = @($sel.points | ForEach-Object { $_.point_id })
    Assert ($ids -contains "seat1-menu" -and $ids -contains "seat1-battle_entry" -and $ids -contains "seat1-rollback_before" -and $ids -contains "seat1-rollback_after" -and $ids -contains "seat1-final" -and $ids -contains "seat1-danger") "visual_selection covers fixed points + danger (seat1)"
    Assert ($ids -contains "seat2-danger") "visual_selection includes seat2 danger"
}

$missingLoopDir = Join-Path $env:TEMP "visual_gate_test_missingloop_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
Copy-Item -LiteralPath $dir -Destination $missingLoopDir -Recurse
$missingLoopSummaryPath = Join-Path $missingLoopDir "run_summary.json"
$missingLoopSummary = Get-Content -LiteralPath $missingLoopSummaryPath -Raw | ConvertFrom-Json
foreach ($seat in $missingLoopSummary.seats) { $seat.PSObject.Properties.Remove("loop_end_frames") }
$missingLoopSummary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $missingLoopSummaryPath -Encoding utf8
Assert ((Invoke-Gate $missingLoopDir) -ne 0) "missing loop_end_frames FAIL"

$noCapturesDir = Join-Path $env:TEMP "visual_gate_test_nocaptures_$([guid]::NewGuid().ToString('N').Substring(0, 8))"
Copy-Item -LiteralPath $dir -Destination $noCapturesDir -Recurse
$noCapturesSummaryPath = Join-Path $noCapturesDir "run_summary.json"
$noCapturesSummary = Get-Content -LiteralPath $noCapturesSummaryPath -Raw | ConvertFrom-Json
foreach ($seat in $noCapturesSummary.seats) { $seat.captures = @() }
$noCapturesSummary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $noCapturesSummaryPath -Encoding utf8
Assert ((Invoke-Gate $noCapturesDir) -ne 0) "zero captures FAIL"

$dir = New-Fixture "blackfinal" $goodFrames "black" $true $false
Assert ((Invoke-Gate $dir) -ne 0) "black final frame FAIL"
Assert ((Get-Content -LiteralPath (Join-Path $dir "gate_result.json") -Raw | ConvertFrom-Json).verdict -eq "FAIL") "black final gate_result.json FAIL"

# Normal dark frame (fade-mid-like, mean ~14) must not false-FAIL.
$dir = New-Fixture "darknormal" $goodFrames "dark" $true $false
$darkRef = New-Fixture "darkref" $goodFrames "dark" $true $false
Assert ((Invoke-Gate $dir $darkRef) -eq 0) "dark-but-normal final frame PASS"

# Dark-gray steady point (mean 9) must FAIL unconditionally.
$dir = New-Fixture "darkgray" $goodFrames "darkgray" $true $false
Assert ((Invoke-Gate $dir) -ne 0) "dark-gray final frame FAIL"

$dir = New-Fixture "norollback" $goodFrames "normal" $false $false
Assert ((Invoke-Gate $dir) -ne 0) "missing rollback log FAIL"

$dir = New-Fixture "tampered" $goodFrames "normal" $true $true
Assert ((Invoke-Gate $dir) -ne 0) "tampered capture hash FAIL"

$dir = New-Fixture "nomenue" @("6520", "6540", "6560", "6580", "6600", "6700", "8990") "normal" $true $false
Assert ((Invoke-Gate $dir) -ne 0) "missing menu capture FAIL"

# Settled negative: all captures forward-only (resim=false) -> settled
# comparison count below minimum -> FAIL even though every capture is
# non-black.
$allPredDir = New-Fixture "allpred" $goodFrames "normal" $true $false
foreach ($seat in @(1, 2)) {
    $tagLines = @($goodFrames | ForEach-Object { '{"frame":' + $_ + ',"predicted":false,"resim":false}' })
    Set-Content -LiteralPath (Join-Path (Join-Path $allPredDir "seat$seat") "capture_tags.json") -Value $tagLines -Encoding utf8
}
Assert ((Invoke-Gate $allPredDir $refDir) -ne 0) "all-forward captures -> settled count FAIL"

# Settled negative: missing capture_tags.json -> settled count 0 -> FAIL.
$noTagDir = New-Fixture "notag" $goodFrames "normal" $true $false
foreach ($seat in @(1, 2)) { Remove-Item -LiteralPath (Join-Path (Join-Path $noTagDir "seat$seat") "capture_tags.json") -Force }
Assert ((Invoke-Gate $noTagDir $refDir) -ne 0) "missing capture_tags.json -> settled count FAIL"

if ($failed.Count -gt 0) { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
Write-Output "RESULT=ALL PASS"
exit 0
