<#
.SYNOPSIS
    GGPO battle-route visual confirmation run: direct loopback 2-seat session
    (no NAT relay) with per-seat frame captures, divergent battle-window
    inputs, input/rollback logging, ntfy on runner start, and a fixed
    evidence directory carrying commit + generated-part hashes.
.DESCRIPTION
    Launches both seats via tools/run/online_seat_launch.ps1 in parallel.
    NatMode is always off (direct peer): the relay instruction was withdrawn
    by the user on 2026-12-24. The capture list brackets the divergent-input
    window (battle entry ~6501) so rollback before/after pairs can be
    identified from [ggpo:rollback] log lines and image-discriminated.
    Evidence is written only into a NEW scratch/evidence/<Slug> directory;
    an existing directory aborts the run (no overwrite / no mixing).
    Judgment is exit code + log evidence per seat (same shape as
    online_battle_start.ps1); image discrimination is done afterwards by
    reading the captured PNGs.
.PARAMETER Slug
    Evidence directory name under scratch/evidence (must not already exist).
.PARAMETER TargetFrames
    GGPO online target frames (default 9000; battle entry ~6501).
.PARAMETER TimeoutMs
    Per-seat launch_runner bounded wait in ms (default 900000).
.PARAMETER PortBase
    Loopback port pair base (default 25500; firewall rule required).
.PARAMETER CaptureFrames
    Comma-separated vblank capture list. Must be strictly increasing,
    all below TargetFrames, with at least one menu/pre-battle capture
    (<=6000), one battle capture, and one final capture near TargetFrames.
.PARAMETER DryRun
    Validate prechecks + write the pre-launch manifest only. No ntfy,
    no seat launch.
.PARAMETER NotifyUser
    Explicitly enable one runner-start Priority 3 user notification. Without
    this option, no strong notification is sent.
.PARAMETER Ntfy
    Deprecated alias for -NotifyUser; compatibility only.
.PARAMETER NoNtfy
    Optional compatibility flag; not required. It does not affect job
    started/finished monitoring notifications. If a positive notification flag
    and NoNtfy are both supplied, NoNtfy wins.
.PARAMETER NtfyOnly
    Stop after the optional ntfy step without launching seats. This does not enable ntfy by itself; use with -Ntfy to send.
.PARAMETER ReGate
    Do not launch seats. Re-run tools/run/visual_gate_check.ps1 against
    the existing evidence directory (EvidenceRoot/Slug) and propagate
    its verdict into run_summary.json (result=FAIL + gate_verdict) and
    the process exit code. Used to re-judge archived evidence without
    a new run.
.PARAMETER DevExe
    Explicitly allow a dev/custom/no-LTCG exe and forward -DevExe to both seats.
    Without this switch the release-exe gate remains mandatory.
.LINK
    docs/ai/reference/online-match-runbook.md
    tools/run/online_seat_launch.ps1
#>
[CmdletBinding()]
param(
    [string]$Slug = "ggpo_battle_visual_20261224_1",
    [int]$TargetFrames = 9000,
    [int]$TimeoutMs = 900000,
    [int]$PortBase = 25500,
    [string]$ExePath = "scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe",
    [string]$IsoPath = "scratch/extracted/SLPM_666.60",
    [string]$GSDll = "scratch/build/pcsx2gs/Release/pcsx2gs.dll",
    [string]$GsResources = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources",
    [string]$GeneratedDir = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated",
    # Evidence root, separated from scratch (checkpoint rule 2026-12-24).
    # Legacy runs used scratch/evidence/<Slug>; new runs use evidence/<Slug>.
    [string]$EvidenceRoot = "evidence",
    [string]$CaptureFrames = "4500,6000,6520,6540,6560,6580,6600,6620,6640,6660,6680,6700,6800,7000,8990",
    [string]$P1Input = "6520:6535@SQUARE|6540:6555@RIGHT|6570:6585@SQUARE|6600:6615@START|6630:6645@SQUARE|6660:6675@RIGHT",
    [string]$P2Input = "6525:6540@UP|6545:6560@LEFT|6575:6590@RIGHT|6605:6620@SQUARE|6635:6650@DOWN|6665:6680@SQUARE",
    [switch]$DryRun,
    [switch]$NotifyUser,
    [switch]$NoNtfy,
    [switch]$Ntfy,
    [switch]$NtfyOnly,
    [switch]$ReGate,
    [switch]$DevExe
)
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
$pwshExe = (Get-Process -Id $PID).Path
Set-Location $root

function Get-HashInfo([string]$p) {
    $full = if ([System.IO.Path]::IsPathRooted($p)) { $p } else { Join-Path $root $p }
    if (-not (Test-Path -LiteralPath $full)) { return $null }
    $item = Get-Item -LiteralPath $full
    return [ordered]@{ path = $full; sha256 = (Get-FileHash -LiteralPath $full -Algorithm SHA256).Hash; size = $item.Length; mtime = $item.LastWriteTime.ToString("o") }
}
function Get-GitHead([string]$dir) {
    if (-not (Test-Path -LiteralPath (Join-Path $dir ".git"))) { return "" }
    return (git -C $dir rev-parse HEAD 2>$null)
}
function Fail([string]$msg) { Write-Output "ggpo-battle-visual: $msg"; exit 2 }

# Design v6 condition 4: run_id is <slug>-<24 hex> from a CSPRNG, embedded
# identically in manifest / run_summary / gate_result / run_binding / ledger.
function New-RunId([string]$slug) {
    $bytes = New-Object byte[] 12
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
    return "$slug-$(([System.BitConverter]::ToString($bytes) -replace '-', '').ToLowerInvariant())"
}

# Write run_binding.json listing SHA256 of manifest / seat logs / captures /
# exe / run_summary / gate_result plus run_id, with binding_hash over the
# object excluding binding_hash (see tools/run/binding_util.ps1).
function Write-RunBinding([string]$evidenceDir, [string]$runId) {
    . (Join-Path $root "tools\run\binding_util.ps1")
    $manifest = Get-Content -LiteralPath (Join-Path $evidenceDir "manifest.json") -Raw | ConvertFrom-Json
    $seatLogs = @()
    foreach ($seat in @(1, 2)) {
        $entry = [ordered]@{ seat = $seat }
        foreach ($kind in @("out", "err")) {
            $p = Join-Path $evidenceDir "seat${seat}_${kind}.log"
            if (Test-Path -LiteralPath $p) {
                $info = Get-FileHashInfo $p
                $entry["${kind}_sha256"] = $info.sha256
                $entry["${kind}_size"] = $info.size
            }
        }
        $seatLogs += $entry
    }
    $captures = @()
    foreach ($seat in @(1, 2)) {
        foreach ($f in (Get-ChildItem -LiteralPath (Join-Path $evidenceDir "seat$seat") -Filter "capture_*.png" -ErrorAction SilentlyContinue | Sort-Object Name)) {
            $captures += [ordered]@{ seat = $seat; name = $f.Name; sha256 = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash; size = $f.Length }
        }
    }
    $binding = [ordered]@{
        run_id = $runId
        slug = $manifest.slug
        manifest_sha256 = (Get-FileHash -LiteralPath (Join-Path $evidenceDir "manifest.json") -Algorithm SHA256).Hash
        gate_result_sha256 = (Get-FileHash -LiteralPath (Join-Path $evidenceDir "gate_result.json") -Algorithm SHA256).Hash
        run_summary_sha256 = (Get-FileHash -LiteralPath (Join-Path $evidenceDir "run_summary.json") -Algorithm SHA256).Hash
        exe_sha256 = [string]$manifest.exe.sha256
        seat_logs = $seatLogs
        captures = $captures
    }
    $binding["binding_hash"] = Get-BindingHash $binding
    $binding | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $evidenceDir "run_binding.json") -Encoding utf8
    Write-Output "ggpo-battle-visual: run_binding wrote $evidenceDir\run_binding.json run_id=$runId binding_hash=$($binding.binding_hash)"
}

# Visual gate is wired into the job verdict: a gate FAIL (pure black,
# dark steady point, missing capture, ...) makes the whole job FAIL
# (exit non-zero + run_summary.result=FAIL + gate_verdict recorded).
# Returns the gate process exit code (0 = PASS).
function Invoke-VisualGate([string]$evidenceDir) {
    & $pwshExe -NoProfile -File (Join-Path $root "tools\run\visual_gate_check.ps1") -EvidenceDir $evidenceDir | Out-Host
    $code = $LASTEXITCODE
    return $code
}

# -ReGate: re-judge an existing evidence directory without launching seats.
if ($ReGate) {
    $evidenceRootFull = if ([System.IO.Path]::IsPathRooted($EvidenceRoot)) { $EvidenceRoot } else { Join-Path $root $EvidenceRoot }
    $evidenceDir = Join-Path $evidenceRootFull $Slug
    foreach ($req in @("manifest.json", "run_summary.json")) {
        if (-not (Test-Path -LiteralPath (Join-Path $evidenceDir $req))) { Fail "regate: $req missing in $evidenceDir" }
    }
    $gateExit = Invoke-VisualGate $evidenceDir
    $summaryPath = Join-Path $evidenceDir "run_summary.json"
    $summary = Get-Content -LiteralPath $summaryPath -Raw | ConvertFrom-Json
    $summary | Add-Member -NotePropertyName gate_verdict -NotePropertyValue $(if ($gateExit -eq 0) { "PASS" } else { "FAIL" }) -Force
    if ($gateExit -ne 0) { $summary.result = "FAIL" }
    $summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $summaryPath -Encoding utf8
    $manifest = Get-Content -LiteralPath (Join-Path $evidenceDir "manifest.json") -Raw | ConvertFrom-Json
    if ($manifest.PSObject.Properties.Name -contains "run_id" -and $manifest.run_id) {
        Write-RunBinding $evidenceDir ([string]$manifest.run_id)
    }
    Write-Output "ggpo-battle-visual: regate gate_exit=$gateExit RESULT=$($summary.result) evidence=$evidenceDir"
    exit $(if ($gateExit -eq 0) { 0 } else { 1 })
}

# ---- capture list validation ----
$captureList = @()
foreach ($tok in ($CaptureFrames -split ",")) {
    $tok = $tok.Trim()
    $v = 0
    if (-not [int]::TryParse($tok, [ref]$v)) { Fail "capture frame not an integer: '$tok'" }
    $captureList += $v
}
if ($captureList.Count -lt 3) { Fail "capture list too short: $CaptureFrames" }
for ($i = 1; $i -lt $captureList.Count; $i++) {
    if ($captureList[$i] -le $captureList[$i - 1]) { Fail "capture list not strictly increasing: $CaptureFrames" }
}
foreach ($v in $captureList) { if ($v -ge $TargetFrames) { Fail "capture frame $v must be below TargetFrames $TargetFrames" } }
if (-not ($captureList | Where-Object { $_ -le 6000 })) { Fail "capture list has no menu/pre-battle frame (<=6000)" }
if (-not ($captureList | Where-Object { $_ -gt 6501 -and $_ -lt $TargetFrames })) { Fail "capture list has no battle frame (>6501)" }
if ($captureList[-1] -lt $TargetFrames - 100) { Fail "capture list last frame $($captureList[-1]) is not a final frame near $TargetFrames" }

# ---- prechecks ----
foreach ($pair in @(@("exe", $ExePath), @("iso", $IsoPath), @("gs dll", $GSDll), @("gs resources", $GsResources), @("generated dir", $GeneratedDir))) {
    $p = if ([System.IO.Path]::IsPathRooted($pair[1])) { $pair[1] } else { Join-Path $root $pair[1] }
    if (-not (Test-Path -LiteralPath $p)) { Fail "$($pair[0]) missing: $p" }
}
foreach ($p in @($PortBase, $PortBase + 1)) {
    $udp = @(Get-NetUDPEndpoint -LocalPort $p -ErrorAction SilentlyContinue)
    $tcp = @(Get-NetTCPConnection -LocalPort $p -ErrorAction SilentlyContinue)
    if ($udp.Count -gt 0 -or $tcp.Count -gt 0) { Fail "port $p already in use" }
}
if (-not $DevExe) {
    & python "$root\tools\build\check_run_exe.py" -ExePath $ExePath
    if ($LASTEXITCODE -ne 0) { Fail "release-exe gate blocked (check_run_exe exit $LASTEXITCODE)" }
}
& "$root\tools\run\check_ggpo_firewall.ps1" -PortBase $PortBase
if ($LASTEXITCODE -ne 0) { Fail "firewall preflight failed (exit $LASTEXITCODE)" }

# ---- evidence dir (new only, under EvidenceRoot) ----
$evidenceDir = Join-Path $root (Join-Path $EvidenceRoot $Slug)
if (Test-Path -LiteralPath $evidenceDir) { Fail "evidence dir already exists (no overwrite): $evidenceDir" }
New-Item -ItemType Directory -Path (Join-Path $evidenceDir "seat1") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $evidenceDir "seat2") -Force | Out-Null

# ---- pre-launch manifest: commits + generated-part hashes ----
$genParts = @()
foreach ($f in (Get-ChildItem -LiteralPath (Join-Path $root $GeneratedDir) -Filter "ps2_recompiled_functions_part_*.cpp" | Sort-Object Name)) {
    $genParts += [ordered]@{ name = $f.Name; sha256 = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash; size = $f.Length }
}
$registerPath = Join-Path $root "scratch\vendor_unified\PS2Recomp\ps2xRuntime\src\runner\register_functions.cpp"
$runId = New-RunId $Slug
$manifest = [ordered]@{
    slug = $Slug
    run_id = $runId
    started_at = (Get-Date).ToString("o")
    nat_mode = "off"
    dev_exe = [bool]$DevExe
    target_frames = $TargetFrames
    timeout_ms = $TimeoutMs
    port_base = $PortBase
    capture_frames = $CaptureFrames
    p1_input = $P1Input
    p2_input = $P2Input
    git_main_head = Get-GitHead $root
    git_vendor_head = Get-GitHead (Join-Path $root "scratch\vendor_unified\PS2Recomp")
    exe = Get-HashInfo $ExePath
    generated_parts = $genParts
    register_functions = Get-HashInfo $registerPath
}
$manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $evidenceDir "manifest.json") -Encoding utf8
Write-Output "ggpo-battle-visual: manifest wrote $evidenceDir\manifest.json (exe sha256=$($manifest.exe.sha256) parts=$($genParts.Count))"

if ($DryRun) {
    Write-Output "ggpo-battle-visual: DRY RUN - prechecks and manifest OK, no ntfy / no launch"
    exit 0
}

# ---- ntfy at runner start (one explicit Priority 3 notification) ----
# Notification failure must not terminate this wrapper.
$ntfyResult = [ordered]@{ sent = $false; server = ""; exit = -1; attempts = 0; priority = 3 }
if (($NotifyUser -or $Ntfy) -and -not $NoNtfy) {
    $msg = "GGPO battle visual run started: $Slug target=$TargetFrames port=$PortBase captures=$CaptureFrames"
    $ntfyCmd = Get-Command kilo-ntfy-send.ps1 -ErrorAction SilentlyContinue
    if (-not $ntfyCmd) {
        Write-Output "ggpo-battle-visual: ntfy command not found on PATH"
    } else {
        $server = "https://ntfy.sh"
        $ntfyResult.attempts = 1
        $attemptBase = Join-Path $evidenceDir ("ntfy_attempt_" + ($server -replace '^https?://', '' -replace '[/:]', '_'))
        $ntfyOutput = & $pwshExe -NoProfile -File $ntfyCmd.Source -Message $msg -Priority 3 -Server $server 2>&1
        $ntfyResult.exit = $LASTEXITCODE
        $ntfyResult.server = $server
        $ntfyResult.sent = ($ntfyResult.exit -eq 0)
        [System.IO.File]::WriteAllText("$attemptBase.out.log", ($ntfyOutput -join "`n"), [System.Text.Encoding]::UTF8)
        [System.IO.File]::WriteAllText("$attemptBase.err.log", "", [System.Text.Encoding]::UTF8)
    }
    Write-Output "ggpo-battle-visual: ntfy sent=$($ntfyResult.sent) server=$($ntfyResult.server) exit=$($ntfyResult.exit) attempts=$($ntfyResult.attempts) priority=$($ntfyResult.priority)"
} else {
    Write-Output "ggpo-battle-visual: ntfy skipped (send requires -NotifyUser or -Ntfy and no -NoNtfy)"
}
$ntfyResult | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $evidenceDir "ntfy_result.json") -Encoding utf8
if ($NtfyOnly) {
    Write-Output "ggpo-battle-visual: NTFY ONLY - prechecks, manifest and ntfy step finished, no seat launch"
    exit 0
}

# ---- launch both seats in parallel ----
$procs = @()
foreach ($seat in 1, 2) {
    $prefix = "${Slug}_seat$seat"
    $capDir = Join-Path $evidenceDir "seat$seat"
    $input = if ($seat -eq 1) { $P1Input } else { $P2Input }
    $argList = @("-NoProfile", "-File", "tools/run/online_seat_launch.ps1",
        "-Seat", "$seat", "-PortBase", "$PortBase", "-TargetFrames", "$TargetFrames",
        "-TimeoutMs", "$TimeoutMs", "-LogPrefix", $prefix,
        "-ExePath", $ExePath, "-IsoPath", $IsoPath, "-GSDll", $GSDll, "-GsResources", $GsResources,
        "-CaptureFrames", $CaptureFrames, "-CaptureDir", $capDir,
        "-LocalInput", "script", "-InputScript", $input,
        "-InputLog", "-SeatLog", "-ObsChecksum")
    if ($DevExe) { $argList += "-DevExe" }
    $p = Start-Process -FilePath $pwshExe -ArgumentList $argList -WorkingDirectory $root -WindowStyle Hidden -PassThru
    $procs += [pscustomobject]@{ Seat = $seat; Prefix = $prefix; Proc = $p }
    Write-Output "ggpo-battle-visual: seat$seat launched pid=$($p.Id) prefix=$prefix captureDir=$capDir"
}

# ---- bounded wait with early kill on non-zero seat exit ----
$waitCapMs = $TimeoutMs + 120000
$deadline = (Get-Date).AddMilliseconds($waitCapMs)
$failSeat = -1; $failCode = 0
while ($true) {
    foreach ($entry in $procs) {
        if (-not $entry.Proc.HasExited) { continue }
        $null = $entry.Proc.WaitForExit()
        if ($entry.Proc.ExitCode -ne 0 -and $failSeat -lt 0) { $failSeat = $entry.Seat; $failCode = $entry.Proc.ExitCode }
    }
    if ($failSeat -ge 0) { break }
    if (@($procs | Where-Object { -not $_.Proc.HasExited }).Count -eq 0) { break }
    if ((Get-Date) -gt $deadline) { break }
    Start-Sleep -Milliseconds 500
}
if ($failSeat -ge 0) {
    foreach ($entry in $procs) {
        if ($entry.Seat -eq $failSeat -or $entry.Proc.HasExited) { continue }
        $null = & taskkill /PID $entry.Proc.Id /T /F 2>&1
        $null = $entry.Proc.WaitForExit(5000)
        Write-Output "ggpo-battle-visual: EARLY-KILL seat$($entry.Seat) pid=$($entry.Proc.Id) (due to seat=$failSeat exit=$failCode)"
    }
}

# ---- judge + preserve logs + capture hashes ----
$seats = @()
$allPass = $true
foreach ($entry in $procs) {
    $seat = $entry.Seat
    $outLog = Join-Path $root "scratch\$($entry.Prefix)_out.log"
    $errLog = Join-Path $root "scratch\$($entry.Prefix)_err.log"
    $null = $entry.Proc.WaitForExit()
    $exitCode = $entry.Proc.ExitCode
    foreach ($src in @(@($outLog, "seat${seat}_out.log"), @($errLog, "seat${seat}_err.log"))) {
        if (Test-Path -LiteralPath $src[0]) {
            Copy-Item -LiteralPath $src[0] -Destination (Join-Path $evidenceDir $src[1])
        }
    }
    $gpu = if (Test-Path -LiteralPath $outLog) { @(Select-String -Path $outLog -Pattern "\[gs-backend\] mode=gpu" -ErrorAction SilentlyContinue).Count } else { 0 }
    $session = if (Test-Path -LiteralPath $errLog) { @(Select-String -Path $errLog -Pattern "session established" -ErrorAction SilentlyContinue).Count } else { 0 }
    $rollback = if (Test-Path -LiteralPath $errLog) { @(Select-String -Path $errLog -Pattern "\[ggpo:rollback\]" -ErrorAction SilentlyContinue).Count } else { 0 }
    $capLogs = if (Test-Path -LiteralPath $errLog) { @(Select-String -Path $errLog -Pattern "\[r013:capture\]" -ErrorAction SilentlyContinue).Count } else { 0 }
    $loopFrames = 0; $loopEndFound = $false; $inBattle = $false; $sessionFrame = 0; $ggpo1003 = 0; $rollbackEvents = @()
    if (Test-Path -LiteralPath $errLog) {
        $m = Select-String -Path $errLog -Pattern "\[online\] loop end frames=(\d+) inBattle=(\d)" -ErrorAction SilentlyContinue | Select-Object -Last 1
        if ($m) { $loopFrames = [int]$m.Matches[0].Groups[1].Value; $loopEndFound = $true; $inBattle = ($m.Matches[0].Groups[2].Value -eq "1") }
        $m = Select-String -Path $errLog -Pattern "\[online\] battle entry frame=(\d+) session established" -ErrorAction SilentlyContinue | Select-Object -Last 1
        if ($m) { $sessionFrame = [int]$m.Matches[0].Groups[1].Value }
        $ggpo1003 = @(Select-String -Path $errLog -Pattern "\[ggpo:event\] code=1003" -ErrorAction SilentlyContinue).Count
        foreach ($line in @(Select-String -Path $errLog -Pattern "\[ggpo:rollback\] seat=\d+ loaded=(\d+) lastSaved=\d+ depth=(\d+)" -ErrorAction SilentlyContinue)) {
            $rollbackEvents += [ordered]@{ loaded = [int]$line.Matches[0].Groups[1].Value; depth = [int]$line.Matches[0].Groups[2].Value }
        }
    }
    $captures = @()
    foreach ($f in (Get-ChildItem -LiteralPath (Join-Path $evidenceDir "seat$seat") -Filter "capture_*.png" -ErrorAction SilentlyContinue | Sort-Object Name)) {
        $captures += [ordered]@{ name = $f.Name; sha256 = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash; size = $f.Length }
    }
    $pass = ($exitCode -eq 0) -and ($gpu -ge 1) -and ($session -ge 1) -and ($loopEndFound -eq $true) -and ($loopFrames -ge $TargetFrames) -and ($captures.Count -gt 0)
    if (-not $pass) { $allPass = $false }
    $seats += [ordered]@{ seat = $seat; exit = $exitCode; gpu = $gpu; session_established = $session; session_frame = $sessionFrame; ggpo_event_1003 = $ggpo1003; inBattle = $inBattle; rollback_lines = $rollback; rollback_events = $rollbackEvents; capture_log_lines = $capLogs; loop_end_frames = $loopFrames; loop_end_found = $loopEndFound; capture_count = $captures.Count; pass = $pass; captures = $captures }
    Write-Output "ggpo-battle-visual: seat$seat exit=$exitCode gpu=$gpu session=$session rollback=$rollback capture_logs=$capLogs loop_end_frames=$loopFrames loop_end_found=$loopEndFound captures=$($captures.Count) => $(if ($pass) { 'PASS' } else { 'FAIL' })"
}
$summary = [ordered]@{ slug = $Slug; run_id = $runId; finished_at = (Get-Date).ToString("o"); result = $(if ($allPass) { "PASS" } else { "FAIL" }); ntfy = $ntfyResult; seats = $seats }
$summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $evidenceDir "run_summary.json") -Encoding utf8
# Wire the visual gate into the job verdict: seat PASS alone is not enough.
$gateExit = Invoke-VisualGate $evidenceDir
$summary.gate_verdict = $(if ($gateExit -eq 0) { "PASS" } else { "FAIL" })
if ($gateExit -ne 0) { $summary.result = "FAIL" }
$summary | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $evidenceDir "run_summary.json") -Encoding utf8
Write-RunBinding $evidenceDir $runId
Write-Output "ggpo-battle-visual: RESULT=$($summary.result) gate_verdict=$($summary.gate_verdict) evidence=$evidenceDir"
exit $(if ($summary.result -eq "PASS") { 0 } else { 1 })
