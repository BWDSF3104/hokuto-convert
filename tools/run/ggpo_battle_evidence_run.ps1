[CmdletBinding()]
param(
    [ValidateSet("single", "ggpo_2seat")][string]$Mode = "ggpo_2seat",
    [Parameter(Mandatory = $true)][string]$Slug,
    [string]$ExePath = "scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe",
    [string]$IsoPath = "scratch/extracted/SLPM_666.60",
    [string]$GSDll = "scratch/build/pcsx2gs/Release/pcsx2gs.dll",
    [string]$GsResources = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources",
    [string]$GeneratedDir = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/runner/generated",
    [string]$SourceDir = "scratch/vendor_unified/PS2Recomp",
    [string]$SourceCommit = "",
    [string]$SourceDate = "",
    [string]$EvidenceRoot = "evidence",
    [string]$WorkingDirectory = "",
    [int]$TargetFrames = 14000,
    [int]$TimeoutMs = 900000,
    [int]$PortBase = 25500,
    [string]$CaptureFrames = "1000,3000,4500,6000,6520,6540,6560,6580,6600,6620,6640,6660,6680,6700,7000,13700,13990",
    [uint64]$StateLoadAt = 4200,
    [string]$StateLoadPath = "scratch/runs/vs2p/asset_vs2p_charselect_p2.bin",
    [string]$P1InputFile = "docs/ai/tmp/vs2p_mash_p1.txt",
    [string]$P2InputFile = "docs/ai/tmp/vs2p_mash_p2.txt",
    [string]$Scenario = "",
    [int]$FrameDelay = 2,
    [int]$InputDelayFrames = 0, # seat 2 script input delay (frames); 0 = off
    [int]$RemoteInputHoldFrames = 0, # seat 2 remote-input hold (frames); 0 = off
    # Normal-time reference evidence dir for the visual gate; required for
    # a PASS (same-scene comparison, 2026-12-28).
    [string]$ReferenceDir = "",
    [switch]$DryRun,
    [switch]$DevExe,
    [switch]$Finalize,
    [string]$Judgment = "",
    [switch]$RequireLiveGenerated
)
$ErrorActionPreference = "Stop"
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
. (Join-Path $root "tools\run\evidence_metadata.ps1")
$pwshExe = (Get-Process -Id $PID).Path
$utf8 = [System.Text.UTF8Encoding]::new($false)

function Resolve-ProjectPath([string]$Path) {
    if ([System.IO.Path]::IsPathRooted($Path)) { return $Path }
    return Join-Path $root $Path
}
function Get-HashInfo([string]$Path) {
    $full = Resolve-ProjectPath $Path
    if (-not (Test-Path -LiteralPath $full -PathType Leaf)) { return $null }
    $item = Get-Item -LiteralPath $full
    return [ordered]@{ path = $full; sha256 = (Get-FileHash -LiteralPath $full -Algorithm SHA256).Hash; size = $item.Length; mtime = $item.LastWriteTime.ToString("o") }
}
function Get-GitHead([string]$Dir) {
    $previous = $ErrorActionPreference
    try {
        $ErrorActionPreference = "Continue"
        $head = & git -C $Dir rev-parse HEAD 2>$null
        if ($LASTEXITCODE -eq 0) { return $head }
    } catch { }
    $ErrorActionPreference = $previous
    return ""
}
function Get-GitDate([string]$Dir, [string]$Commit) {
    $previous = $ErrorActionPreference
    try {
        $ErrorActionPreference = "Continue"
        $date = & git -C $Dir show -s --format=%cI $Commit 2>$null
        if ($LASTEXITCODE -eq 0) { return $date }
    } catch { }
    $ErrorActionPreference = $previous
    return ""
}
function Write-JsonFile([string]$Path, [object]$Value) {
    [System.IO.File]::WriteAllText($Path, ($Value | ConvertTo-Json -Depth 8) + "`r`n", $utf8)
}
function Read-JsonFile([string]$Path) {
    return [System.IO.File]::ReadAllText($Path) | ConvertFrom-Json
}
function Fail([string]$Message) {
    Write-Output "ggpo-battle-evidence: $Message"
    exit 2
}
function Get-Captures([string]$Directory) {
    $items = @()
    if (Test-Path -LiteralPath $Directory) {
        foreach ($file in (Get-ChildItem -LiteralPath $Directory -Filter "capture_*.png" | Sort-Object Name)) {
            $items += [ordered]@{ name = $file.Name; sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash; size = $file.Length }
        }
    }
    return $items
}

$exeFull = Resolve-ProjectPath $ExePath
$isoFull = Resolve-ProjectPath $IsoPath
$gsDllFull = Resolve-ProjectPath $GSDll
$gsResourcesFull = Resolve-ProjectPath $GsResources
$generatedDirFull = Resolve-ProjectPath $GeneratedDir
$sourceDirFull = Resolve-ProjectPath $SourceDir
$stateLoadFull = Resolve-ProjectPath $StateLoadPath
$p1Full = Resolve-ProjectPath $P1InputFile
$p2Full = Resolve-ProjectPath $P2InputFile
$workDir = if ($WorkingDirectory) { Resolve-ProjectPath $WorkingDirectory } else { $root }
$evidenceRootFull = Resolve-ProjectPath $EvidenceRoot
$evidenceDir = Join-Path $evidenceRootFull $Slug

# Launch preflight (fail-fast, no duplication of extracted hash / prelaunch checks):
# slug shape, PortBase range, and lever env values must be unset, 0, or 1.
if ($Slug -notmatch '^[A-Za-z0-9][A-Za-z0-9_-]*$') { Fail "invalid slug: $Slug" }
if ($PortBase -lt 1 -or $PortBase -gt 65534) { Fail "invalid PortBase: $PortBase" }
foreach ($lever in @("PS2X_IOP_RAM_PAGE_DIFF", "PS2X_SPU2_RAM_SAVE_SKIP")) {
    $value = [System.Environment]::GetEnvironmentVariable($lever)
    if ($null -ne $value -and $value -notin @("0", "1")) { Fail "invalid $lever value: $value (allowed: unset, 0, 1)" }
}

if ($Finalize) {
    if ($Judgment -notin @("normal", "abnormal", "FAIL")) { Fail "Finalize requires Judgment normal, abnormal, or FAIL" }
    $manifestPath = Join-Path $evidenceDir "manifest.json"
    if (-not (Test-Path -LiteralPath $manifestPath)) { Fail "manifest missing: $manifestPath" }
    $manifest = Read-JsonFile $manifestPath
    if ([string]$manifest.evidence_schema -ne "2") { Fail "refusing to rewrite legacy evidence" }
    $conditions = [ordered]@{
        run_id = $manifest.run_id
        mode = $manifest.mode
        source_state = $manifest.source_state
        exe = $manifest.exe
        capture_conditions = $manifest.capture_conditions
        seat_configuration = $manifest.seat_configuration
        inputs = $manifest.inputs
    }
    Write-EvidenceMetadata -EvidenceDir $evidenceDir -Conditions $conditions -Finalize -Judgment $Judgment
    $summaryPath = Join-Path $evidenceDir "run_summary.json"
    if (Test-Path -LiteralPath $summaryPath) {
        $summary = Read-JsonFile $summaryPath
        $gateResultPath = Join-Path $evidenceDir "gate_result.json"
        if (Test-Path -LiteralPath $gateResultPath) {
            $gateResult = Read-JsonFile $gateResultPath
            if ($gateResult.run_id -eq $manifest.run_id) {
                $summary | Add-Member -NotePropertyName gate_verdict -NotePropertyValue $gateResult.verdict -Force
            }
            # summary.result requires BOTH a PASS gate verdict and a
            # normal image judgment (2026-12-28 correction). Either one
            # missing keeps result FAIL and records the reason.
            $gatePass = $null -ne $gateResult -and [string]$gateResult.verdict -eq "PASS"
            $summary.result = if ($Judgment -eq "normal" -and $gatePass) { "PASS" } else { "FAIL" }
            $resultReason = if ($summary.result -eq "PASS") { "gate PASS + judgment normal" } else { "gate verdict=$([string]$gateResult.verdict) judgment=$Judgment" }
            $summary | Add-Member -NotePropertyName result_reason -NotePropertyValue $resultReason -Force
        }
        $summary | Add-Member -NotePropertyName image_judgment -NotePropertyValue $Judgment -Force
        Write-JsonFile $summaryPath $summary
    }
    exit 0
}

foreach ($required in @(@("exe", $exeFull), @("iso", $isoFull), @("gs dll", $gsDllFull), @("state asset", $stateLoadFull), @("p1 input", $p1Full), @("p2 input", $p2Full))) {
    if (-not (Test-Path -LiteralPath $required[1] -PathType Leaf)) { Fail "$($required[0]) missing: $($required[1])" }
}
if (-not (Test-Path -LiteralPath $gsResourcesFull -PathType Container)) { Fail "gs resources missing: $gsResourcesFull" }
if (-not (Test-Path -LiteralPath $generatedDirFull -PathType Container)) { Fail "generated dir missing: $generatedDirFull" }
if (-not (Test-Path -LiteralPath $sourceDirFull -PathType Container)) { Fail "source dir missing: $sourceDirFull" }
if (-not (Test-Path -LiteralPath $workDir -PathType Container)) { Fail "working directory missing: $workDir" }
. (Join-Path $root "tools\run\extracted_hash_check.ps1")
try { Assert-ExtractedHashes -ExtractedDir (Split-Path -Parent $isoFull) } catch { Fail $_.Exception.Message }
if ($RequireLiveGenerated) {
    # Current-source builds must use the vendor/new-ggpo live generated
    # files (17 parts + register + ps2_recompiled_functions.cpp). Stale
    # or regen generated code produced black-screen exes (2026-12-28).
    function Get-Sha256Hex([string]$Path) {
        $sha = [System.Security.Cryptography.SHA256]::Create()
        try {
            $hash = $sha.ComputeHash([System.IO.File]::ReadAllBytes($Path))
            return ([System.BitConverter]::ToString($hash) -replace '-', '')
        } finally { $sha.Dispose() }
    }
    $liveRunner = Join-Path $root "vendor\new-ggpo\PS2Recomp\ps2xRuntime\src\runner"
    $liveGenDir = Join-Path $liveRunner "generated"
    if (-not (Test-Path -LiteralPath $liveGenDir -PathType Container)) {
        Fail "live-generated directory missing: $liveGenDir (vendor/new-ggpo not synced to this host)"
    }
    $targets = @()
    foreach ($part in (Get-ChildItem -LiteralPath $liveGenDir -Filter "ps2_recompiled_functions_part_*.cpp" -File | Sort-Object Name)) {
        $targets += @{ Name = $part.Name; Live = $part.FullName; Cand = Join-Path $generatedDirFull $part.Name }
    }
    foreach ($name in @("register_functions.cpp", "ps2_recompiled_functions.cpp")) {
        $targets += @{ Name = $name; Live = Join-Path $liveRunner $name; Cand = Join-Path (Split-Path $generatedDirFull -Parent) $name }
    }
    foreach ($t in $targets) {
        if (-not (Test-Path -LiteralPath $t.Live)) { Fail "live-generated missing: $($t.Name)" }
        if (-not (Test-Path -LiteralPath $t.Cand)) { Fail "generated file missing: $($t.Name)" }
        if ((Get-Sha256Hex $t.Live) -ne (Get-Sha256Hex $t.Cand)) { Fail "generated file differs from vendor/new-ggpo live import: $($t.Name)" }
    }
    Write-Output "live-generated: OK ($($targets.Count) files match vendor/new-ggpo)"
}

$captureList = @()
foreach ($token in ($CaptureFrames -split ",")) {
    $value = 0
    if (-not [int]::TryParse($token.Trim(), [ref]$value)) { Fail "invalid capture frame: $token" }
    $captureList += $value
}
if ($captureList.Count -lt 3) { Fail "capture list too short" }
for ($i = 1; $i -lt $captureList.Count; $i++) {
    if ($captureList[$i] -le $captureList[$i - 1]) { Fail "capture frames must be strictly increasing" }
}
foreach ($frame in $captureList) { if ($frame -ge $TargetFrames) { Fail "capture frame $frame must be below target $TargetFrames" } }
if (-not ($captureList | Where-Object { $_ -le 6000 })) { Fail "capture list has no menu frame" }
if (-not ($captureList | Where-Object { $_ -gt 6501 -and $_ -lt $TargetFrames })) { Fail "capture list has no battle frame" }
if ($captureList[-1] -lt $TargetFrames - 100) { Fail "last capture is not near target" }

$p1Text = [System.IO.File]::ReadAllText($p1Full)
$p2Text = [System.IO.File]::ReadAllText($p2Full)
if ([string]::IsNullOrWhiteSpace($p1Text) -or [string]::IsNullOrWhiteSpace($p2Text)) { Fail "input script is empty" }
$p1Hash = (Get-FileHash -LiteralPath $p1Full -Algorithm SHA256).Hash
$p2Hash = (Get-FileHash -LiteralPath $p2Full -Algorithm SHA256).Hash
$exeInfo = Get-HashInfo $exeFull
if ($null -eq $exeInfo) { Fail "exe missing: $exeFull" }
$sidecarPath = Join-Path (Split-Path $exeFull -Parent) "ps2EntryRunner.manifest.json"
$exeManifest = $null
if (Test-Path -LiteralPath $sidecarPath) { $exeManifest = Read-JsonFile $sidecarPath }
if (-not $DevExe) {
    & python (Join-Path $root "tools\build\check_run_exe.py") -ExePath $exeFull
    if ($LASTEXITCODE -ne 0) { Fail "release-exe gate blocked" }
}

$sourceCommit = if (-not [string]::IsNullOrWhiteSpace($SourceCommit)) { $SourceCommit } elseif ($null -ne $exeManifest -and $exeManifest.vendor.head) { [string]$exeManifest.vendor.head } else { Get-GitHead $sourceDirFull }
$sourceDateBasis = if (-not [string]::IsNullOrWhiteSpace($SourceDate)) { "explicit" } elseif ($null -ne $exeManifest -and $exeManifest.created_at) { "exe_manifest_created_at" } else { "git_commit" }
$sourceDate = if (-not [string]::IsNullOrWhiteSpace($SourceDate)) { $SourceDate } elseif ($null -ne $exeManifest -and $exeManifest.created_at) { [string]$exeManifest.created_at } else { Get-GitDate $sourceDirFull $sourceCommit }
if ([string]::IsNullOrWhiteSpace($sourceCommit) -or [string]::IsNullOrWhiteSpace($sourceDate)) { Fail "source commit/date could not be determined" }
$registerPath = Join-Path $sourceDirFull "ps2xRuntime/src/runner/register_functions.cpp"
if (-not (Test-Path -LiteralPath $registerPath -PathType Leaf)) { Fail "register_functions.cpp missing: $registerPath" }
$generatedParts = @()
foreach ($file in (Get-ChildItem -LiteralPath $generatedDirFull -Filter "ps2_recompiled_functions_part_*.cpp" | Sort-Object Name)) {
    $generatedParts += [ordered]@{ name = $file.Name; sha256 = (Get-FileHash -LiteralPath $file.FullName -Algorithm SHA256).Hash; size = $file.Length }
}
if ($generatedParts.Count -ne 17) { Fail "expected 17 generated parts, found $($generatedParts.Count)" }
foreach ($p in @($evidenceDir, $exeFull, $isoFull)) {
    if ($p.Length -ge 260) { Fail "path too long (>=260 MAX_PATH): $p" }
}
if (Test-Path -LiteralPath $evidenceDir) { Fail "evidence dir already exists: $evidenceDir" }
New-Item -ItemType Directory -Path (Join-Path $evidenceDir "logs") -Force | Out-Null
New-Item -ItemType Directory -Path (Join-Path $evidenceDir "seat1") -Force | Out-Null
if ($Mode -eq "ggpo_2seat") { New-Item -ItemType Directory -Path (Join-Path $evidenceDir "seat2") -Force | Out-Null }

$runId = "$Slug-$([guid]::NewGuid().ToString('N').Substring(0, 24))"
$scenarioName = if (-not [string]::IsNullOrWhiteSpace($Scenario)) { $Scenario } else { "$Mode-state-load-$StateLoadAt" }
$recipe = [ordered]@{
    script = Get-HashInfo $PSCommandPath
    seat_launcher = Get-HashInfo (Join-Path $root "tools\run\online_seat_launch.ps1")
    runner_launcher = Get-HashInfo (Join-Path $root "tools\run\launch_runner.ps1")
}
$stateAssetInfo = Get-HashInfo $stateLoadFull
if ($null -eq $stateAssetInfo) { Fail "state asset missing: $stateLoadFull" }
$ps2xEnv = [ordered]@{}
foreach ($entry in ([System.Environment]::GetEnvironmentVariables()).GetEnumerator() | Sort-Object Name) {
    if ($entry.Name -like "PS2X_*") { $ps2xEnv[$entry.Name] = $entry.Value }
}
$environment = [ordered]@{
    ps2x_env = $ps2xEnv
    run_params = [ordered]@{
        frame_delay = $FrameDelay
        input_delay_frames_seat2 = $InputDelayFrames
        remote_input_hold_frames_seat2 = $RemoteInputHoldFrames
        capture_frames = $CaptureFrames
        target_frames = $TargetFrames
        timeout_ms = $TimeoutMs
        port_base = $PortBase
        state_load_at = $StateLoadAt
        state_load_path = $stateLoadFull
        p1_input_file = $p1Full
        p2_input_file = $p2Full
    }
}
$sourceState = [ordered]@{ commit = $sourceCommit; date = $sourceDate; date_basis = $sourceDateBasis; tree = $sourceDirFull }
$captureConditions = [ordered]@{
    frames = $captureList
    count = $captureList.Count
    method = "PS2X_ONLINE_CAPTURE_FRAMES@PS2Runtime::step"
    target_frames = $TargetFrames
    state_load_at = $StateLoadAt
    state_load_path = $stateLoadFull
}
$windowOffsets = if ($Mode -eq "single") { [int[]]@(0) } else { [int[]]@(0, 660) }
$seatConfiguration = [ordered]@{
    seats = if ($Mode -eq "single") { 1 } else { 2 }
    port_base = $PortBase
    nat_mode = "off"
    local_input = "script"
    window_offsets = $windowOffsets
    frame_delay = $FrameDelay
    input_delay_frames_seat2 = $InputDelayFrames
    remote_input_hold_frames_seat2 = $RemoteInputHoldFrames
}
$inputs = [ordered]@{
    p1_file = $p1Full
    p1_sha256 = $p1Hash
    p1_script = $p1Text
    p2_file = $p2Full
    p2_sha256 = $p2Hash
    p2_script = $p2Text
}
$externalInputs = [ordered]@{ iso = $isoFull; gs_dll = $gsDllFull; gs_resources = $gsResourcesFull }
$manifest = [ordered]@{
    slug = $Slug
    run_id = $runId
    started_at = (Get-Date).ToString("o")
    mode = $Mode
    scenario = $scenarioName
    recipe = $recipe
    state_asset = $stateAssetInfo
    environment = $environment
    judgment = "pending"
    source_state = $sourceState
    exe = $exeInfo
    capture_conditions = $captureConditions
    seat_configuration = $seatConfiguration
    inputs = $inputs
    external_inputs = $externalInputs
    generated_parts = $generatedParts
    register_functions = Get-HashInfo $registerPath
    dev_exe = [bool]$DevExe
    target_frames = $TargetFrames
    timeout_ms = $TimeoutMs
    port_base = $PortBase
    capture_frames = $CaptureFrames
    nat_mode = "off"
    git_main_head = Get-GitHead $root
    git_vendor_head = $sourceCommit
}
Write-JsonFile (Join-Path $evidenceDir "manifest.json") $manifest
$metadata = [ordered]@{
    run_id = $runId
    mode = $Mode
    scenario = $scenarioName
    recipe = $recipe
    state_asset = $stateAssetInfo
    environment = $environment
    source_state = $sourceState
    exe = $exeInfo
    capture_conditions = $captureConditions
    seat_configuration = $seatConfiguration
    inputs = $inputs
}
Write-EvidenceMetadata -EvidenceDir $evidenceDir -Conditions $metadata -Initialize
if ($DryRun) { exit 0 }

$logDir = Join-Path $evidenceDir "logs"
$summary = [ordered]@{ slug = $Slug; run_id = $runId; mode = $Mode; finished_at = (Get-Date).ToString("o"); result = "FAIL"; seats = @() }

if ($Mode -eq "single") {
    $captureDir = Join-Path $evidenceDir "seat1"
    $cacheDir = Join-Path $evidenceDir "gs_cache"
    New-Item -ItemType Directory -Path $cacheDir -Force | Out-Null
    $environment = [ordered]@{
        PS2X_LOCAL_PLAY = "1"
        PS2X_LOCAL_TARGET_FRAMES = [string]$TargetFrames
        PS2X_SCHED_DETERMINISTIC = "1"
        PS2X_GS_BACKEND = "pcsx2"
        PS2X_GS_AUTHORITATIVE = "1"
        PS2X_PCSX2GS_DLL = $gsDllFull
        PS2X_PCSX2GS_RESOURCES = $gsResourcesFull
        PS2X_PCSX2GS_CACHE = $cacheDir
        PS2X_PCSX2GS_VSYNC = "0"
        PS2X_ONLINE_INPUT_FILE = $p1Full
        PS2X_ONLINE_INPUT_P2 = $p2Text
        PS2X_ONLINE_SCENE_TRACE = "1"
        PS2X_ONLINE_OBS_CHECKSUM = "1"
        PS2X_STATE_LOAD_AT = [string]$StateLoadAt
        PS2X_STATE_LOAD_PATH = $stateLoadFull
        PS2X_CD_REGISTRY_RESTORE = "1"
        PS2X_ONLINE_CAPTURE_FRAMES = $CaptureFrames
        PS2X_ONLINE_CAPTURE_DIR = $captureDir
    }
    $environmentPath = Join-Path $evidenceDir "single_env.json"
    Write-JsonFile $environmentPath $environment
    & $pwshExe -NoProfile -File (Join-Path $root "tools\run\launch_runner.ps1") -ExePath $exeFull -Arguments $isoFull -EnvironmentJsonFile $environmentPath -TimeoutMs $TimeoutMs -LogPrefix "$Slug-single" -WorkingDirectory $workDir -LogDirectory $logDir
    $exitCode = $LASTEXITCODE
    $captures = @(Get-Captures $captureDir)
    $summary.seats += [ordered]@{ seat = 1; exit = $exitCode; captures = $captures; capture_count = $captures.Count }
    if ($exitCode -eq 0 -and $captures.Count -gt 0) { $summary.result = "PASS" }
    # Mechanical screen-confirmation gate, same as ggpo_2seat: reference
    # comparison is mandatory; without -ReferenceDir the gate FAILs and the
    # result is forced to FAIL (no PENDING_IMAGE_REVIEW PASS path).
    Write-JsonFile (Join-Path $evidenceDir "run_summary.json") $summary
    $gateArgs = @("-NoProfile", "-File", (Join-Path $root "tools\run\visual_gate_check.ps1"), "-EvidenceDir", $evidenceDir)
    if (-not [string]::IsNullOrWhiteSpace($ReferenceDir)) { $gateArgs += @("-ReferenceDir", $ReferenceDir) }
    & $pwshExe @gateArgs
    $gateExit = $LASTEXITCODE
    $summary = Read-JsonFile (Join-Path $evidenceDir "run_summary.json")
    $summary | Add-Member -NotePropertyName gate_verdict -NotePropertyValue $(if ($gateExit -eq 0) { "PASS" } else { "FAIL" }) -Force
    if ($gateExit -ne 0) { $summary.result = "FAIL" }
} else {
    foreach ($port in @($PortBase, $PortBase + 1)) {
        $udp = @(Get-NetUDPEndpoint -LocalPort $port -ErrorAction SilentlyContinue)
        $tcp = @(Get-NetTCPConnection -LocalPort $port -ErrorAction SilentlyContinue)
        if ($udp.Count -gt 0 -or $tcp.Count -gt 0) { Fail "port $port already in use" }
    }
    & "$root\tools\run\check_ggpo_firewall.ps1" -PortBase $PortBase
    if ($LASTEXITCODE -ne 0) { Fail "firewall preflight failed" }
    $processes = @()
    foreach ($seat in 1, 2) {
        $inputFile = if ($seat -eq 1) { $p1Full } else { $p2Full }
        $captureDir = Join-Path $evidenceDir "seat$seat"
        $cacheDir = Join-Path $evidenceDir "gs_cache_seat$seat"
        New-Item -ItemType Directory -Path $cacheDir -Force | Out-Null
        $seatInputDelay = if ($seat -eq 2) { "$InputDelayFrames" } else { "0" }
        $seatRemoteHold = if ($seat -eq 2) { "$RemoteInputHoldFrames" } else { "0" }
        $arguments = @("-NoProfile", "-File", (Join-Path $root "tools\run\online_seat_launch.ps1"),
            "-Seat", "$seat", "-PortBase", "$PortBase", "-TargetFrames", "$TargetFrames", "-TimeoutMs", "$TimeoutMs", "-ConnectTimeoutMs", "600000",
            "-LogPrefix", "$Slug-seat$seat", "-ExePath", $exeFull, "-IsoPath", $isoFull, "-GSDll", $gsDllFull, "-GsResources", $gsResourcesFull,
            "-CaptureFrames", $CaptureFrames, "-CaptureDir", $captureDir, "-LogDirectory", $logDir, "-WorkingDirectory", $workDir, "-GSCacheDir", $cacheDir,
            "-LocalInput", "script", "-InputScriptFile", $inputFile, "-InputLog", "-SeatLog", "-ObsChecksum", "-NoNav",
            "-StateLoadAt", "$StateLoadAt", "-StateLoadPath", $stateLoadFull, "-FrameDelay", "$FrameDelay",
            "-InputDelayFrames", $seatInputDelay, "-RemoteInputHoldFrames", $seatRemoteHold)
        if ($DevExe) { $arguments += "-DevExe" }
        $process = Start-Process -FilePath $pwshExe -ArgumentList $arguments -WorkingDirectory $workDir -WindowStyle Hidden -PassThru
        $processes += [pscustomobject]@{ Seat = $seat; Prefix = "$Slug-seat$seat"; Process = $process; TimedOut = $false }
    }
    foreach ($entry in $processes) {
        if (-not $entry.Process.WaitForExit($TimeoutMs + 120000)) {
            $entry.TimedOut = $true
            & taskkill /PID $entry.Process.Id /T /F 2>$null | Out-Null
            $entry.Process.WaitForExit()
        }
    }
    $allPass = $true
    foreach ($entry in $processes) {
        $seat = $entry.Seat
        $prefix = $entry.Prefix
        $outLog = Join-Path $logDir "${prefix}_out.log"
        $errLog = Join-Path $logDir "${prefix}_err.log"
        foreach ($pair in @(@($outLog, "seat${seat}_out.log"), @($errLog, "seat${seat}_err.log"))) {
            if (Test-Path -LiteralPath $pair[0]) { Copy-Item -LiteralPath $pair[0] -Destination (Join-Path $evidenceDir $pair[1]) -Force }
        }
        $exitCode = if ($entry.TimedOut) { 2 } else { $entry.Process.ExitCode }
        $gpu = if (Test-Path -LiteralPath $outLog) { @(Select-String -Path $outLog -Pattern "\[gs-backend\] mode=gpu" -ErrorAction SilentlyContinue).Count } else { 0 }
        $session = 0; $sessionFrame = 0; $loopFrames = 0; $loopEndFound = $false; $inBattle = $false; $ggpo1003 = 0; $rollbackEvents = @()
        if (Test-Path -LiteralPath $errLog) {
            $session = @(Select-String -Path $errLog -Pattern "session established" -ErrorAction SilentlyContinue).Count
            $match = Select-String -Path $errLog -Pattern "\[online\] loop end frames=(\d+) inBattle=(\d)" -ErrorAction SilentlyContinue | Select-Object -Last 1
            if ($match) { $loopFrames = [int]$match.Matches[0].Groups[1].Value; $loopEndFound = $true; $inBattle = ($match.Matches[0].Groups[2].Value -eq "1") }
            $match = Select-String -Path $errLog -Pattern "\[online\] battle entry frame=(\d+) session established" -ErrorAction SilentlyContinue | Select-Object -Last 1
            if ($match) { $sessionFrame = [int]$match.Matches[0].Groups[1].Value }
            $ggpo1003 = @(Select-String -Path $errLog -Pattern "\[ggpo:event\] code=1003" -ErrorAction SilentlyContinue).Count
            foreach ($line in @(Select-String -Path $errLog -Pattern "\[ggpo:rollback\] seat=\d+ loaded=(\d+) lastSaved=(\d+) depth=(\d+)" -ErrorAction SilentlyContinue)) {
                $rollbackEvents += [ordered]@{ loaded = [int]$line.Matches[0].Groups[1].Value; lastSaved = [int]$line.Matches[0].Groups[2].Value; depth = [int]$line.Matches[0].Groups[3].Value }
            }
        }
        $captures = @(Get-Captures (Join-Path $evidenceDir "seat$seat"))
        $pass = (-not $entry.TimedOut -and $exitCode -eq 0 -and $gpu -ge 1 -and $session -ge 1 -and $loopEndFound -and $loopFrames -ge $TargetFrames -and $captures.Count -gt 0)
        if (-not $pass) { $allPass = $false }
        $summary.seats += [ordered]@{
            seat = $seat; exit = $exitCode; gpu = $gpu; session_established = $session; session_frame = $sessionFrame;
            ggpo_event_1003 = $ggpo1003; inBattle = $inBattle; rollback_lines = $rollbackEvents.Count; rollback_events = $rollbackEvents;
            loop_end_frames = $loopFrames; loop_end_found = $loopEndFound; capture_count = $captures.Count; pass = $pass; captures = $captures
        }
    }
    if ($allPass) { $summary.result = "PASS" }
    Write-JsonFile (Join-Path $evidenceDir "run_summary.json") $summary
    $gateArgs = @("-NoProfile", "-File", (Join-Path $root "tools\run\visual_gate_check.ps1"), "-EvidenceDir", $evidenceDir)
    if (-not [string]::IsNullOrWhiteSpace($ReferenceDir)) { $gateArgs += @("-ReferenceDir", $ReferenceDir) }
    & $pwshExe @gateArgs
    $gateExit = $LASTEXITCODE
    $summary = Read-JsonFile (Join-Path $evidenceDir "run_summary.json")
    $summary | Add-Member -NotePropertyName gate_verdict -NotePropertyValue $(if ($gateExit -eq 0) { "PASS" } else { "FAIL" }) -Force
    if ($gateExit -ne 0) { $summary.result = "FAIL" }
    Write-JsonFile (Join-Path $evidenceDir "run_summary.json") $summary
    # Write run_binding.json (design v6 condition 4) so checkpoint
    # registration / promotion can recompute the binding hash. Without
    # it, battle evidence could never be checkpointed.
    . (Join-Path $root "tools\run\binding_util.ps1")
    $bindingManifest = Read-JsonFile (Join-Path $evidenceDir "manifest.json")
    $bindingSeatLogs = @()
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
        $bindingSeatLogs += $entry
    }
    $bindingCaptures = @()
    foreach ($seat in @(1, 2)) {
        foreach ($f in (Get-ChildItem -LiteralPath (Join-Path $evidenceDir "seat$seat") -Filter "capture_*.png" -ErrorAction SilentlyContinue | Sort-Object Name)) {
            $bindingCaptures += [ordered]@{ seat = $seat; name = $f.Name; sha256 = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash; size = $f.Length }
        }
    }
    $binding = [ordered]@{
        run_id = [string]$bindingManifest.run_id
        slug = [string]$bindingManifest.slug
        manifest_sha256 = (Get-FileHash -LiteralPath (Join-Path $evidenceDir "manifest.json") -Algorithm SHA256).Hash
        gate_result_sha256 = (Get-FileHash -LiteralPath (Join-Path $evidenceDir "gate_result.json") -Algorithm SHA256).Hash
        run_summary_sha256 = (Get-FileHash -LiteralPath (Join-Path $evidenceDir "run_summary.json") -Algorithm SHA256).Hash
        exe_sha256 = [string]$bindingManifest.exe.sha256
        seat_logs = $bindingSeatLogs
        captures = $bindingCaptures
    }
    $binding["binding_hash"] = Get-BindingHash $binding
    $binding | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $evidenceDir "run_binding.json") -Encoding utf8
    # Checkpoint registration is only attempted on a mechanical-gate PASS
    # with a run_binding.json present (design v6 condition 4). Without the
    # binding, registration is skipped (never forced on a FAIL run).
    if ($gateExit -eq 0 -and (Test-Path -LiteralPath (Join-Path $evidenceDir "run_binding.json"))) {
        & $pwshExe -NoProfile -File (Join-Path $root "tools\run\checkpoint_register.ps1") -EvidenceDir $evidenceDir
        if ($LASTEXITCODE -ne 0) { Fail "checkpoint registration failed" }
    }
}

if ($Mode -eq "single") { Write-JsonFile (Join-Path $evidenceDir "run_summary.json") $summary }
$finalJudgment = if ($summary.result -eq "FAIL") { "FAIL" } else { "pending" }
$metadata.judgment = $finalJudgment
Write-EvidenceMetadata -EvidenceDir $evidenceDir -Conditions $metadata -Finalize -Judgment $finalJudgment
$summary | Add-Member -NotePropertyName image_judgment -NotePropertyValue $finalJudgment -Force
Write-JsonFile (Join-Path $evidenceDir "run_summary.json") $summary
Write-Output "ggpo-battle-evidence: result=$($summary.result) judgment=$finalJudgment evidence=$evidenceDir"
exit $(if ($summary.result -eq "PASS") { 0 } else { 1 })
