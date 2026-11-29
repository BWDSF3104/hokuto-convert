param(
    [string]$Root = ".",
    [string]$BuildDir = "scratch/build/PS2Recomp_release_pdb",
    [string]$Elf = "scratch/extracted/SLPM_666.60",
    [string]$Slug = "boot_probe_phases_diag64",
    [string[]]$Phases = @("before-initialize", "after-initialize", "after-loadelf", "before-run")
)

$ErrorActionPreference = "Continue"
$rootPath = (Resolve-Path -LiteralPath $Root).Path

foreach ($phase in $Phases) {
    $logName = "scratch/${Slug}_${phase}.txt"
    Write-Host "phase=$phase log=$logName"
    pwsh -NoProfile -File tools/analysis/crash/run_boot_probe.ps1 -Root $rootPath -BuildDir $BuildDir -Elf $Elf -Probe $phase *> $logName
    Write-Host "phase=$phase exit=$LASTEXITCODE log=$logName"
    if ($LASTEXITCODE -ne 0) {
        exit $LASTEXITCODE
    }
}

exit 0
