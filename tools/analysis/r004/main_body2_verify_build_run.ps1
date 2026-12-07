param([string]$DumpDir = 'scratch/r035_main_body2_fullenv_1')
# Body 2 verification runner (task 2026-12-05-main-wall-sema-pump-scheduler-diag, approved 2026-12-05):
# incremental build (main tree scratch/vendor, ninja dev LTO OFF), then the canonical GPU fullenv
# capture run with PS2X_R013_TARGET_VBLANK=150000 added (bounds the run past the 0x1e1a70 wall
# point ~98500; stall env otherwise identical to r031/r032). Observation of graceful-return
# handling uses the always-on [missing-target:graceful-return] log (no extra env gate).
& "tools/analysis/r004/ninja_main_dev_noltcg.ps1" -Mode build
if ($LASTEXITCODE -ne 0) {
    Write-Output "body2_verify: build failed exit=$LASTEXITCODE"
    exit $LASTEXITCODE
}
$env:PS2X_R013_TARGET_VBLANK = '150000'
& "tools/analysis/r004/main_run_capture_fullenv.ps1" -DumpDir $DumpDir
exit $LASTEXITCODE