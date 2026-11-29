param(
    [string]$Root = ".",
    [string]$BuildDir = "scratch/build/PS2Recomp_release_pdb",
    [string]$Elf = "scratch/extracted/SLPM_666.60",
    [string]$Slug = "r011_component_pair",
    [ValidateSet("none", "generated", "register", "both")]
    [string]$CandidateMode = "none",
    [int]$RunCount = 2,
    [string]$StateHash = "100",
    [string]$HeapGuard = "0"
)

$ErrorActionPreference = "Stop"
$rootPath = (Resolve-Path -LiteralPath $Root).Path
$exePath = Join-Path (Join-Path $rootPath $BuildDir) "ps2xRuntime/Release/ps2EntryRunner.exe"
$elfPath = Join-Path $rootPath $Elf

if (-not (Test-Path -LiteralPath $exePath)) {
    Write-Host "EXE_MISSING=$exePath"
    exit 2
}

if (-not (Test-Path -LiteralPath $elfPath)) {
    Write-Host "ELF_MISSING=$elfPath"
    exit 2
}

& python tools/analysis/r004/r004_candidate_isolation_apply.py --root $rootPath --mode $CandidateMode --backup
if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

$logs = @()
for ($i = 1; $i -le $RunCount; $i++) {
    $env:PS2X_CALLBACK_STACK_DIAG = "1"
    $env:PS2X_PERF_LOG = "1"
    $env:PS2X_GS_STATS = "1"
    $env:PS2X_R004_DIAG_STOP = "1"
    $env:PS2X_STATE_HASH = $StateHash
    $env:PS2X_GUEST_HEAP_GUARD = $HeapGuard
    $env:PS2X_SCHED_DETERMINISTIC = "1"

    $log = Join-Path $rootPath "scratch/${Slug}_run${i}.log"
    $logs += $log
    Write-Host "run=$i exe=$exePath elf=$elfPath log=$log"
    & $exePath $elfPath *> $log
    Write-Host "run=$i exit=$LASTEXITCODE log=$log"
}

if ($RunCount -ge 2) {
    & python tools/analysis/r011_state_hash_compare.py $logs[0] $logs[1]
    exit $LASTEXITCODE
}

exit 0
