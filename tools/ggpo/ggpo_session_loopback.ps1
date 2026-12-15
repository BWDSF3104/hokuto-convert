param(
    [int]$TargetFrames = 200,
    [string]$ExeRel = "scratch\build\PS2Recomp_ggpo_ninja\ps2xRuntime\ps2EntryRunner.exe",
    [string]$ElfRel = "scratch\extracted\SLPM_666.60",
    [int]$FrameDelay = 2,
    [switch]$DebugHash,
    [switch]$SeatLog,
    [int]$SeatStaggerSeconds = 0
)
# ggpo_session_loopback.ps1 — GGPO session loopback (2-process) measurement harness
# for the .114 relay (2026-12-10, user decision: clean-environment 60fps run).
#
# Follows the local docs/ai/tmp/ggpo_save_breakdown.ps1 (3.1.4 lineage):
#   loopback 2 seats (seat1 bit0/period10 + seat2 bit1/period15), delta save ON
#   by default (PS2X_GGPO_DELTA unset = ON since iso11 2026-12-11; =0 opts out to
#   full save), frame_delay=2,
#   prints the [ggpo:timing] breakdown + barrier/event lines to stdout (relay run.log).
#
# The build is done by the relay profile (configureCommand/buildCommand); this
# script never builds. M1: exe runs from its build directory with GGPO.dll staged
# beside it (POST_BUILD). M9: seat log names (ggpo_loopback_*) differ from the job
# slug. Windows PowerShell 5.1 compatible (no pwsh on .114); comments in English
# per the global code-comment rule.
$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
Set-Location -LiteralPath $root
$exe = Join-Path $root $ExeRel
$elf = Join-Path $root $ElfRel
$exeDir = Split-Path -Parent $exe
if (-not (Test-Path -LiteralPath $exe)) { throw "exe not found: $exe" }
if (-not (Test-Path -LiteralPath (Join-Path $exeDir "GGPO.dll"))) { throw "GGPO.dll not found next to exe: $exeDir" }
if (-not (Test-Path -LiteralPath $elf)) { throw "elf not found: $elf" }
$scratchDir = Join-Path $root "scratch"
if (-not (Test-Path -LiteralPath $scratchDir)) {
    New-Item -ItemType Directory -Path $scratchDir -Force | Out-Null
}

# Session environment: delta save ON by default (PS2X_GGPO_DELTA unset = ON since
# iso11 2026-12-11; =0 opts out to full save), debug/logging OFF by default (clean
# measurement); deterministic scheduler + no heap guard (harness canon, same as the
# local ggpo_save_breakdown.ps1).
$env:PS2X_GGPO_MODE = "session"
$env:PS2X_SCHED_DETERMINISTIC = "1"
$env:PS2X_GUEST_HEAP_GUARD = "0"
$env:PS2X_GGPO_FRAME_DELAY = "$FrameDelay"
$env:PS2X_GGPO_TARGET_FRAMES = "$TargetFrames"
$env:PS2X_GGPO_CONNECT_TIMEOUT_MS = "30000"
$env:PS2X_GGPO_TEST_INPUT = "0xFFFF"
if ($DebugHash) { $env:PS2X_GGPO_DEBUG = "1" }
if ($SeatLog) { $env:PS2X_GGPO_SEAT_LOG = "1" }

function Start-Seat {
    param([int]$Seat, [int]$Port, [string]$Peer, [int]$Bit, [int]$Period, [string]$OutLog, [string]$ErrLog)
    $env:PS2X_GGPO_SEAT = "$Seat"
    $env:PS2X_GGPO_PORT = "$Port"
    $env:PS2X_GGPO_PEER = $Peer
    $env:PS2X_GGPO_TEST_INPUT_BIT = "$Bit"
    $env:PS2X_GGPO_TEST_INPUT_PERIOD = "$Period"
    Start-Process -FilePath $exe -ArgumentList "`"$elf`"" -WorkingDirectory $root -RedirectStandardOutput $OutLog -RedirectStandardError $ErrLog -PassThru -NoNewWindow
}

$aOut = Join-Path $scratchDir "ggpo_loopback_a_out.log"
$aErr = Join-Path $scratchDir "ggpo_loopback_a_err.log"
$bOut = Join-Path $scratchDir "ggpo_loopback_b_out.log"
$bErr = Join-Path $scratchDir "ggpo_loopback_b_err.log"
$seatAStartAt = Get-Date
$a = Start-Seat -Seat 1 -Port 25500 -Peer "127.0.0.1:25501" -Bit 0 -Period 10 -OutLog $aOut -ErrLog $aErr

# Seat-startup stagger (KI sync-race diagnostic, user-authorized 2026-12-10): when
# SeatStaggerSeconds > 0, wait until seat A logs "connection gate: waiting for peer
# sync" (port bound + peer-sync wait entered) AND at least SeatStaggerSeconds have
# elapsed since seat A started, then launch seat B. This separates the two seats'
# P2P connection initiation to test the glare/race hypothesis. Run 1 used a
# gate-only wait (effective ~1-2s separation) and still failed one-way (seat B sync,
# seat A timeout); run 2 enforces a minimum separation. Default 0 keeps the canonical
# no-stagger behavior unchanged.
if ($SeatStaggerSeconds -gt 0)
{
    "STAGGER: seat A started; waiting for connection-gate + ${SeatStaggerSeconds}s min separation"
    $gateDeadline = (Get-Date).AddSeconds($SeatStaggerSeconds)
    $staggerReady = $false
    while ((Get-Date) -lt $gateDeadline)
    {
        if ((Test-Path -LiteralPath $aErr) -and
            (Select-String -Path $aErr -Pattern "connection gate: waiting for peer sync" -Quiet))
        {
            $staggerReady = $true
            break
        }
        Start-Sleep -Milliseconds 500
    }
    $elapsedSinceA = [int]((Get-Date) - $seatAStartAt).TotalSeconds
    if ($elapsedSinceA -lt $SeatStaggerSeconds)
    {
        $sleepFor = $SeatStaggerSeconds - $elapsedSinceA
        "STAGGER: gate ready=$staggerReady at ${elapsedSinceA}s; sleeping ${sleepFor}s to reach ${SeatStaggerSeconds}s separation"
        Start-Sleep -Seconds $sleepFor
    }
    else
    {
        "STAGGER: gate ready=$staggerReady at ${elapsedSinceA}s; separation already >= ${SeatStaggerSeconds}s"
    }
    "STAGGER: starting seat B"
}

$b = Start-Seat -Seat 2 -Port 25501 -Peer "127.0.0.1:25500" -Bit 1 -Period 15 -OutLog $bOut -ErrLog $bErr

$exitedA = $a.WaitForExit(300000)
$exitedB = $b.WaitForExit(300000)
if (-not $exitedA -or -not $exitedB) {
    "LOOPBACK RESULT: timeout A-exited=$exitedA B-exited=$exitedB"
    exit 2
}
"LOOPBACK($TargetFrames f): A exit=$($a.ExitCode) B exit=$($b.ExitCode)"

function Show-LogLines {
    param([string]$Path, [string]$Label)
    "--- $Label ---"
    if (Test-Path -LiteralPath $Path) {
        Select-String -Path $Path -Pattern "\[ggpo:timing\]|\[ggpo:event\]|rc=|advanceOneFrame failed|not found in state|delta chain gap|no full base" | ForEach-Object { $_.Line }
    }
}
Show-LogLines $aErr "A stderr (timing/events)"
Show-LogLines $bErr "B stderr (timing/events)"

if ($a.ExitCode -ne 0 -or $b.ExitCode -ne 0) { exit 1 }
exit 0
