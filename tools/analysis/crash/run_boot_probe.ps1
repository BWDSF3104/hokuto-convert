param(
    [string]$Root = ".",
    [string]$BuildDir = "scratch/build/PS2Recomp_release_pdb",
    [string]$Elf = "scratch/extracted/SLPM_666.60",
    [ValidateSet("log", "before-initialize", "after-initialize", "after-loadelf", "before-run", "after-run")]
    [string]$Probe = "before-run",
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

$env:PS2X_BOOT_PROBE = $Probe
$env:PS2X_STATE_HASH = $StateHash
$env:PS2X_CALLBACK_STACK_DIAG = "1"
$env:PS2X_PERF_LOG = "1"
$env:PS2X_GS_STATS = "1"
$env:PS2X_R004_DIAG_STOP = "1"
$env:PS2X_GUEST_HEAP_GUARD = $HeapGuard

Write-Host "probe=$Probe exe=$exePath elf=$elfPath"
& $exePath $elfPath
Write-Host "exit=$LASTEXITCODE"
exit $LASTEXITCODE
