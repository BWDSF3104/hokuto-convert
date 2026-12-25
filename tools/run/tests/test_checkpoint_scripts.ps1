<#
.SYNOPSIS
    Tests for checkpoint_register / checkpoint_verify / checkpoint_tag.
    Fixtures are synthetic evidence dirs in %TEMP% with a real PASS
    visual_gate_check result; no runner, no build, no real tag creation.
#>
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$gate = Join-Path $root "tools\run\visual_gate_check.ps1"
$register = Join-Path $root "tools\run\checkpoint_register.ps1"
$verify = Join-Path $root "tools\run\checkpoint_verify.ps1"
$tag = Join-Path $root "tools\run\checkpoint_tag.ps1"
$failed = @()
function Assert([bool]$cond, [string]$name) {
    if ($cond) { Write-Output "PASS: $name" } else { Write-Output "FAIL: $name"; $script:failed += $name }
}
function Invoke-Script([string]$script, [string[]]$scriptArgs) {
    & pwsh -NoProfile -File $script @scriptArgs *> $null
    return $LASTEXITCODE
}
Add-Type -AssemblyName System.Drawing
function New-Png([string]$path) {
    $bmp = New-Object System.Drawing.Bitmap 640, 478
    for ($y = 0; $y -lt $bmp.Height; $y++) {
        for ($x = 0; $x -lt $bmp.Width; $x++) { $bmp.SetPixel($x, $y, [System.Drawing.Color]::FromArgb(40 + ($x % 160), 60 + ($y % 140), 120)) }
    }
    $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
}
function Write-TestBinding([string]$dir, [string]$name) {
    . (Join-Path $root "tools\run\binding_util.ps1")
    $summary = Get-Content -LiteralPath (Join-Path $dir "run_summary.json") -Raw | ConvertFrom-Json
    $seatLogs = @()
    foreach ($seat in @(1, 2)) {
        $entry = [ordered]@{ seat = $seat }
        foreach ($kind in @("out", "err")) {
            $info = Get-FileHashInfo (Join-Path $dir "seat${seat}_${kind}.log")
            $entry["${kind}_sha256"] = $info.sha256; $entry["${kind}_size"] = $info.size
        }
        $seatLogs += $entry
    }
    $caps = @()
    foreach ($seatEntry in @($summary.seats)) {
        foreach ($cap in @($seatEntry.captures)) {
            $caps += [ordered]@{ seat = $seatEntry.seat; name = $cap.name; sha256 = $cap.sha256; size = $cap.size }
        }
    }
    $binding = [ordered]@{
        run_id = "$name-$('b' * 24)"; slug = $name
        manifest_sha256 = (Get-FileHash -LiteralPath (Join-Path $dir "manifest.json") -Algorithm SHA256).Hash
        gate_result_sha256 = (Get-FileHash -LiteralPath (Join-Path $dir "gate_result.json") -Algorithm SHA256).Hash
        run_summary_sha256 = (Get-FileHash -LiteralPath (Join-Path $dir "run_summary.json") -Algorithm SHA256).Hash
        exe_sha256 = ("A" * 64); seat_logs = $seatLogs; captures = $caps
    }
    $binding["binding_hash"] = Get-BindingHash $binding
    $binding | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "run_binding.json") -Encoding utf8
}

function New-Fixture([string]$name, [string]$route) {
    $dir = Join-Path $env:TEMP "checkpoint_test_$name"
    if (Test-Path -LiteralPath $dir) { Remove-Item -LiteralPath $dir -Recurse -Force }
    New-Item -ItemType Directory -Force -Path (Join-Path $dir "seat1"), (Join-Path $dir "seat2") | Out-Null
    $frames = @("4500", "6000", "6520", "6540", "6560", "6580", "6600", "6700", "8990")
    $manifest = [ordered]@{ slug = $name; run_id = "$name-$('b' * 24)"; target_frames = 9000; nat_mode = "off"; capture_frames = ($frames -join ",")
        exe = [ordered]@{ sha256 = ("A" * 64); size = 1 }; git_main_head = "8b09f0ff93021941414a6a160d17d3ca253fed36"; git_vendor_head = "ea776c2" }
    if ($route -eq "demo") { $manifest.route = "demo" }
    $manifest | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $dir "manifest.json") -Encoding utf8
    $seats = @()
    foreach ($seat in @(1, 2)) {
        $caps = @()
        foreach ($f in $frames) {
            $file = Join-Path (Join-Path $dir "seat$seat") "capture_f$f.png"
            New-Png $file
            $caps += [ordered]@{ name = "capture_f$f.png"; sha256 = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash; size = (Get-Item -LiteralPath $file).Length }
        }
        if ($route -eq "demo") {
            Set-Content -LiteralPath (Join-Path $dir "seat${seat}_err.log") -Value @("[online] loop end frames=9000 inBattle=0") -Encoding utf8
            $seats += [ordered]@{ seat = $seat; exit = 0; pass = $true; session_established = 0; rollback_lines = 0; loop_end_frames = 9000; captures = $caps }
        } else {
            Set-Content -LiteralPath (Join-Path $dir "seat${seat}_err.log") -Value @("[ggpo:event] code=1003", "[online] battle entry frame=7000 session established", "[ggpo:rollback] seat=$seat loaded=6560 lastSaved=6570 depth=6", "[online] loop end frames=9000 inBattle=1") -Encoding utf8
            $seats += [ordered]@{ seat = $seat; exit = 0; pass = $true; session_established = 1; rollback_lines = 1; loop_end_frames = 9000; captures = $caps }
        }
        Set-Content -LiteralPath (Join-Path $dir "seat${seat}_out.log") -Value "[gs-backend] mode=gpu" -Encoding utf8
    }
    ([ordered]@{ slug = $name; run_id = "$name-$('b' * 24)"; result = "PASS"; seats = $seats }) | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "run_summary.json") -Encoding utf8
    # Battle fixtures must pass the battle gate; demo fixtures do not
    # (the battle gate requires rollback/session evidence). Record the
    # code in a script variable: Assert output would pollute the return.
    $script:lastGateCode = Invoke-Script $gate @("-EvidenceDir", $dir)
    Write-TestBinding $dir $name
    return $dir
}

$ledger = Join-Path $env:TEMP "checkpoint_test_ledger.json"
if (Test-Path -LiteralPath $ledger) { Remove-Item -LiteralPath $ledger -Force }
$battleDir = New-Fixture "battle_cp" "battle"
Assert ($script:lastGateCode -eq 0) "fixture battle_cp gate PASS"
Assert ((Invoke-Script $register @("-EvidenceDir", $battleDir, "-RouteKind", "battle", "-LedgerPath", $ledger)) -eq 0) "register battle PASS"
Assert ((Invoke-Script $register @("-EvidenceDir", $battleDir, "-RouteKind", "battle", "-LedgerPath", $ledger)) -ne 0) "duplicate slug rejected"
Assert ((Invoke-Script $verify @("-LedgerPath", $ledger)) -eq 0) "verify PASS"
Assert ((Invoke-Script $tag @("-Slug", "battle_cp", "-LedgerPath", $ledger, "-DryRun", "-Date", "20261224")) -eq 0) "tag DryRun battle OK"
# tamper a capture -> verify must fail
$cap = Join-Path $battleDir "seat1\capture_f8990.png"
Copy-Item -LiteralPath $cap -Destination "$cap.bak"
[System.IO.File]::AppendAllText($cap, "x")  # corrupt hash + size deterministically
Assert ((Invoke-Script $verify @("-LedgerPath", $ledger)) -ne 0) "verify FAIL after capture tamper"
Copy-Item -LiteralPath "$cap.bak" -Destination $cap -Force
Assert ((Invoke-Script $verify @("-LedgerPath", $ledger)) -eq 0) "verify PASS after restore"

# demo evidence: battle registration rejected, demo registration OK, recovery tag rejected
$demoDir = New-Fixture "demo_cp" "demo"
Assert ((Invoke-Script $register @("-EvidenceDir", $demoDir, "-RouteKind", "battle", "-LedgerPath", $ledger)) -ne 0) "demo evidence rejected as battle"
Assert ((Invoke-Script $register @("-EvidenceDir", $demoDir, "-RouteKind", "demo", "-LedgerPath", $ledger)) -eq 0) "register demo OK"
Assert ((Invoke-Script $register @("-EvidenceDir", $battleDir, "-RouteKind", "demo", "-LedgerPath", $ledger)) -ne 0) "battle evidence rejected as demo (metadata-derived)"
$tagOut = & pwsh -NoProfile -File $tag -Slug "demo_cp" -LedgerPath $ledger -DryRun -Date "20261224" 2>&1 | Out-String
Assert ($tagOut -match "checkpoint/demo-visual-20261224") "demo tag name is demo-visual (not recovery)"
Assert ((Invoke-Script $tag @("-Slug", "missing", "-LedgerPath", $ledger, "-DryRun")) -ne 0) "tag missing slug FAIL"

# generated-part archive: register copies parts, verify checks archive hashes
$genDir = Join-Path $env:TEMP "checkpoint_test_generated"
if (Test-Path -LiteralPath $genDir) { Remove-Item -LiteralPath $genDir -Recurse -Force }
New-Item -ItemType Directory -Force -Path $genDir | Out-Null
$parts = @()
foreach ($pn in @("ps2_recompiled_functions_part_000.cpp", "ps2_recompiled_functions_part_001.cpp")) {
    Set-Content -LiteralPath (Join-Path $genDir $pn) -Value "// $pn" -Encoding ascii
    $parts += [ordered]@{ name = $pn; sha256 = (Get-FileHash -LiteralPath (Join-Path $genDir $pn) -Algorithm SHA256).Hash; size = 1 }
}
$archDir = New-Fixture "archive_cp" "battle"
$am = Get-Content -LiteralPath (Join-Path $archDir "manifest.json") -Raw | ConvertFrom-Json
$am | Add-Member -NotePropertyName generated_parts -NotePropertyValue $parts -Force
$am | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $archDir "manifest.json") -Encoding utf8
    $null = Invoke-Script $gate @("-EvidenceDir", $archDir)  # re-run gate after manifest edit
    Write-TestBinding $archDir "archive_cp"
$archiveLedger = Join-Path $env:TEMP "checkpoint_test_archive_ledger.json"
if (Test-Path -LiteralPath $archiveLedger) { Remove-Item -LiteralPath $archiveLedger -Force }
Assert ((Invoke-Script $register @("-EvidenceDir", $archDir, "-RouteKind", "battle", "-LedgerPath", $archiveLedger, "-GeneratedDir", $genDir)) -eq 0) "register archives generated parts"
Assert ((Invoke-Script $verify @("-LedgerPath", $archiveLedger)) -eq 0) "verify archive PASS"
[System.IO.File]::AppendAllText((Join-Path $archDir "archive\generated\ps2_recompiled_functions_part_000.cpp"), "x")
Assert ((Invoke-Script $verify @("-LedgerPath", $archiveLedger)) -ne 0) "verify FAIL after archive tamper"

if ($failed.Count -gt 0) { Write-Output "RESULT=FAIL ($($failed -join ', '))"; exit 1 }
Write-Output "RESULT=ALL PASS"
exit 0
