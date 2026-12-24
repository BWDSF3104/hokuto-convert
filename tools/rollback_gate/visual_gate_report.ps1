# tools/rollback_gate/visual_gate_report.ps1 - visual confirmation gate
# analyzer (screen-confirmation gate, user instruction 2026-12-24).
# Mechanical checks only: 3 capture points (menu / in-battle / final) must
# exist, be non-black (size > 10000 bytes; pure-black PNGs are 2328 bytes),
# and be pairwise distinct. Image discrimination (character / background /
# UI / corruption / freeze) is a human/agent step: this script writes a
# gate report with verdict=PENDING-IMAGE-REVIEW and exit 0 only when the
# mechanical checks pass. A default-ON decision requires the report to
# show PASS for all 3 points after image review (see
# docs/ai/reference/visual-gate-procedure.md). checksum equality alone
# never satisfies this gate.
param(
    [Parameter(Mandatory = $true)][string]$CaptureDir,
    [string]$ReportPath = ""
)
$ErrorActionPreference = "Stop"
if (-not (Test-Path -LiteralPath $CaptureDir)) { throw "capture dir missing: $CaptureDir" }
$files = @(Get-ChildItem -LiteralPath $CaptureDir -Filter "capture_f*.png" |
    Sort-Object { [int]($_.BaseName -replace '^capture_f', '') })
if ($files.Count -eq 0) { throw "no capture_f*.png in $CaptureDir" }
function New-Point([string]$Label, $File) {
    if ($null -eq $File) {
        return [pscustomobject]@{ Label = $Label; File = ""; Size = 0; Hash = ""; Mechanical = "FAIL-MISSING" }
    }
    $hash = (Get-FileHash -LiteralPath $File.FullName -Algorithm SHA256).Hash
    $ok = $File.Length -gt 10000
    return [pscustomobject]@{ Label = $Label; File = $File.Name; Size = $File.Length; Hash = $hash; Mechanical = $(if ($ok) { "PASS" } else { "FAIL-BLACK-OR-TINY" }) }
}
# Rollback points (PS2X_ROLLBACK_CAPTURE): capture_rb_pre_<lastSaved>,
# capture_rb_load_<loaded>, capture_rb_post_<lastSaved>. Depth =
# lastSaved - loaded. At least one complete set with depth >= 4 is
# required; pre and post must be byte-identical (deterministic
# re-execution) and non-black.
$rbFiles = @(Get-ChildItem -LiteralPath $CaptureDir -Filter "capture_rb_*.png" -ErrorAction SilentlyContinue)
$rbSets = @()
foreach ($pre in ($rbFiles | Where-Object { $_.BaseName -match '^capture_rb_pre_(\d+)$' })) {
    $lastSaved = [int]($pre.BaseName -replace '^capture_rb_pre_', '')
    $load = $rbFiles | Where-Object { $_.BaseName -match '^capture_rb_load_(\d+)$' } | ForEach-Object {
        $loaded = [int]($_.BaseName -replace '^capture_rb_load_', '')
        if ($lastSaved - $loaded -ge 4) { $_ }
    } | Select-Object -First 1
    $post = $rbFiles | Where-Object { $_.BaseName -eq "capture_rb_post_$lastSaved" } | Select-Object -First 1
    if ($null -ne $load -and $null -ne $post) {
        $rbSets += [pscustomobject]@{
            Pre = $pre; Load = $load; Post = $post
            Depth = $lastSaved - ([int]($load.BaseName -replace '^capture_rb_load_', ''))
        }
    }
}
# Point 1 (menu): first non-tiny capture at or after tick 4250.
$menu = $files | Where-Object { ([int]($_.BaseName -replace '^capture_f', '')) -ge 4250 -and $_.Length -gt 10000 } | Select-Object -First 1
# Point 2 (in-battle): first non-tiny capture at or after tick 9000.
$battle = $files | Where-Object { ([int]($_.BaseName -replace '^capture_f', '')) -ge 9000 -and $_.Length -gt 10000 } | Select-Object -First 1
# Point 3 (final): last capture of the run.
$final = $files[$files.Count - 1]
$points = @((New-Point "menu" $menu), (New-Point "in-battle" $battle), (New-Point "final" $final))
$distinct = $points.Count -eq 3 -and ($points[0].Hash -ne $points[1].Hash) -and ($points[1].Hash -ne $points[2].Hash) -and ($points[0].Hash -ne $points[2].Hash)
$rbMechanical = $rbSets.Count -ge 1
$rbLines = @()
foreach ($s in $rbSets) {
    $preHash = (Get-FileHash -LiteralPath $s.Pre.FullName -Algorithm SHA256).Hash
    $loadHash = (Get-FileHash -LiteralPath $s.Load.FullName -Algorithm SHA256).Hash
    $postHash = (Get-FileHash -LiteralPath $s.Post.FullName -Algorithm SHA256).Hash
    $ok = $s.Pre.Length -gt 10000 -and $s.Load.Length -gt 10000 -and $s.Post.Length -gt 10000 -and ($preHash -eq $postHash)
    $rbMechanical = $rbMechanical -and $ok
    $rbLines += "rollback depth=$($s.Depth): pre=$($s.Pre.Name) size=$($s.Pre.Length) sha256=$preHash | load=$($s.Load.Name) size=$($s.Load.Length) sha256=$loadHash | post=$($s.Post.Name) size=$($s.Post.Length) sha256=$postHash | pre_eq_post=$($preHash -eq $postHash) mechanical=$(if ($ok) { 'PASS' } else { 'FAIL' }) verdict=PENDING-IMAGE-REVIEW"
}
$mechanicalPass = ($points | Where-Object { $_.Mechanical -ne "PASS" }).Count -eq 0 -and $distinct -and $rbMechanical
$lines = @(
    "visual gate report - $((Get-Date).ToString('yyyy-MM-dd HH:mm:ss'))",
    "capture dir: $CaptureDir",
    "captures: $($files.Count)",
    ""
)
foreach ($p in $points) {
    $lines += "point $($p.Label): file=$($p.File) size=$($p.Size) sha256=$($p.Hash) mechanical=$($p.Mechanical) verdict=PENDING-IMAGE-REVIEW"
}
$lines += "distinct: $distinct"
$lines += "rollback sets: $($rbSets.Count) (depth >= 4 required)"
$lines += $rbLines
$lines += "mechanical: $(if ($mechanicalPass) { 'PASS' } else { 'FAIL' })"
$lines += "gate: $(if ($mechanicalPass) { 'PENDING-IMAGE-REVIEW (agent must view all points and record PASS/FAIL per point)' } else { 'FAIL' })"
if ($ReportPath -eq "") { $ReportPath = Join-Path $CaptureDir "gate_report.txt" }
Set-Content -LiteralPath $ReportPath -Value $lines -Encoding UTF8
$lines | ForEach-Object { Write-Output $_ }
if (-not $mechanicalPass) { exit 1 }
