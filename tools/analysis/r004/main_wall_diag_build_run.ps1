param([string]$DumpDir = 'scratch/r032_wall_diag')
# Wall diagnostic runner (task 2026-12-05-main-wall-sema-pump-scheduler-diag, user-approved 2026-12-05):
# incremental build (ninja dev LTO OFF), then GPU fullenv capture run with PS2X_WALL_DIAG=1
# (Plan A callsite diag at 0x1e1a70 + Plan B sema9 signal-caller diag). Observation only.
& "tools/analysis/r004/ninja_main_dev_noltcg.ps1" -Mode build
if ($LASTEXITCODE -ne 0) {
    Write-Output "wall_diag: build failed exit=$LASTEXITCODE"
    exit $LASTEXITCODE
}
$env:PS2X_WALL_DIAG = '1'
& "tools/analysis/r004/main_run_capture_fullenv.ps1" -DumpDir $DumpDir
exit $LASTEXITCODE