<#
.SYNOPSIS
    One online-battle seat: build the GGPO online environment and launch the
    runner via launch_runner.ps1. GPU GS only (CPU GS forbidden, user decision
    2026-12-11). Used by online_battle_start.ps1; runnable standalone.
.PARAMETER Seat
    1 or 2. Seat 1 binds port $PortBase, peer $PortBase+1; seat 2 the reverse.
.PARAMETER PortBase
    First port of the loopback pair (default 25500).
.PARAMETER TargetFrames
    GGPO online target frames (default 8000). Battle entry is ~frame 6501 with
    the standard nav; the loop steps until this target.
.PARAMETER TimeoutMs
    launch_runner bounded wait in ms (default 600000). Must exceed expected run
    time; on timeout launch_runner KILLS the runner.
.PARAMETER ConnectTimeoutMs
    PS2X_GGPO_CONNECT_TIMEOUT_MS in ms (default 60000). Seat 1's peer-arrival
    window once the battle-entry session starts. Raise when seat 2 may start
    late (e.g. wrapper retry after a transient GS window-creation failure).
.PARAMETER LogPrefix
    Log prefix (default online_seat$Seat). Produces <prefix>_out.log/_err.log.
.LINK
    docs/ai/reference/online-match-runbook.md
#>
[CmdletBinding()]
param(
    [ValidateSet(1, 2)]
    [int]$Seat = 1,
    [int]$PortBase = 25500,
    [int]$TargetFrames = 8000,
    [int]$TimeoutMs = 600000,
    [int]$ConnectTimeoutMs = 60000,
    # Peer host for the GGPO endpoint (default 127.0.0.1 = local 2-seat loopback,
    # unchanged behavior). Cross-machine live seats pass the remote host IP, e.g.
    # -PeerHost 192.168.2.114 (seat on .104) so the two machines connect over LAN.
    [string]$PeerHost = "127.0.0.1",
    [string]$LogPrefix = "",
    # Default exe = Release LTCG line (gate 1, user instruction 2026-12-14).
    # Dev/Custom/no-LTCG exes are blocked by the release-exe gate below unless -DevExe.
    [string]$ExePath = "scratch/build/PS2Recomp_unified_release_ltcg/ps2xRuntime/Release/ps2EntryRunner.exe",
    [string]$IsoPath = "scratch/extracted/SLPM_666.60",
    [switch]$McSyncDiag,            # PS2X_MC_SYNC_DIAG=1 (idle sceMcSync aggregate counter)
    [switch]$McSyncForceIdle,       # PS2X_MC_SYNC_FORCE_IDLE=1 (verification experiment: force idle -1)
    [int]$WallWatchdogMs = 0,       # >0 = PS2X_WALL_WATCHDOG_MS (vblank stall slot dump; 0=unset/OFF)
    [switch]$SlotTrace,             # PS2X_SLOT_TRACE=1 (pump-gate 8774 change trace)
    [switch]$EntryTrace,            # PS2X_ENTRY_TRACE=1 (scene-entry phase trace; 6504-wall investigation)
    # Real-controller local input (2026-12-14, user instruction): per-seat env
    # split. "hid" = PS2X_ONLINE_LOCAL_INPUT=hid (live HID branch in
    # onlineLocalButtons; seat-based port seat1->0/seat2->1). "script" (or any
    # other value) = synthetic side (script > nav > released) and the seat
    # never opens a pad device. Empty = env unset (runner default = synthetic).
    [ValidateSet("", "hid", "script", "virtual")]
    [string]$LocalInput = "",
    [string]$PadVidPid = "",        # PS2X_PAD_CONTROLLER_VID_PID (e.g. 054C:0DF2 = DualSense Edge); empty = unset
    [switch]$InputLog,              # PS2X_ONLINE_INPUT_LOG=1 (script edges + state-checksum + rollback + peer-stats; peer-stats buffered since vendor f322610)
    # Per-observation-element gates (vendor addendum 50 split; KI-46 isolation runs
    # 2026-12-15): standalone toggles for the per-frame cerr writes so controlled
    # ON/OFF runs isolate a single observer variable. Off by default = unchanged.
    [switch]$ObsChecksum,           # PS2X_ONLINE_OBS_CHECKSUM=1 (only [ggpo:state-checksum] per-frame line)
    [switch]$ObsPeerstats,          # PS2X_ONLINE_OBS_PEERSTATS=1 (only buffered peer-stats)
    [switch]$SeatLog,               # PS2X_GGPO_SEAT_LOG=1 ([ggpo:seat] per-frame confirmed input)
    [switch]$PhaseTiming,           # PS2X_GGPO_PHASE_TIMING=1 (phase split diagnostic)
    [int]$PhaseAggMs = 0,           # PS2X_PHASE_TIMING_AGG_MS (>0 = window-aggregated lines; 0 = unset/per-frame)
    [string]$InputScript = "",      # PS2X_ONLINE_INPUT (inline per-seat frame-locked script; start:end@NAME|...)
    [string]$InputScriptFile = "",  # PS2X_ONLINE_INPUT_FILE (script file path; takes precedence over inline)
    [string]$VirtualInputFile = "", # PS2X_ONLINE_VIRTUAL_INPUT_FILE (virtual input through the HID sampling path; LocalInput=virtual)
    [string]$VirtualInput = "",     # PS2X_ONLINE_VIRTUAL_INPUT (inline virtual input; LocalInput=virtual)
    [string]$InputP2 = "",          # PS2X_ONLINE_INPUT_P2 (LOCAL-phase P2 script events, inline only)
    # Charselect snapshot dump/load + session-at policy (Phase B verification,
    # decisions/2026-12-15). 0/empty = unset = unchanged behavior.
    [uint64]$StateDumpAt = 0,       # PS2X_STATE_DUMP_AT (dump GameState at this frame)
    [string]$StateDumpPath = "",    # PS2X_STATE_DUMP_PATH (snapshot asset path)
    [uint64]$StateLoadAt = 0,       # PS2X_STATE_LOAD_AT (load snapshot at this frame)
    [string]$StateLoadPath = "",    # PS2X_STATE_LOAD_PATH (snapshot asset path)
    [ValidateSet("", "ready")]
    [string]$SessionAt = "",        # PS2X_ONLINE_SESSION_AT (ready = GGPO starts at blackout release)
    [switch]$PadReadDiag,           # PS2X_PAD_READ_DIAG=1 ([padread] change lines, cap 128/run)
    [string]$CaptureFrames = "",    # PS2X_ONLINE_CAPTURE_FRAMES (comma-separated vblank list)
    [string]$CaptureDir = "",       # PS2X_ONLINE_CAPTURE_DIR (default when empty: scratch/runs/online_capture)
    [string]$LogDirectory = "",
    [string]$WorkingDirectory = "",
    [string]$GSCacheDir = "",
    [string]$GSDll = "scratch/build/pcsx2gs/Release/pcsx2gs.dll",
    [string]$GsResources = "scratch/vendor_unified/PS2Recomp/ps2xRuntime/third_party/pcsx2gs_ref/pcsx2-gs/resources",
    [ValidateSet("", "off", "punch", "relay", "auto", "stun-mqtt")]
    [string]$NatMode = "",
    [string]$NatServer = "",
    [string]$NatRoom = "",
    [string]$NatRoomCode = "",  # "RoomId:secret" connection code (host-generated);
                                # sets PS2X_GGPO_ROOM and PS2X_GGPO_ROOM_SECRET
    [string]$NatStunServer = "",
    [string]$NatMqttBroker = "",
    [switch]$NatUpnp,
    # -DevExe: explicit development escape for the release-exe gate (2026-12-14).
    # Judgment runs (speed/GGPO/production) must not use dev/Custom/no-LTCG exes;
    # the gate below blocks them unless this switch is given.
    [switch]$DevExe,
    [switch]$NoNav,            # omit PS2X_ONLINE_NAV entirely (800-default runs:
                               # the charselect asset already restores the select screen)
    [string]$NavValue = "",    # override PS2X_ONLINE_NAV schedule (e.g. post-load only)
    [int]$FrameDelay = 2,      # PS2X_GGPO_FRAME_DELAY (runner default 2; depth-4/8
                               # bracket evidence uses 8 so prediction depth can reach 8)
    [int]$InputDelayFrames = 0, # PS2X_ONLINE_INPUT_DELAY_FRAMES (default 0 = off;
                               # shifts this seat's script input by N frames so
                               # the peer seat rolls back by up to N frames)
    [int]$WindowX = -1,             # PS2X_WINDOW_X override (-1 = seat default: seat1=0, seat2=660)
    [int]$WindowY = -1,             # PS2X_WINDOW_Y override (-1 = 0)
    [int]$RemoteInputHoldFrames = 0 # PS2X_GGPO_REMOTE_INPUT_HOLD_FRAMES (default 0
                               # = off; forward path holds the remote slot's
                               # input N frames before feeding it to step())
)
$ErrorActionPreference = "Stop"
# Root derived from script location (tools/run -> project root) so the same script
# works on .104 and .114 (C:\Build\HokutoConvert) without hardcoded paths.
$root = (Get-Item -LiteralPath $PSScriptRoot).Parent.Parent.FullName
. (Join-Path $root "tools\run\nat_connection_code.ps1")
if (-not $LogPrefix) { $LogPrefix = "online_seat$Seat" }

# Pre-launch required-file check (runner hardening (a), 2026-12-12 Step 2 tree):
# missing exe / ISO / GS DLL / GS resources exits immediately with a one-line
# reason (no dialog) before any process starts. Additive; behavior unchanged
# when all files are present.
$reqFiles = [ordered]@{ Exe = $ExePath; Iso = $IsoPath; GSDll = $GSDll; GsResources = $GsResources }
foreach ($req in $reqFiles.GetEnumerator()) {
    $reqPath = $req.Value
    if ($reqPath -notmatch '^[A-Za-z]:[\\/]') { $reqPath = Join-Path $root $reqPath }
    if (-not (Test-Path -LiteralPath $reqPath)) {
        Write-Output "online-seat-launch: seat$Seat missing required file ($($req.Key)): $reqPath"
        exit 1
    }
}

# Release-exe gate (preventive gate, user instruction 2026-12-14): dev/Custom/
# no-LTCG exes must not feed speed/GGPO/production judgment runs. Classification:
# sidecar manifest (ps2EntryRunner.manifest.json, written by tools/build/source_manifest.py)
# -> verified allowlist (tools/build/verified_release_exes.json) -> path class.
# Exit 0 = allowed; non-zero = blocked (re-run with -DevExe only for explicit dev work).
if (-not $DevExe) {
    & python "$root\tools\build\check_run_exe.py" -ExePath $ExePath
    if ($LASTEXITCODE -ne 0) {
        Write-Output "online-seat-launch: seat$Seat release-exe gate BLOCKED (check_run_exe exit $LASTEXITCODE). Judgment runs require a Release LTCG exe (sidecar manifest with flagcheck PASS, or verified allowlist). -DevExe is for explicit development runs only."
        exit 1
    }
}

# Firewall preflight (user instruction 2026-12-14): same read-only check as the
# orchestrator, so standalone seat launches are covered too. Never modifies the
# firewall; missing rules block the launch (commands printed by the check script).
& "$root\tools\run\check_ggpo_firewall.ps1" -PortBase $PortBase
if ($LASTEXITCODE -ne 0) {
    Write-Output "online-seat-launch: seat$Seat firewall preflight BLOCKED (check_ggpo_firewall exit $LASTEXITCODE). Do not launch until the missing rule(s) exist (elevated PowerShell, explicit user approval; docs/ai/reference/online-match-runbook.md)."
    exit 1
}

# Ports: seat1 = (PortBase, peer PortBase+1); seat2 = reverse.
$port = if ($Seat -eq 1) { $PortBase } else { $PortBase + 1 }
$peerPort = if ($Seat -eq 1) { $PortBase + 1 } else { $PortBase }

$envMap = [ordered]@{
    PS2X_GGPO_MODE                 = "online"
    PS2X_SCHED_DETERMINISTIC       = "1"
    # 800-default asset runs: the charselect asset restores the select screen
    # at load, so the first two START presses (1500/2500, title->charselect)
    # are unnecessary (ablation 2026-12-20: NoNav sticks at PLAYER SELECT;
    # 3500|4500|5500 starts the battle cleanly). Natural-boot (no asset) runs
    # need the full 5-press schedule via -NavValue.
    PS2X_ONLINE_NAV                = "3500:75|4500:75|5500:75"
    PS2X_GGPO_ONLINE_TARGET_FRAMES = "$TargetFrames"
    PS2X_GGPO_SEAT                 = "$Seat"
    PS2X_GGPO_PORT                = "$port"
    PS2X_GGPO_FRAME_DELAY         = "$FrameDelay"
    PS2X_ONLINE_INPUT_DELAY_FRAMES = "$InputDelayFrames"
    PS2X_GGPO_REMOTE_INPUT_HOLD_FRAMES = "$RemoteInputHoldFrames"
    PS2X_GGPO_PEER                 = "${PeerHost}:$peerPort"
    PS2X_GGPO_CONNECT_TIMEOUT_MS   = "$ConnectTimeoutMs"
    # GPU GS only (user decision 2026-12-11: CPU GS forbidden).
    PS2X_GS_BACKEND                = "pcsx2"
    PS2X_GS_AUTHORITATIVE          = "1"
    PS2X_PCSX2GS_DLL              = $GSDll
    PS2X_PCSX2GS_RESOURCES        = $GsResources
    PS2X_PCSX2GS_CACHE            = $(if ($GSCacheDir) { $GSCacheDir } else { "scratch/runs/online_seat$Seat/gs_cache" })
    PS2X_PCSX2GS_VSYNC            = "0"
}
# Multi-seat window offset: seats side by side for visual monitoring (user request 2026-12-13).
# seat1=(0,0), seat2=(660,0): window width 640 + 20px gap. C++ reads PS2X_WINDOW_X/Y (default unset = no override).
if ($NoNav) {
    $envMap.Remove("PS2X_ONLINE_NAV")
} elseif ($NavValue) {
    $envMap["PS2X_ONLINE_NAV"] = $NavValue
}
$winX = if ($WindowX -ge 0) { $WindowX } elseif ($Seat -eq 1) { 0 } else { 660 }
$winY = if ($WindowY -ge 0) { $WindowY } else { 0 }
$envMap["PS2X_WINDOW_X"] = "$winX"
$envMap["PS2X_WINDOW_Y"] = "$winY"
if ($McSyncDiag) {
    # Idle sceMcSync(-1) aggregate counter (MemoryCard.cpp); guest loading abort-path probe.
    $envMap["PS2X_MC_SYNC_DIAG"] = "1"
}
if ($McSyncForceIdle) {
    # Verification experiment (default OFF): force idle (-1) on every sceMcSync poll.
    $envMap["PS2X_MC_SYNC_FORCE_IDLE"] = "1"
    $envMap["PS2X_MC_SYNC_DIAG"] = "1"
}
if ($WallWatchdogMs -gt 0) {
    # Wall watchdog slot dump (main.cpp observer); 0/unset = OFF, default unchanged.
    $envMap["PS2X_WALL_WATCHDOG_MS"] = "$WallWatchdogMs"
}
if ($SlotTrace) {
    # Pump-gate slot change trace (main.cpp observer); unset = OFF, default unchanged.
    $envMap["PS2X_SLOT_TRACE"] = "1"
}
if ($EntryTrace) {
    # Function-entry phase trace (ps2_runtime.cpp dispatchGuestBranch); unset = OFF, default unchanged.
    $envMap["PS2X_ENTRY_TRACE"] = "1"
}
# Real-controller local input (2026-12-14): per-seat env split. seat1 = "hid"
# (+ optional VID:PID pin), seat2 = "script" (synthetic side; never opens a
# pad device). Empty = env unset (runner default = synthetic).
if ($LocalInput) {
    $envMap["PS2X_ONLINE_LOCAL_INPUT"] = $LocalInput
}
if ($PadVidPid) {
    $envMap["PS2X_PAD_CONTROLLER_VID_PID"] = $PadVidPid
}
if ($InputLog) {
    $envMap["PS2X_ONLINE_INPUT_LOG"] = "1"
}
if ($ObsChecksum) {
    $envMap["PS2X_ONLINE_OBS_CHECKSUM"] = "1"
}
if ($ObsPeerstats) {
    $envMap["PS2X_ONLINE_OBS_PEERSTATS"] = "1"
}
if ($SeatLog) {
    $envMap["PS2X_GGPO_SEAT_LOG"] = "1"
}
if ($PhaseTiming) {
    $envMap["PS2X_GGPO_PHASE_TIMING"] = "1"
}
if ($PhaseAggMs -gt 0) {
    $envMap["PS2X_PHASE_TIMING_AGG_MS"] = "$PhaseAggMs"
}
if ($InputScript) {
    $envMap["PS2X_ONLINE_INPUT"] = $InputScript
}
if ($InputScriptFile) {
    $envMap["PS2X_ONLINE_INPUT_FILE"] = $InputScriptFile
}
if ($VirtualInputFile) {
    $envMap["PS2X_ONLINE_VIRTUAL_INPUT_FILE"] = $VirtualInputFile
}
if ($VirtualInput) {
    $envMap["PS2X_ONLINE_VIRTUAL_INPUT"] = $VirtualInput
}
if ($InputP2) {
    $envMap["PS2X_ONLINE_INPUT_P2"] = $InputP2
}
if ($StateDumpAt -gt 0) {
    $envMap["PS2X_STATE_DUMP_AT"] = "$StateDumpAt"
}
if ($StateDumpPath) {
    $envMap["PS2X_STATE_DUMP_PATH"] = $StateDumpPath
}
if ($StateLoadAt -gt 0) {
    $envMap["PS2X_STATE_LOAD_AT"] = "$StateLoadAt"
}
if ($StateLoadPath) {
    $envMap["PS2X_STATE_LOAD_PATH"] = $StateLoadPath
}
if ($SessionAt) {
    $envMap["PS2X_ONLINE_SESSION_AT"] = $SessionAt
}
if ($PadReadDiag) {
    $envMap["PS2X_PAD_READ_DIAG"] = "1"
}
if ($CaptureFrames) {
    $envMap["PS2X_ONLINE_CAPTURE_FRAMES"] = $CaptureFrames
    if (-not $CaptureDir) { $CaptureDir = "scratch/runs/online_capture" }
    $envMap["PS2X_ONLINE_CAPTURE_DIR"] = $CaptureDir
}
    if ($NatMode) {
        # NAT traversal (docs/ai/reference/nat-traversal-design.md). NatServer is
        # the rendezvous (+ relay) server "host:port"; NatRoom is the room id
        # shared by both seats.
        $envMap["PS2X_GGPO_NAT"] = $NatMode
        if ($NatMode -eq "stun-mqtt") { $envMap["PS2X_GGPO_NAT_MODE"] = "stun-mqtt" }
    if ($NatServer) { $envMap["PS2X_GGPO_NAT_SERVER"] = $NatServer }
    if ($NatRoom)   { $envMap["PS2X_GGPO_ROOM"] = $NatRoom }
    if ($NatRoomCode) {
        $parsedCode = ConvertFrom-NatConnectionCode -Code $NatRoomCode
        if ($parsedCode.Valid) {
            $envMap["PS2X_GGPO_ROOM"] = $parsedCode.RoomId
            $envMap["PS2X_GGPO_ROOM_SECRET"] = $parsedCode.Secret
        } else {
            Write-Warning "NatRoomCode '$NatRoomCode' invalid: $($parsedCode.Error); ignored"
        }
    }
    if ($NatStunServer) { $envMap["PS2X_GGPO_STUN_SERVER"] = $NatStunServer }
    if ($NatMqttBroker) { $envMap["PS2X_GGPO_MQTT_BROKER"] = $NatMqttBroker }
    if ($NatUpnp) { $envMap["PS2X_GGPO_UPNP"] = "on" }
}
$envJson = $envMap | ConvertTo-Json -Compress

$runnerWorkingDirectory = if ($WorkingDirectory) { $WorkingDirectory } else { $root }
& "$root\tools\run\launch_runner.ps1" -ExePath $ExePath -Arguments $IsoPath `
    -EnvironmentJson $envJson -LogPrefix $LogPrefix -TimeoutMs $TimeoutMs `
    -WorkingDirectory $runnerWorkingDirectory -LogDirectory $LogDirectory
exit $LASTEXITCODE