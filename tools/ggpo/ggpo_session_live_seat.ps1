param(
    [int]$Seat = 1,
    [int]$Port = 25500,
    [Parameter(Mandatory = $true)][string]$Peer = "",
    [int]$TargetFrames = 200,
    [int]$FrameDelay = 2,
    [int]$ConnectTimeoutMs = 180000,
    [int]$Bit = 0,
    [int]$Period = 10,
    [string]$ExeRel = "scratch\build\PS2Recomp_ggpo_ninja\ps2xRuntime\ps2EntryRunner.exe",
    [string]$ElfRel = "scratch\extracted\SLPM_666.60",
    [string]$LogPrefix = "ggpo_live",
    [switch]$DebugHash,
    [switch]$SeatLog,
    [switch]$Delta
)
# ggpo_session_live_seat.ps1 — ONE GGPO session seat for LIVE online (2-machine)
# 60fps measurement (.104 local <-> .114 remote, real peers over the LAN).
#
# Unlike ggpo_session_loopback.ps1 (which launches BOTH seats on one machine over
# 127.0.0.1), this launches a SINGLE seat pointed at a REMOTE peer, so each machine
# runs its own seat and the two connect across the network. Used for the user-
# decided (b) live-online definitive 60fps confirmation (2026-12-10).
#
# delta OFF (gate OFF, pooled full save) per user decision. Deterministic scheduler
# + no heap guard (harness canon). frame_delay=2. Connect timeout is raised
# (default 180s) so the two seats overlap inside the connection gate while the
# remote seat is brought up via the relay (relay start latency is absorbed).
#
# Windows PowerShell 5.1 compatible (no pwsh on .114); comments in English per the
# global code-comment rule. M1: exe runs from its build dir with GGPO.dll beside it.
# M9: seat log names (ggpo_live_seat*) differ from the job slug.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location -LiteralPath $root
$exe = Join-Path $root $ExeRel
$elf = Join-Path $root $ElfRel
$exeDir = Split-Path -Parent $exe
if (-not (Test-Path -LiteralPath $exe)) { throw "exe not found: $exe" }
if (-not (Test-Path -LiteralPath (Join-Path $exeDir "GGPO.dll"))) { throw "GGPO.dll not found next to exe: $exeDir" }
if (-not (Test-Path -LiteralPath $elf)) { throw "elf not found: $elf" }
if ($Peer -eq "") { throw "Peer (remote IP:port) is required for a live seat" }
$scratchDir = Join-Path $root "scratch"
if (-not (Test-Path -LiteralPath $scratchDir)) {
    New-Item -ItemType Directory -Path $scratchDir -Force | Out-Null
}

# Session environment: delta OFF (pooled full save), deterministic scheduler, no
# heap guard. Live online: real-LAN peer + raised connect timeout for relay overlap.
$env:PS2X_GGPO_MODE = "session"
$env:PS2X_SCHED_DETERMINISTIC = "1"
$env:PS2X_GUEST_HEAP_GUARD = "0"
$env:PS2X_GGPO_FRAME_DELAY = "$FrameDelay"
$env:PS2X_GGPO_TARGET_FRAMES = "$TargetFrames"
$env:PS2X_GGPO_CONNECT_TIMEOUT_MS = "$ConnectTimeoutMs"
$env:PS2X_GGPO_TEST_INPUT = "0xFFFF"
$env:PS2X_GGPO_SEAT = "$Seat"
$env:PS2X_GGPO_PORT = "$Port"
$env:PS2X_GGPO_PEER = $Peer
$env:PS2X_GGPO_TEST_INPUT_BIT = "$Bit"
$env:PS2X_GGPO_TEST_INPUT_PERIOD = "$Period"
if ($DebugHash) { $env:PS2X_GGPO_DEBUG = "1" }
if ($SeatLog) { $env:PS2X_GGPO_SEAT_LOG = "1" }
if ($Delta) { $env:PS2X_GGPO_DELTA = "1" }

$outLog = Join-Path $scratchDir "${LogPrefix}_seat${Seat}_out.log"
$errLog = Join-Path $scratchDir "${LogPrefix}_seat${Seat}_err.log"
"LIVE-SEAT start seat=$Seat port=$Port peer=$Peer target=${TargetFrames}f delay=$FrameDelay timeout=${ConnectTimeoutMs}ms exe=$exe"
$p = Start-Process -FilePath $exe -ArgumentList "`"$elf`"" -WorkingDirectory $root -RedirectStandardOutput $outLog -RedirectStandardError $errLog -PassThru -NoNewWindow
# Overall wait bound: connect timeout + a generous run window. WaitForExit returns
# as soon as the process exits, so this is only an upper safety net.
$overallMs = $ConnectTimeoutMs + 600000
$exited = $p.WaitForExit($overallMs)
if (-not $exited) {
    "LIVE-SEAT RESULT: timeout seat=$Seat still-running after ${overallMs}ms"
    exit 2
}
"LIVE-SEAT RESULT: seat=$Seat exit=$($p.ExitCode)"
function Show-LogLines {
    param([string]$Path)
    if (Test-Path -LiteralPath $Path) {
        Select-String -Path $Path -Pattern "\[ggpo:timing\]|\[ggpo:event\]|rc=|advanceOneFrame failed|not found in state|delta chain gap|no full base|waitForPeerSync|peer sync failed|connection gate|session started|Checksum" | ForEach-Object { $_.Line }
    }
}
"--- seat $Seat stderr (timing/events) ---"
Show-LogLines $errLog
if ($p.ExitCode -ne 0) { exit 1 }
exit 0