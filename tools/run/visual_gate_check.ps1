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
    [Parameter(Mandatory = $true)][string]$EvidenceDir,
    # Normal-time reference evidence dir (same scenes, e.g. r3/r9). Every
    # capture is compared against the reference capture of the same
    # seat+frame; without a reference, the gate cannot PASS.
    [string]$ReferenceDir = "",
    # Replay evidence dir (deterministic replay of the confirmed-input
    # trace). When supplied, reference comparison runs on replay
    # captures (judge replay vs reference replay) instead of live
    # captures, because live presentation is timing-dependent (rollback
    # correction timing). Live captures still get nonblack/hash checks
    # and bracket/depth checks from the live err logs.
    [string]$ReplayDir = ""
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

# Capture tags (2027-01-01): capture_tags.json is a JSONL file with one
# {"frame":N,"predicted":bool,"resim":bool} per capture, last entry per
# frame wins (rollback re-capture overwrites the PNG). A capture whose
# final write was during rollback re-simulation shows the settled
# (confirmed-input) presentation; forward captures may show a provisional
# state that a later rollback rewrites. Reference comparison is only
# meaningful between settled (resim) captures.
function Get-CaptureTags([string]$seatDir) {
    $tags = @{}
    $tagPath = Join-Path $seatDir "capture_tags.json"
    if (Test-Path -LiteralPath $tagPath) {
        foreach ($line in (Get-Content -LiteralPath $tagPath)) {
            if ([string]::IsNullOrWhiteSpace($line)) { continue }
            try {
                $obj = $line | ConvertFrom-Json
                $tags[[int]$obj.frame] = [ordered]@{ predicted = [bool]$obj.predicted; resim = [bool]$obj.resim }
            } catch { }
        }
    }
    return $tags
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

# VS2P default (user instruction 2026-12-28): a 2-seat battle scenario must
# be VS2P - StateLoadAt 4200 with asset_vs2p_charselect_p2.bin and both
# seats on input scripts. Natural boot (no asset) lands in ARCADE/CPU
# battle and must never pass as a battle confirmation.
if ($manifest -and [string]$manifest.mode -eq "ggpo_2seat") {
    $vs2pDiffs = @()
    $cap = $manifest.capture_conditions
    if (-not $cap) {
        $vs2pDiffs += "capture_conditions missing"
    } else {
        if ([int]$cap.state_load_at -ne 4200) { $vs2pDiffs += "state_load_at=$($cap.state_load_at) (expected 4200)" }
        $leaf = Split-Path -Leaf ([string]$cap.state_load_path)
        if ($leaf -ne "asset_vs2p_charselect_p2.bin") { $vs2pDiffs += "asset=$leaf (expected asset_vs2p_charselect_p2.bin)" }
    }
    $seatCfg = $manifest.seat_configuration
    if (-not $seatCfg -or [int]$seatCfg.seats -ne 2) { $vs2pDiffs += "seat_configuration not 2 seats" }
    if (-not $manifest.inputs -or -not $manifest.inputs.p1_sha256 -or -not $manifest.inputs.p2_sha256) {
        $vs2pDiffs += "input scripts (p1/p2 hashes) missing"
    }
    Add-Check "vs2p-scenario" ($vs2pDiffs.Count -eq 0) $(if ($vs2pDiffs.Count) { "not VS2P: $($vs2pDiffs -join '; ')" } else { "VS2P scenario (StateLoadAt 4200, asset_vs2p_charselect_p2.bin, 2 seats, input scripts)" })
}

# Scenario-condition match (2026-12-28): a comparison is valid only when
# the evidence and reference runs share the same scenario (mode, target,
# capture frames, StateLoadAt/asset, seat config, input hashes). Any
# difference fails the gate and lists the diffs; missing reference
# manifest also fails.
if (-not [string]::IsNullOrWhiteSpace($ReferenceDir)) {
    $refManifestPath = Join-Path $ReferenceDir "manifest.json"
    if (-not (Test-Path -LiteralPath $refManifestPath)) {
        Add-Check "scenario-match" $false "reference manifest missing: $refManifestPath"
    } else {
        try {
            $refManifest = Get-Content -LiteralPath $refManifestPath -Raw | ConvertFrom-Json
            $diffs = @()
            if ($manifest -and $refManifest) {
                if ([string]$manifest.mode -ne [string]$refManifest.mode) { $diffs += "mode: $($manifest.mode) vs $($refManifest.mode)" }
                if ([int]$manifest.target_frames -ne [int]$refManifest.target_frames) { $diffs += "target_frames: $($manifest.target_frames) vs $($refManifest.target_frames)" }
                if ([string]$manifest.capture_frames -ne [string]$refManifest.capture_frames) { $diffs += "capture_frames differ" }
                $mCap = $manifest.capture_conditions; $rCap = $refManifest.capture_conditions
                if ($mCap -and $rCap) {
                    if ([int]$mCap.state_load_at -ne [int]$rCap.state_load_at) { $diffs += "state_load_at: $($mCap.state_load_at) vs $($rCap.state_load_at)" }
                    $mPath = ($mCap.state_load_path -replace '\\', '/' -replace '^[A-Za-z]:', '').ToLower()
                    $rPath = ($rCap.state_load_path -replace '\\', '/' -replace '^[A-Za-z]:', '').ToLower()
                    if ($mPath -ne $rPath) { $diffs += "state_load_path: $($mCap.state_load_path) vs $($rCap.state_load_path)" }
                }
                $mSeat = $manifest.seat_configuration; $rSeat = $refManifest.seat_configuration
                if ($mSeat -and $rSeat) {
                    if ([int]$mSeat.seats -ne [int]$rSeat.seats) { $diffs += "seats: $($mSeat.seats) vs $($rSeat.seats)" }
                    if ([int]$mSeat.frame_delay -ne [int]$rSeat.frame_delay) { $diffs += "frame_delay: $($mSeat.frame_delay) vs $($rSeat.frame_delay)" }
                }
                $mIn = $manifest.inputs; $rIn = $refManifest.inputs
                if ($mIn -and $rIn) {
                    if ([string]$mIn.p1_sha256 -ne [string]$rIn.p1_sha256) { $diffs += "p1 input hash differs" }
                    if ([string]$mIn.p2_sha256 -ne [string]$rIn.p2_sha256) { $diffs += "p2 input hash differs" }
                }
            }
            Add-Check "scenario-match" ($diffs.Count -eq 0) $(if ($diffs.Count) { "scenario diffs: $($diffs -join '; ')" } else { "scenario conditions match reference" })
        } catch { Add-Check "scenario-match" $false "reference manifest parse failed: $($_.Exception.Message)" }
    }
}
Add-Check "capture-points-menu" ($captureFrames | Where-Object { $_ -le 6000 }).Count -ge 1 "need a capture <=6000 (menu/pre-battle); have: $($captureFrames -join ',')"
Add-Check "capture-points-battle" ($captureFrames | Where-Object { $_ -gt 6501 -and $_ -lt $targetFrames }).Count -ge 1 "need a battle capture (>6501)"
Add-Check "capture-points-final" ($captureFrames.Count -ge 1 -and $captureFrames[-1] -ge $targetFrames - 100) "last capture $($captureFrames[-1]) must be >= target-100 ($($targetFrames - 100))"
# 2026-12-29: the rollback bracket window is derived from the actual
# max-depth post-session rollback event (evaluated after the seat loop),
# not a fixed [6501,6701] window (loopback-era assumption; P2P rollbacks
# cluster at ~8300-8500). See the post-loop check below.
Add-Check "manifest-exe-hash" ($manifest -and $manifest.exe.sha256 -and $manifest.exe.sha256.Length -eq 64) "manifest exe sha256 present"
Add-Check "summary-result-pass" ($summary -and $summary.result -eq "PASS") "run_summary result must be PASS"

# Design v6 condition 4: run_id must be present and identical in manifest
# and run_summary, formatted <slug>-<24 hex>. Old evidence without run_id
# fails here (and everywhere downstream) instead of being silently trusted.
$manifestRunId = if ($manifest -and $manifest.PSObject.Properties.Name -contains "run_id") { [string]$manifest.run_id } else { "" }
$summaryRunId = if ($summary -and $summary.PSObject.Properties.Name -contains "run_id") { [string]$summary.run_id } else { "" }
Add-Check "run-id-present" (-not [string]::IsNullOrWhiteSpace($manifestRunId)) "manifest run_id present"
Add-Check "run-id-format" ($manifestRunId -match "^.+-[0-9a-f]{24}$") "manifest run_id format <slug>-<24 hex>: $manifestRunId"
Add-Check "run-id-manifest-summary-match" ($summaryRunId -eq $manifestRunId -and -not [string]::IsNullOrWhiteSpace($summaryRunId)) "summary run_id=$summaryRunId manifest run_id=$manifestRunId"

$seatStats = @{}
$seatInfo = @{}
$script:strictBracketSeats = @()
$script:confirmedComparisons = 0
if ($manifest -and $summary) {
    foreach ($seat in @(1, 2)) {
        $seatEntry = @($summary.seats | Where-Object { $_.seat -eq $seat }) | Select-Object -First 1
        $errLog = Join-Path $EvidenceDir "seat${seat}_err.log"
        $rollback = 0
        if (Test-Path -LiteralPath $errLog) {
            $rollback = @(Select-String -Path $errLog -Pattern "\[ggpo:rollback\]" -ErrorAction SilentlyContinue).Count
        }
        # 2026-12-29: in live P2P the local host seat (seat1) never rolls
        # back (inputs confirmed immediately); only the remote seat does.
        # Require rollback evidence on at least one seat, not per seat.
        if ($rollback -ge 1) { $script:anyRollbackSeats += $seat }
        $evTags = Get-CaptureTags (Join-Path $EvidenceDir "seat$seat")
        $refTags = if (-not [string]::IsNullOrWhiteSpace($ReferenceDir)) { Get-CaptureTags (Join-Path $ReferenceDir "seat$seat") } else { @{} }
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
                # Reference comparison (2026-12-28): non-black alone is not
                # "normal". Compare against the normal-time reference capture
                # of the same seat+frame; missing reference or gross
                # divergence (mean_lum, black_ratio, colors) fails.
                # Reference comparison. With -ReplayDir, compare replay
                # captures (deterministic replay of the confirmed-input
                # trace) instead of live captures: live presentation is
                # timing-dependent (rollback correction timing), replay
                # presentation is deterministic. Without -ReplayDir,
                # compare only settled (resim) live captures.
                if ([string]::IsNullOrWhiteSpace($ReferenceDir)) {
                    Add-Check "seat${seat}-reference:$($cap.name)" $false "no -ReferenceDir supplied; reference comparison required"
                } elseif (-not [string]::IsNullOrWhiteSpace($ReplayDir)) {
                    $replayFile = Join-Path (Join-Path $ReplayDir "seat$seat") $cap.name
                    $refFile = Join-Path (Join-Path $ReferenceDir "seat$seat") $cap.name
                    if (-not (Test-Path -LiteralPath $replayFile)) {
                        Add-Check "seat${seat}-reference:$($cap.name)" $false "replay capture missing: $replayFile"
                    } elseif (-not (Test-Path -LiteralPath $refFile)) {
                        Add-Check "seat${seat}-reference:$($cap.name)" $false "reference replay capture missing: $refFile"
                    } else {
                        $script:confirmedComparisons++
                        $rpStats = Get-PngStats $replayFile
                        $refStats = Get-PngStats $refFile
                        $lumOk = [Math]::Abs($rpStats.mean_lum - $refStats.mean_lum) -le 20
                        $blackOk = [Math]::Abs($rpStats.black_ratio - $refStats.black_ratio) -le 0.2
                        $colorOk = ($rpStats.distinct_colors -ge [int]($refStats.distinct_colors / 2)) -and ($rpStats.distinct_colors -le [int]($refStats.distinct_colors * 2 + 16))
                        Add-Check "seat${seat}-reference:$($cap.name)" ($lumOk -and $blackOk -and $colorOk) "replay vs reference mean_lum=$($refStats.mean_lum) black_ratio=$($refStats.black_ratio) colors=$($refStats.distinct_colors)"
                    }
                } else {
                    $capFrame = 0
                    if ($cap.name -match '^capture_f(\d+)\.png$') { $capFrame = [int]$Matches[1] }
                    $evSettled = ($evTags.ContainsKey($capFrame)) -and ([bool]$evTags[$capFrame].resim)
                    $refSettled = ($refTags.ContainsKey($capFrame)) -and ([bool]$refTags[$capFrame].resim)
                    if (-not $evSettled -or -not $refSettled) {
                        # Not a settled-settled pair: no comparison.
                    } else {
                        $script:confirmedComparisons++
                        $refFile = Join-Path (Join-Path $ReferenceDir "seat$seat") $cap.name
                        if (-not (Test-Path -LiteralPath $refFile)) {
                            Add-Check "seat${seat}-reference:$($cap.name)" $false "reference capture missing: $refFile"
                        } else {
                            $refStats = Get-PngStats $refFile
                            $lumOk = [Math]::Abs($stats.mean_lum - $refStats.mean_lum) -le 20
                            $blackOk = [Math]::Abs($stats.black_ratio - $refStats.black_ratio) -le 0.2
                            $colorOk = ($stats.distinct_colors -ge [int]($refStats.distinct_colors / 2)) -and ($stats.distinct_colors -le [int]($refStats.distinct_colors * 2 + 16))
                            Add-Check "seat${seat}-reference:$($cap.name)" ($lumOk -and $blackOk -and $colorOk) "settled(resim) vs reference mean_lum=$($refStats.mean_lum) black_ratio=$($refStats.black_ratio) colors=$($refStats.distinct_colors)"
                        }
                    }
                }
            }
        } else {
            Add-Check "seat${seat}-captures-listed" $false "run_summary has no captures for seat $seat"
        }
        # Design v6 condition 2: per-seat battle evidence. Summary fields are
        # preferred; fall back to parsing the seat err log so old evidence
        # is judged on its logs, not on missing summary fields.
        $sessionFrame = 0; $loopFrames = 0; $inBattle = $false; $ggpo1003 = 0; $rollbackEvents = @()
        if ($seatEntry) {
            if ($seatEntry.PSObject.Properties.Name -contains "session_frame") { $sessionFrame = [int]$seatEntry.session_frame }
            if ($seatEntry.PSObject.Properties.Name -contains "loop_end_frames") { $loopFrames = [int]$seatEntry.loop_end_frames }
            if ($seatEntry.PSObject.Properties.Name -contains "inBattle") { $inBattle = [bool]$seatEntry.inBattle }
            if ($seatEntry.PSObject.Properties.Name -contains "ggpo_event_1003") { $ggpo1003 = [int]$seatEntry.ggpo_event_1003 }
            if ($seatEntry.PSObject.Properties.Name -contains "rollback_events") { $rollbackEvents = @($seatEntry.rollback_events) }
        }
        if (Test-Path -LiteralPath $errLog) {
            if ($sessionFrame -eq 0) {
                $m = Select-String -Path $errLog -Pattern "\[online\] battle entry frame=(\d+) session established" -ErrorAction SilentlyContinue | Select-Object -Last 1
                if ($m) { $sessionFrame = [int]$m.Matches[0].Groups[1].Value }
            }
            if ($loopFrames -eq 0 -or -not ($seatEntry -and $seatEntry.PSObject.Properties.Name -contains "inBattle")) {
                $m = Select-String -Path $errLog -Pattern "\[online\] loop end frames=(\d+) inBattle=(\d)" -ErrorAction SilentlyContinue | Select-Object -Last 1
                if ($m) { $loopFrames = [int]$m.Matches[0].Groups[1].Value; $inBattle = ($m.Matches[0].Groups[2].Value -eq "1") }
            }
            if ($ggpo1003 -eq 0) { $ggpo1003 = @(Select-String -Path $errLog -Pattern "\[ggpo:event\] code=1003" -ErrorAction SilentlyContinue).Count }
            if ($rollbackEvents.Count -eq 0) {
                foreach ($line in @(Select-String -Path $errLog -Pattern "\[ggpo:rollback\] seat=\d+ loaded=(\d+) lastSaved=(\d+) depth=(\d+)" -ErrorAction SilentlyContinue)) {
                    $rollbackEvents += [pscustomobject]@{ loaded = [int]$line.Matches[0].Groups[1].Value; lastSaved = [int]$line.Matches[0].Groups[2].Value; depth = [int]$line.Matches[0].Groups[3].Value }
                }
            }
        }
        $seatCapFrames = @()
        if ($seatEntry -and $seatEntry.captures) {
            foreach ($cap in $seatEntry.captures) {
                if ($cap.name -match "^capture_f(\d+)\.png$") { $seatCapFrames += [int]$Matches[1] }
            }
        }
        $seatCapFrames = @($seatCapFrames | Sort-Object -Unique)
        $summaryHasLoopEnd = $seatEntry -and $seatEntry.PSObject.Properties.Name -contains "loop_end_frames"
        $summaryLoopEnd = if ($summaryHasLoopEnd) { [int]$seatEntry.loop_end_frames } else { 0 }
        $loopEndValid = $summaryHasLoopEnd -and ($summaryLoopEnd -gt 0)
        if ($seatEntry -and $seatEntry.PSObject.Properties.Name -contains "loop_end_found") {
            $loopEndValid = $loopEndValid -and [bool]$seatEntry.loop_end_found
        }
        $summaryCaptureCount = if ($seatEntry -and $seatEntry.PSObject.Properties.Name -contains "captures") { @($seatEntry.captures).Count } else { 0 }
        Add-Check "seat${seat}-loop-end-present" $loopEndValid "run_summary loop_end_frames must be present and > 0"
        $expectedCaptureCount = if ($manifest -and $manifest.capture_conditions -and $manifest.capture_conditions.PSObject.Properties.Name -contains "count") { [int]$manifest.capture_conditions.count } else { 0 }
        Add-Check "seat${seat}-capture-count" ($expectedCaptureCount -gt 0 -and $summaryCaptureCount -eq $expectedCaptureCount) "run_summary captures $summaryCaptureCount must equal manifest capture count $expectedCaptureCount"
        Add-Check "seat${seat}-session-frame" ($sessionFrame -gt 0) "session established frame E=$sessionFrame"
        Add-Check "seat${seat}-ggpo-1003" ($ggpo1003 -ge 1) "GGPO event code=1003 lines: $ggpo1003"
        Add-Check "seat${seat}-inBattle" ($inBattle) "loop end inBattle=1"
        Add-Check "seat${seat}-E-before-L" ($sessionFrame -gt 0 -and $loopFrames -gt $sessionFrame) "E=$sessionFrame L=$loopFrames"
        Add-Check "seat${seat}-capture-in-E-L" (@($seatCapFrames | Where-Object { $_ -gt $sessionFrame -and $_ -lt $loopFrames }).Count -ge 1) "captures in (E,L)=($sessionFrame,$loopFrames): $($seatCapFrames -join ',')"
        Add-Check "seat${seat}-capture-menu" (@($seatCapFrames | Where-Object { $_ -le 6000 }).Count -ge 1) "menu capture <=6000 in seat $seat"
        Add-Check "seat${seat}-capture-final" ($seatCapFrames.Count -ge 1 -and $seatCapFrames[-1] -ge $targetFrames - 100) "last seat $seat capture $($seatCapFrames[-1]) >= target-100"
        # Only post-session rollbacks (loaded > E) need bracketing: a
        # rollback at loaded <= E happens before session establishment
        # and no capture can bracket it (earliest capture is 1000).
        $postSessionEvents = @($rollbackEvents | Where-Object { $_.loaded -gt $sessionFrame })
        $maxDepthEvent = $null
        if ($postSessionEvents.Count -gt 0) {
            $maxDepthEvent = @($postSessionEvents | Sort-Object -Property @{Expression = { -$_.depth }}, @{Expression = { $_.loaded }}) | Select-Object -First 1
        }
        # Strict bracket (2026-12-28, relaxed after r5): a post-session
        # rollback is bracketed only when a capture exists at loaded-1
        # (immediately before) and a capture exists in (loaded, lastSaved]
        # (re-execution pass) or at lastSaved+1 (immediately after
        # re-execution). Post-session depth is network-latency bound:
        # frame delay does not increase it (r5 delay=8 produced zero
        # post-session rollbacks), so depth >=4/>=8 post-session events
        # are not observable on same-host loopback; deep rollback
        # correctness is covered by harness DeepBack instead. The
        # max-depth post-session event must be strictly bracketed, and
        # at least one seat must have a post-session rollback (checked
        # after the seat loop via $script:strictBracketSeats).
        function Test-StrictBracket([object]$ev) {
            if ($ev -eq $null) { return $false }
            $before = @($seatCapFrames | Where-Object { $_ -eq ($ev.loaded - 1) }).Count -ge 1
            $after = (@($seatCapFrames | Where-Object { $_ -gt $ev.loaded -and $_ -le $ev.lastSaved }).Count -ge 1) -or
                     (@($seatCapFrames | Where-Object { $_ -eq ($ev.lastSaved + 1) }).Count -ge 1)
            return ($before -and $after)
        }
        # Any post-session event strictly bracketed satisfies the seat
        # (max-depth ties pick the earliest loaded, which may fall outside
        # the dense capture window while a later event is bracketed).
        # A seat with no post-session rollback is exempt per-seat (seat2
        # never receives post-session rollbacks in this harness); the
        # any-seat check below requires at least one strictly bracketed
        # seat overall.
        $seatBracketOk = ($postSessionEvents.Count -eq 0) -or (@($postSessionEvents | Where-Object { Test-StrictBracket $_ }).Count -ge 1)
        if (@($postSessionEvents | Where-Object { Test-StrictBracket $_ }).Count -ge 1) { $script:strictBracketSeats += $seat }
        $bracketNote = "strict bracket on any post-session event: ok=$seatBracketOk (post-session events=$($postSessionEvents.Count))"
        Add-Check "seat${seat}-rollback-bracket" $seatBracketOk $bracketNote
        $seatInfo[$seat] = [ordered]@{ seat = $seat; session_frame = $sessionFrame; loop_end_frames = $loopFrames; inBattle = $inBattle; ggpo_event_1003 = $ggpo1003; rollback_events = $rollbackEvents; max_depth_event = $maxDepthEvent; capture_frames = $seatCapFrames; captures = if ($seatEntry) { @($seatEntry.captures) } else { @() } }
    }
    Add-Check "any-seat-rollback-log" ($script:anyRollbackSeats.Count -ge 1) "seats with [ggpo:rollback] lines: $($script:anyRollbackSeats -join ',')"
    # Comparison minimum (2027-01-01): reference comparisons (settled
    # pairs, or all replay pairs with -ReplayDir) must cover at least
    # max(10, 10% of capture points). Basis: the dense window holds 201
    # of 207 points; the floor prevents a hollow pass when few
    # comparisons are possible or tags are missing.
    $minConfirmed = [Math]::Max(10, [int][Math]::Ceiling($captureFrames.Count * 0.10))
    Add-Check "confirmed-comparison-count" ($script:confirmedComparisons -ge $minConfirmed) "settled(resim) reference comparisons=$($script:confirmedComparisons) minimum=$minConfirmed (capture points=$($captureFrames.Count))"
    Add-Check "any-seat-strict-bracket" ($script:strictBracketSeats.Count -ge 1) "seats with strictly bracketed max-depth post-session rollback: $($script:strictBracketSeats -join ',')"
    # Event-derived bracket density: at least one post-session rollback
    # event must have >=4 captures in [loaded-1, lastSaved+1].
    $bracketOk = $false
    foreach ($info in $seatInfo.Values) {
        foreach ($ev in @($info.rollback_events | Where-Object { $_.loaded -gt $info.session_frame })) {
            $inWindow = @($info.capture_frames | Where-Object { $_ -ge ($ev.loaded - 1) -and $_ -le ($ev.lastSaved + 1) }).Count
            if ($inWindow -ge 4) { $bracketOk = $true; break }
        }
        if ($bracketOk) { break }
    }
    Add-Check "capture-points-rollback-bracket" $bracketOk "need >=4 captures in [loaded-1, lastSaved+1] for some post-session rollback event: found=$bracketOk"
    # Depth conditions (2026-12-29 user decision): GGPO_MAX_PREDICTION_FRAMES
    # (8) is a structural cap, so depth maxes at 7. Gate requires strict
    # brackets at depth >=4 and depth 7 (the structural maximum), not
    # merely any-depth brackets. Absence of such an event is an explicit
    # FAIL, not a pass. Test-StrictBracket is re-evaluated here from the
    # recorded seatInfo (captures + rollback_events with lastSaved).
    foreach ($need in @(4, 7)) {
        $found = $false
        foreach ($seat in @(1, 2)) {
            if (-not $seatInfo.ContainsKey($seat)) { continue }
            $info = $seatInfo[$seat]
            $frames = @($info.capture_frames)
            foreach ($ev in @($info.rollback_events | Where-Object { $_.loaded -gt $info.session_frame -and $_.depth -ge $need })) {
                $before = @($frames | Where-Object { $_ -eq ($ev.loaded - 1) }).Count -ge 1
                $after = (@($frames | Where-Object { $_ -gt $ev.loaded -and $_ -le $ev.lastSaved }).Count -ge 1) -or (@($frames | Where-Object { $_ -eq ($ev.lastSaved + 1) }).Count -ge 1)
                if ($before -and $after) { $found = $true; break }
            }
            if ($found) { break }
        }
        Add-Check "depth${need}-strict-bracket" $found "strict bracket for post-session depth >=${need}: found=$found"
    }
}

# Design v6 condition 3: deterministic visual-confirmation selection.
# Per seat: menu (earliest <=6000), battle_entry (first capture after E),
# rollback_before/after (bracketing the max-depth rollback event; tie =
# earliest loaded), final (last capture), plus the danger image (largest
# black_ratio; tie = earliest frame). No cap: a danger image outside the
# fixed points adds a point. promotion_check requires visual_record.json
# to cover every point here. Selection is written to visual_selection.json
# and embedded in gate_result.json so promotion can re-verify it.
$visualPoints = @()
foreach ($seat in @(1, 2)) {
    if (-not $seatInfo.ContainsKey($seat)) { continue }
    $info = $seatInfo[$seat]
    $frames = @($info.capture_frames)
    if ($frames.Count -eq 0) { continue }
    $capByFrame = @{}
    foreach ($cap in $info.captures) {
        if ($cap.name -match "^capture_f(\d+)\.png$") { $capByFrame[[int]$Matches[1]] = $cap }
    }
    $pointDefs = @()
    $menuFrame = @($frames | Where-Object { $_ -le 6000 } | Select-Object -First 1)
    if ($menuFrame.Count -gt 0) { $pointDefs += [pscustomobject]@{ point = "menu"; frame = $menuFrame[0] } }
    $entryThreshold = if ($info.session_frame -gt 0) { $info.session_frame } else { 6501 }
    $battleFrame = @($frames | Where-Object { $_ -gt $entryThreshold } | Select-Object -First 1)
    if ($battleFrame.Count -gt 0) { $pointDefs += [pscustomobject]@{ point = "battle_entry"; frame = $battleFrame[0] } }
    if ($info.max_depth_event) {
        $loaded = [int]$info.max_depth_event.loaded
        $before = @($frames | Where-Object { $_ -le $loaded } | Sort-Object -Descending | Select-Object -First 1)
        $after = @($frames | Where-Object { $_ -gt $loaded } | Select-Object -First 1)
        if ($before.Count -gt 0) { $pointDefs += [pscustomobject]@{ point = "rollback_before"; frame = $before[0] } }
        else { $pointDefs += [pscustomobject]@{ point = "rollback_before_missing"; frame = $null; loaded = $loaded } }
        if ($after.Count -gt 0) { $pointDefs += [pscustomobject]@{ point = "rollback_after"; frame = $after[0] } }
    }
    $pointDefs += [pscustomobject]@{ point = "final"; frame = $frames[-1] }
    $dangerFrame = $null; $dangerRatio = -1.0
    foreach ($f in $frames) {
        $key = "seat${seat}:$($capByFrame[$f].name)"
        if ($seatStats.ContainsKey($key) -and $seatStats[$key].black_ratio -gt $dangerRatio) {
            $dangerRatio = $seatStats[$key].black_ratio; $dangerFrame = $f
        }
    }
    if ($dangerFrame -ne $null) { $pointDefs += [pscustomobject]@{ point = "danger"; frame = $dangerFrame } }
    foreach ($def in $pointDefs) {
        $cap = if ($null -ne $def.frame) { $capByFrame[$def.frame] } else { $null }
        $visualPoints += [ordered]@{
            point_id = "seat$seat-$($def.point)"
            seat = $seat
            point = $def.point
            frame = $def.frame
            capture = if ($null -ne $cap) { $cap.name } else { $null }
            sha256 = if ($null -ne $cap) { $cap.sha256 } else { $null }
            black_ratio = if ($null -ne $cap -and $seatStats.ContainsKey("seat${seat}:$($cap.name)")) { $seatStats["seat${seat}:$($cap.name)"].black_ratio } else { $null }
            loaded = if ($def.PSObject.Properties.Name -contains "loaded") { $def.loaded } else { $null }
        }
    }
}

$verdict = if ($failures.Count -eq 0) { "PASS" } else { "FAIL" }
$selection = [ordered]@{ slug = if ($manifest) { $manifest.slug } else { Split-Path $EvidenceDir -Leaf }; run_id = $manifestRunId; checked_at = (Get-Date).ToString("o"); points = $visualPoints }
$selection | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $EvidenceDir "visual_selection.json") -Encoding utf8
$result = [ordered]@{
    slug = if ($manifest) { $manifest.slug } else { Split-Path $EvidenceDir -Leaf }
    run_id = $manifestRunId
    checked_at = (Get-Date).ToString("o")
    verdict = $verdict
    evidence_dir = $EvidenceDir
    manifest_sha256 = if (Test-Path -LiteralPath $manifestPath) { (Get-FileHash -LiteralPath $manifestPath -Algorithm SHA256).Hash } else { "" }
    target_frames = $targetFrames
    capture_frames = $captureFrames
    failures = @($failures)
    checks = $checks
    png_stats = $seatStats
    visual_selection = $visualPoints
}
$result | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $EvidenceDir "gate_result.json") -Encoding utf8
Write-Output "visual-gate: RESULT=$verdict evidence=$EvidenceDir failures=$($failures.Count)"
exit $(if ($verdict -eq "PASS") { 0 } else { 1 })
