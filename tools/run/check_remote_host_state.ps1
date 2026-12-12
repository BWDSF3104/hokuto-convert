# check_remote_host_state.ps1 - .114 remote host PRE-RUN state check (CPU / recording / memory).
# Runs ON .114 (invoked via the SSH relay; see usage below). PURE ASCII SOURCE: Windows
# PowerShell 5.1 on .114 reads scripts as CP932, so non-ASCII literals fail to parse
# (same constraint noted in fw_ggpo_check_114_state.ps1). English comments only.
#
# Checks (one shot, locale-independent property-based queries):
#   1. CPU usage (%)  - two-sample delta of summed process CPU time over a short interval.
#                       Get-Process .CPU is a property (not a localized counter path), so this
#                       avoids the CP932 counter-name problem. Reported as avg % across cores.
#   2. Recording/encoding state - running processes matching $RecordingProcesses. Aligned with
#      the existing job-runner encoder gate (Test-EncoderActive: AmatsukazeCLI exact, x264*, x265*)
#      PLUS EDCB recording processes (EDCB*). Resident GUIs are deliberately EXCLUDED: AmatsukazeGUI
#      is always-on, so an Amatsukaze* wildcard would match it and FAIL forever (user correction
#      2026-12-12). A reservation that is ACTIVELY recording shows up here as a running process.
#      NOTE: scheduled-but-not-yet-running EDCB reservations are NOT inspected (EDCB schedule
#      format is app-specific); extend $RecordingProcesses or add a schedule probe if needed.
#   3. Free physical memory (MB) - Win32_OperatingSystem.FreePhysicalMemory (property-based).
#
# Verdict: state=FAIL if a recording/encoding process is active, OR cpu_pct > CpuThresholdPct,
#          OR free_mem_mb < MinFreeMemMB. Otherwise state=PASS.
#
# Usage (from .104, script path invocation - NOT inline code):
#   ssh -i C:\Users\fujim\.ssh\kilo_build_relay -o BatchMode=yes fujim@192.168.2.114 "powershell -NoProfile -ExecutionPolicy Bypass -File C:\Build\relay\check_remote_host_state.ps1"
# Deployed copy on .114: C:\Build\relay\check_remote_host_state.ps1
# Canonical copy in repo: tools/run/check_remote_host_state.ps1 (this file).
# Record the PASS/FAIL result in the run record before launching any .114 job.
param(
    [int]$CpuThresholdPct = 50,
    [int]$MinFreeMemMB = 2048,
    [int]$CpuSampleSeconds = 2,
    # Encoder processes (aligned with job-runner Test-EncoderActive: AmatsukazeCLI exact / x264* /
    # x265*) + EDCB recording (EDCB*). Resident GUIs are EXCLUDED on purpose (AmatsukazeGUI is
    # always-on; a wildcard would FAIL forever). Extend with actual recording process names if the
    # user's setup differs.
    [string[]]$RecordingProcesses = @('AmatsukazeCLI', 'x264*', 'x265*', 'EDCB*')
)
$ErrorActionPreference = "Continue"
[Console]::OutputEncoding = [Text.Encoding]::UTF8

# --- CPU usage: two-sample delta of summed process CPU seconds (locale-independent). ---
$procCount = 1
try {
    $np = [int]$env:NUMBER_OF_PROCESSORS
    if ($np -gt 0) { $procCount = $np }
} catch { }
function Get-SumCpuSeconds {
    $sum = 0.0
    foreach ($p in @(Get-Process -ErrorAction SilentlyContinue)) {
        if ($null -ne $p.CPU) { $sum += [double]$p.CPU }
    }
    return $sum
}
$cpuPct = -1
try {
    $sum1 = Get-SumCpuSeconds
    Start-Sleep -Seconds $CpuSampleSeconds
    $sum2 = Get-SumCpuSeconds
    $delta = $sum2 - $sum1
    if ($delta -lt 0) { $delta = 0 }
    $cpuPct = [int][Math]::Round((($delta / ([double]$CpuSampleSeconds * $procCount)) * 100.0), 0)
    if ($cpuPct -gt 100) { $cpuPct = 100 }
} catch { $cpuPct = -1 }

# --- Recording / encoding processes. ---
$recProcs = @()
try {
    $all = @(Get-Process -ErrorAction SilentlyContinue)
    foreach ($pat in $RecordingProcesses) {
        foreach ($p in @($all | Where-Object { $_.ProcessName -like $pat })) {
            $recProcs += ($p.ProcessName + "(pid=" + $p.Id + ")")
        }
    }
} catch { }
$recProcs = @($recProcs | Select-Object -Unique)
$recording = ($recProcs.Count -gt 0)

# --- Free physical memory (MB), locale-independent property. ---
$freeMemMB = -1
try {
    $os = Get-CimInstance -ClassName Win32_OperatingSystem -ErrorAction Stop
    $freeMemMB = [int]($os.FreePhysicalMemory / 1024)
} catch { $freeMemMB = -1 }

# --- Verdict. ---
$failReasons = @()
if ($recording) { $failReasons += ("recording-active:" + ($recProcs -join ',')) }
if ($cpuPct -ge 0 -and $cpuPct -gt $CpuThresholdPct) { $failReasons += ("cpu-high:" + $cpuPct + "%>" + $CpuThresholdPct + "%") }
if ($freeMemMB -ge 0 -and $freeMemMB -lt $MinFreeMemMB) { $failReasons += ("low-memory:" + $freeMemMB + "MB<" + $MinFreeMemMB + "MB") }
$state = "PASS"
if ($failReasons.Count -gt 0) { $state = "FAIL" }
if ($state -eq "PASS") { $verdict = "safe-to-launch-114-run" }
else { $verdict = "DELAY-OR-RUN-ON-104: " + ($failReasons -join ' | ') }

# --- Output (human-readable + machine-readable key=value). ---
"=== remote host state check (.114) ==="
("host=" + $env:COMPUTERNAME)
("checked_at=" + (Get-Date).ToString('o'))
("cpu_pct=" + $cpuPct + " threshold=" + $CpuThresholdPct + " sample_s=" + $CpuSampleSeconds)
("recording=" + $recording)
if ($recording) { ("recording_processes=" + ($recProcs -join ', ')) }
("free_mem_mb=" + $freeMemMB + " min=" + $MinFreeMemMB)
("state=" + $state)
if ($failReasons.Count -gt 0) { ("fail_reasons=" + ($failReasons -join ' | ')) }
("verdict=" + $verdict)