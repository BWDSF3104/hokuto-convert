param(
    [string]$Root = ".",
    [ValidateSet("crash", "review")] [string]$Side = "crash",
    [string]$Slug = "screen_obs",
    [string]$Elf = "scratch/extracted/SLPM_666.60",
    [switch]$EnableStateHash,
    [switch]$CollectMissingTargets,
    [switch]$NoAsyncGS
)

$ErrorActionPreference = "Stop"

$rootPath = (Resolve-Path -LiteralPath $Root).Path
$buildDir = if ($Side -eq "review") { "scratch/build/PS2Recomp_review" } else { "scratch/build/PS2Recomp" }
$exePath = Join-Path $rootPath (Join-Path $buildDir "ps2xRuntime/Release/ps2EntryRunner.exe")
$elfPath = Join-Path $rootPath $Elf

if (-not (Test-Path -LiteralPath $exePath)) {
    Write-Output "EXE_MISSING=$exePath"
    exit 2
}

if (-not (Test-Path -LiteralPath $elfPath)) {
    Write-Output "ELF_MISSING=$elfPath"
    exit 2
}

$existing = Get-Process -Name "ps2EntryRunner" -ErrorAction SilentlyContinue
if ($existing) {
    $pids = ($existing | ForEach-Object { $_.Id }) -join ","
    Write-Output "RUNNER_ALREADY_RUNNING=$pids"
    exit 3
}

$stamp = Get-Date -Format "yyyyMMdd-HHmmss"
$slug = "${Slug}_${stamp}"
$outPath = Join-Path $rootPath "scratch/screen_${slug}.out.log"
$errPath = Join-Path $rootPath "scratch/screen_${slug}.err.log"
$scratchDir = Join-Path $rootPath "scratch"
if (-not (Test-Path -LiteralPath $scratchDir)) {
    New-Item -ItemType Directory -Path $scratchDir -Force | Out-Null
}

$env:PS2X_CALLBACK_STACK_DIAG = "1"
$env:PS2X_GUEST_HEAP_GUARD = "0"
$env:PS2X_SCHED_DETERMINISTIC = "1"
Remove-Item Env:PS2X_R004_DIAG_STOP -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_STATE_HASH -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_PERF_LOG -ErrorAction SilentlyContinue
Remove-Item Env:PS2X_GS_STATS -ErrorAction SilentlyContinue

if ($CollectMissingTargets) {
    $env:PS2X_R004_DIAG_STOP = "1"
}
if ($EnableStateHash) {
    $env:PS2X_STATE_HASH = "100"
}
if ($NoAsyncGS) {
    $env:PS2X_GS_ASYNC = "0"
}

$proc = Start-Process -FilePath $exePath -ArgumentList @($elfPath) -WorkingDirectory $rootPath -PassThru -RedirectStandardOutput $outPath -RedirectStandardError $errPath
if ($null -eq $proc) {
    Write-Output "START_FAILED=true"
    exit 4
}

Write-Output "started=true"
Write-Output "side=$Side"
Write-Output "slug=$slug"
Write-Output "pid=$($proc.Id)"
Write-Output "exe=$exePath"
Write-Output "elf=$elfPath"
Write-Output "out_log=$outPath"
Write-Output "err_log=$errPath"
Write-Output "diagnostic_stop=$($env:PS2X_R004_DIAG_STOP)"
Write-Output "state_hash=$($env:PS2X_STATE_HASH)"
