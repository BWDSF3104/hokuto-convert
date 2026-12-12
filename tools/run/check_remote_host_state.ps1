# check_remote_host_state.ps1 - .114 remote host PRE-RUN state check (CPU / recording / memory
# / upcoming-recording reservation). Runs ON .114 (invoked via the SSH relay; see usage below).
# PURE ASCII SOURCE: Windows PowerShell 5.1 on .114 reads scripts as CP932, so non-ASCII literals
# fail to parse (same constraint as fw_ggpo_check_114_state.ps1). English comments only.
#
# Checks (one shot, locale-independent property-based queries):
#   1. CPU usage (%) - two-sample delta of summed process CPU time over a short interval.
#      Get-Process .CPU is a property (not a localized counter path) -> avoids CP932 counters.
#   2. Recording/encoding processes - running processes matching $RecordingProcesses.
#      Targets (real, identified from .114 install on 2026-12-12, NOT guessed):
#        - EpgDataCap_Bon : the EDCB (EpgDataCap_Bon) recording engine. EpgTimer LAUNCHES this
#          during reserved recording / EPG capture (per Readme_EpgDataCap_Bon.txt). This is the
#          "recording software EpgTimer invokes". Resident scheduler EpgTimer.exe / EpgTimerSrv.exe
#          are deliberately EXCLUDED (always-on; user: judge by the invoked recorder, not the
#          resident scheduler). Resident GUI AmatsukazeGUI also EXCLUDED (always-on -> FAIL forever).
#        - AmatsukazeCLI / x264* / x265* : encoder processes, aligned with the existing job-runner
#          gate (Test-EncoderActive). x265* also covers the post-recording x265 encode bat.
#   3. Free physical memory (MB) - Win32_OperatingSystem.FreePhysicalMemory (property-based).
#   4. Upcoming recording (reservation) - parse the EDCB Reserve.txt (tab-delimited, CP932:
#      field[0]=start date yyyy/MM/dd, field[1]=start time HH:mm:ss). Find the earliest FUTURE
#      reservation; if it starts within ReserveWarnMinutes -> FAIL (recording imminent). Install
#      dir (non-ASCII name) is derived from the RUNNING EpgTimer process, never hardcoded.
#
# Verdict: state=FAIL if a recording/encoding process is active, OR a recording starts within
#          ReserveWarnMinutes, OR cpu_pct > CpuThresholdPct, OR free_mem_mb < MinFreeMemMB.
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
    [int]$ReserveWarnMinutes = 30,
    [string]$ReservePath = "",   # empty = auto-derive from the running EpgTimer process
    [string[]]$RecordingProcesses = @('EpgDataCap_Bon', 'AmatsukazeCLI', 'x264*', 'x265*')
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

# --- Upcoming recording (reservation) check. ---
# Derive the EDCB install dir from the RUNNING EpgTimer process (non-ASCII name never hardcoded),
# then parse Setting\Reserve.txt (tab-delimited, CP932). field[0]=start date, field[1]=start time.
$nextReserve = $null
$nextReserveMin = -1
$reserveFile = ""
$reserveNote = ""
if ($ReservePath -and (Test-Path -LiteralPath $ReservePath)) {
    $reserveFile = $ReservePath
}
else {
    $et = @(Get-Process -Name 'EpgTimer' -ErrorAction SilentlyContinue)
    if ($et.Count -gt 0 -and $et[0].Path) {
        $installDir = Split-Path -Parent $et[0].Path
        $rp = Join-Path $installDir "Setting\Reserve.txt"
        if (Test-Path -LiteralPath $rp) { $reserveFile = $rp }
        else { $reserveNote = "Reserve.txt-not-found-under-install" }
    }
    else { $reserveNote = "EpgTimer-process-not-running-cannot-derive-install" }
}
if ($reserveFile) {
    try {
        $sjis = [System.Text.Encoding]::GetEncoding(932)
        $inv = [System.Globalization.CultureInfo]::InvariantCulture
        $now = Get-Date
        foreach ($line in [System.IO.File]::ReadAllLines($reserveFile, $sjis)) {
            if ([string]::IsNullOrWhiteSpace($line)) { continue }
            $f = $line -split "`t"
            if ($f.Count -lt 2) { continue }
            $s = $f[0].Trim() + " " + $f[1].Trim()
            # ParseExact (throws on bad input) + try/catch: PowerShell cannot resolve the
            # 4-arg TryParseExact(string,string,IFormatProvider,out DateTime) overload reliably.
            try {
                $dt = [datetime]::ParseExact($s, "yyyy/MM/dd HH:mm:ss", $inv)
                if ($dt -gt $now -and ($null -eq $nextReserve -or $dt -lt $nextReserve)) { $nextReserve = $dt }
            }
            catch { }
        }
        if ($nextReserve) { $nextReserveMin = [int][Math]::Round(($nextReserve - $now).TotalMinutes, 0) }
    }
    catch { $reserveNote = "reserve-parse-error:" + $_.Exception.Message }
}
$reserveSoon = ($nextReserveMin -ge 0 -and $nextReserveMin -le $ReserveWarnMinutes)

# --- Verdict. ---
$failReasons = @()
if ($recording) { $failReasons += ("recording-active:" + ($recProcs -join ',')) }
if ($reserveSoon) { $failReasons += ("recording-starts-within-" + $ReserveWarnMinutes + "min:" + $nextReserveMin + "min") }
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
if ($nextReserve) { ("next_recording=" + $nextReserve.ToString('yyyy/MM/dd HH:mm:ss')) } else { ("next_recording=none") }
("next_recording_in_min=" + $nextReserveMin)
("reserve_warn_min=" + $ReserveWarnMinutes + " within=" + $reserveSoon)
if ($reserveFile) { ("reserve_file=" + $reserveFile) }
if ($reserveNote) { ("reserve_note=" + $reserveNote) }
("state=" + $state)
if ($failReasons.Count -gt 0) { ("fail_reasons=" + ($failReasons -join ' | ')) }
("verdict=" + $verdict)