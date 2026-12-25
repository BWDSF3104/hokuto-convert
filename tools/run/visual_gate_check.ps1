<#
.SYNOPSIS
    Mechanical visual-confirmation gate for a GGPO battle-route evidence
    directory. Fails (exit 1) unless every required point is present and
    non-black, rollback evidence exists, and manifest hashes match.
.DESCRIPTION
    Checks (all must pass):
      1. manifest.json and run_summary.json exist and parse.
      2. Capture points per seat (from manifest capture_frames): at least
         one menu/pre-battle frame (<=6000), one battle frame (>6501),
         one final frame (last capture >= target_frames-100), and at
         least 4 captures inside the rollback bracket window
         [6501, 6501+200].
      3. Every capture PNG exists for both seats and passes the
         universal hard rejects (design v4-v6 U1-U3, unified for all
         points in this wiring): mean luminance >= 10, black-pixel
         ratio < 0.85, distinct sampled colors > 16. Pure-black
         2328-byte frames fail. This applies to every capture point
         (menu, battle, final) unconditionally; this wiring grants
         NO fade allowance (stricter than the design v4-v6 transition
         allowance, which remains design-scope until implemented).
      4. Rollback evidence: at least one [ggpo:rollback] line in each
         seat err log (or run_summary rollback_lines >= 1 per seat).
      5. Manifest hash consistency: run_summary captures hashes/sizes
         match the PNG files on disk, and manifest exe sha256 is present.
    Writes gate_result.json into the evidence directory (the only file
    this script may write; captures/manifest/logs are never modified)
    and exits 0 (PASS) or 1 (FAIL). Default-on / performance-claim
    updates require a PASS gate_result.json for the cited evidence.
.PARAMETER EvidenceDir
    Evidence directory (e.g. scratch/evidence/<slug> or evidence/<slug>).
.LINK
    tools/run/ggpo_battle_visual_run.ps1
    tools/run/checkpoint_register.ps1
#>
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$EvidenceDir
)
$ErrorActionPreference = "Stop"
if (-not [System.IO.Path]::IsPathRooted($EvidenceDir)) {
    $EvidenceDir = Join-Path (Get-Location).Path $EvidenceDir
}
$failures = New-Object System.Collections.Generic.List[string]
$checks = @()
function Add-Check([string]$name, [bool]$ok, [string]$detail = "") {
    $checks += [ordered]@{ name = $name; ok = $ok; detail = $detail }
    if (-not $ok) { $failures.Add("${name}: $detail") }
    Write-Output ("visual-gate: {0} {1} {2}" -f $(if ($ok) { "PASS" } else { "FAIL" }), $name, $detail)
}

function Get-PngStats([string]$path) {
    Add-Type -AssemblyName System.Drawing
    $bmp = [System.Drawing.Bitmap]::FromFile($path)
    try {
        $sum = 0.0; $sumSq = 0.0; $n = 0; $blackCount = 0
        $colors = New-Object 'System.Collections.Generic.HashSet[string]'
        $stepX = [Math]::Max(1, [int]($bmp.Width / 160))
        $stepY = [Math]::Max(1, [int]($bmp.Height / 120))
        for ($y = 0; $y -lt $bmp.Height; $y += $stepY) {
            for ($x = 0; $x -lt $bmp.Width; $x += $stepX) {
                $c = $bmp.GetPixel($x, $y)
                $lum = 0.299 * $c.R + 0.587 * $c.G + 0.114 * $c.B
                $sum += $lum; $sumSq += $lum * $lum; $n++
                if ($lum -lt 8) { $blackCount++ }
                [void]$colors.Add("$($c.R),$($c.G),$($c.B)")
            }
        }
        $mean = $sum / [Math]::Max(1, $n)
        $var = [Math]::Max(0.0, ($sumSq / [Math]::Max(1, $n)) - $mean * $mean)
        return [ordered]@{ width = $bmp.Width; height = $bmp.Height; mean_lum = [Math]::Round($mean, 2); variance = [Math]::Round($var, 2); distinct_colors = $colors.Count; black_ratio = [Math]::Round($blackCount / [Math]::Max(1, $n), 4); samples = $n }
    } finally { $bmp.Dispose() }
}

$manifestPath = Join-Path $EvidenceDir "manifest.json"
$summaryPath = Join-Path $EvidenceDir "run_summary.json"
$manifest = $null; $summary = $null
if (Test-Path -LiteralPath $manifestPath) {
    try { $manifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json } catch { Add-Check "manifest-parse" $false $_.Exception.Message }
} else { Add-Check "manifest-exists" $false "manifest.json missing" }
if (Test-Path -LiteralPath $summaryPath) {
    try { $summary = Get-Content -LiteralPath $summaryPath -Raw | ConvertFrom-Json } catch { Add-Check "summary-parse" $false $_.Exception.Message }
} else { Add-Check "summary-exists" $false "run_summary.json missing" }

$captureFrames = @()
$targetFrames = 0
if ($manifest) {
    $captureFrames = @($manifest.capture_frames -split "," | ForEach-Object { [int]$_.Trim() })
    $targetFrames = [int]$manifest.target_frames
}
Add-Check "capture-points-menu" ($captureFrames | Where-Object { $_ -le 6000 }).Count -ge 1 "need a capture <=6000 (menu/pre-battle); have: $($captureFrames -join ',')"
Add-Check "capture-points-battle" ($captureFrames | Where-Object { $_ -gt 6501 -and $_ -lt $targetFrames }).Count -ge 1 "need a battle capture (>6501)"
Add-Check "capture-points-final" ($captureFrames.Count -ge 1 -and $captureFrames[-1] -ge $targetFrames - 100) "last capture $($captureFrames[-1]) must be >= target-100 ($($targetFrames - 100))"
Add-Check "capture-points-rollback-bracket" ($captureFrames | Where-Object { $_ -gt 6501 -and $_ -le 6701 }).Count -ge 4 "need >=4 captures in rollback bracket [6501,6701]; have: $(($captureFrames | Where-Object { $_ -gt 6501 -and $_ -le 6701 }) -join ',')"
Add-Check "manifest-exe-hash" ($manifest -and $manifest.exe.sha256 -and $manifest.exe.sha256.Length -eq 64) "manifest exe sha256 present"
Add-Check "summary-result-pass" ($summary -and $summary.result -eq "PASS") "run_summary result must be PASS"

$seatStats = @{}
if ($manifest -and $summary) {
    foreach ($seat in @(1, 2)) {
        $seatEntry = @($summary.seats | Where-Object { $_.seat -eq $seat }) | Select-Object -First 1
        $errLog = Join-Path $EvidenceDir "seat${seat}_err.log"
        $rollback = 0
        if (Test-Path -LiteralPath $errLog) {
            $rollback = @(Select-String -Path $errLog -Pattern "\[ggpo:rollback\]" -ErrorAction SilentlyContinue).Count
        }
        Add-Check "seat${seat}-rollback-log" ($rollback -ge 1) "[ggpo:rollback] lines in seat${seat}_err.log: $rollback"
        if ($seatEntry -and $seatEntry.captures) {
            foreach ($cap in $seatEntry.captures) {
                $file = Join-Path (Join-Path $EvidenceDir "seat$seat") $cap.name
                if (-not (Test-Path -LiteralPath $file)) {
                    Add-Check "seat${seat}-capture-exists:$($cap.name)" $false "missing file"
                    continue
                }
                $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash
                $size = (Get-Item -LiteralPath $file).Length
                Add-Check "seat${seat}-capture-hash:$($cap.name)" ($hash -eq $cap.sha256 -and $size -eq $cap.size) "hash/size mismatch vs run_summary"
                $stats = Get-PngStats $file
                $seatStats["seat${seat}:$($cap.name)"] = $stats
                $isBlack = ($stats.mean_lum -lt 10) -or ($stats.black_ratio -ge 0.85) -or ($stats.distinct_colors -le 16)
                $checkName = if ($cap -eq $seatEntry.captures[-1]) { "seat${seat}-final-nonblack:$($cap.name)" } else { "seat${seat}-capture-nonblack:$($cap.name)" }
                Add-Check $checkName (-not $isBlack) "mean_lum=$($stats.mean_lum) variance=$($stats.variance) colors=$($stats.distinct_colors) black_ratio=$($stats.black_ratio) size=$size"
            }
        } else {
            Add-Check "seat${seat}-captures-listed" $false "run_summary has no captures for seat $seat"
        }
    }
}

$verdict = if ($failures.Count -eq 0) { "PASS" } else { "FAIL" }
$result = [ordered]@{
    slug = if ($manifest) { $manifest.slug } else { Split-Path $EvidenceDir -Leaf }
    checked_at = (Get-Date).ToString("o")
    verdict = $verdict
    evidence_dir = $EvidenceDir
    manifest_sha256 = if (Test-Path -LiteralPath $manifestPath) { (Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash } else { "" }
    target_frames = $targetFrames
    capture_frames = $captureFrames
    failures = @($failures)
    checks = $checks
    png_stats = $seatStats
}
$result | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $EvidenceDir "gate_result.json") -Encoding utf8
Write-Output "visual-gate: RESULT=$verdict evidence=$EvidenceDir failures=$($failures.Count)"
exit $(if ($verdict -eq "PASS") { 0 } else { 1 })
