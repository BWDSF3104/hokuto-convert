# tools/run/tests/test_visual_gate_depth_conditions.ps1 - depth>=4 and
# depth 7 strict brackets are PASS conditions (2026-12-29 user decision:
# GGPO_MAX_PREDICTION_FRAMES (8) is a structural cap, so depth maxes at 7).
# depth=1-only and depth>=4-only fixtures must FAIL. Fixtures reuse real
# captures from hist_current_ggpo_livegen_114_r8 (read-only source).
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.Parent.FullName
$src = "\\192.168.2.114\Build\jobs\hist_current_ggpo_livegen_114_r8\hist_current_ggpo_livegen_114_r8"
$base = Join-Path $root "docs\ai\tmp\gate-depth-fixture"
if (Test-Path -LiteralPath $base) { Remove-Item -LiteralPath $base -Recurse -Force }

function New-Fixture([string]$Name, [array]$Seat1Events, [array]$Seat2Events) {
    $dir = Join-Path $base $Name
    New-Item -ItemType Directory -Path $dir -Force | Out-Null
    $frames = @(1000, 6000, 6501, 6502, 6503, 6504, 13990)
    $captures = @()
    foreach ($seat in @(1, 2)) {
        New-Item -ItemType Directory -Path (Join-Path $dir "seat$seat") -Force | Out-Null
        foreach ($f in $frames) {
            Copy-Item -LiteralPath (Join-Path $src "seat$seat\capture_f${f}.png") -Destination (Join-Path $dir "seat$seat\capture_f${f}.png") -Force
        }
        $capList = @()
        foreach ($f in $frames) {
            $file = Join-Path $dir "seat$seat\capture_f${f}.png"
            $capList += [ordered]@{ name = "capture_f${f}.png"; sha256 = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash; size = (Get-Item -LiteralPath $file).Length }
        }
        $events = if ($seat -eq 1) { $Seat1Events } else { $Seat2Events }
        $errLog = Join-Path $dir "seat${seat}_err.log"
        $lines = @("[online] battle entry frame=5501 session established", "[online] loop end frames=14000 inBattle=1", "[ggpo:event] code=1003")
        if ($events.Count -eq 0) { $lines += "[ggpo:rollback] seat=$seat loaded=100 lastSaved=101 depth=1" }
        foreach ($e in $events) { $lines += "[ggpo:rollback] seat=$seat loaded=$($e.loaded) lastSaved=$($e.lastSaved) depth=$($e.depth)" }
        [System.IO.File]::WriteAllText($errLog, ($lines -join "`n") + "`n", [System.Text.UTF8Encoding]::new($false))
        Copy-Item -LiteralPath $errLog -Destination (Join-Path $dir "seat${seat}_out.log") -Force
        $captures += [ordered]@{ seat = $seat; exit = 0; session_frame = 5501; loop_end_frames = 14000; loop_end_found = $true; inBattle = $true; ggpo_event_1003 = 1; rollback_lines = $events.Count; rollback_events = $events; capture_count = $frames.Count; pass = $true; captures = $capList }
    }
    $manifest = [ordered]@{
        slug = $Name; run_id = "$Name-0123456789abcdef01234567"
        evidence_schema = "2"
        mode = "ggpo_2seat"
        capture_frames = ($frames -join ",")
        target_frames = 14000
        exe = [ordered]@{ path = "fixture.exe"; sha256 = ("0" * 64) }
        source_state = [ordered]@{ commit = "fixture"; date = "2026-12-28T00:00:00+09:00" }
        inputs = [ordered]@{ p1_sha256 = ("1" * 64); p2_sha256 = ("2" * 64) }
        capture_conditions = [ordered]@{ frames = $frames; count = $frames.Count; target_frames = 14000; state_load_at = 4200; state_load_path = "scratch\runs\vs2p\asset_vs2p_charselect_p2.bin" }
        seat_configuration = [ordered]@{ seats = 2 }
    }
    $summary = [ordered]@{ slug = $Name; run_id = $manifest.run_id; mode = "ggpo_2seat"; result = "PASS"; seats = $captures }
    $manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "manifest.json") -Encoding utf8
    $summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $dir "run_summary.json") -Encoding utf8
    return $dir
}

function Run-Gate([string]$Dir) {
    & pwsh -NoProfile -ExecutionPolicy Bypass -File (Join-Path $root "tools\run\visual_gate_check.ps1") -EvidenceDir $Dir -ReferenceDir $Dir > $null 2>&1
    return $LASTEXITCODE
}

$failures = @()
# depth 1 only: bracketed but depth conditions unmet -> FAIL
$d1 = New-Fixture "depth1-only" @(@{ loaded = 6502; lastSaved = 6503; depth = 1 }) @()
if ((Run-Gate $d1) -eq 0) { $failures += "depth1-only unexpectedly PASS" }
# depth 4 only -> FAIL (depth 7 missing)
$d4 = New-Fixture "depth4-only" @(@{ loaded = 6502; lastSaved = 6506; depth = 4 }) @()
if ((Run-Gate $d4) -eq 0) { $failures += "depth4-only unexpectedly PASS" }
# depth 4 and depth 7 bracketed -> PASS
$db = New-Fixture "depth47" @(@{ loaded = 6502; lastSaved = 6506; depth = 4 }, @{ loaded = 6502; lastSaved = 6509; depth = 7 }) @()
if ((Run-Gate $db) -ne 0) { $failures += "depth47 unexpectedly FAIL" }

if ($failures.Count -gt 0) { Write-Output "FAIL: $($failures -join '; ')"; exit 1 }
Write-Output "PASS: depth>=4 and depth 7 strict brackets are required"
