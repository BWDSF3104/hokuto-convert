param(
    [string]$DumpDir = 'scratch/r038_main_wall_progress_long_1',
    [string]$TargetVblank = '1000000'
)
# 壁の先ゲーム進行品質調査 run（task 2026-12-05-main-wall-sema-pump-scheduler-diag §12・ユーザー承認 2026-12-05 11:40 UTC）。
# graceful handling 有効の現行構成（exe 2026-12-05 18:55:50 / 56,801,792 bytes・r035/r036/r037 と同一）で:
#   ninja 増分ビルド（no-op 想定・構成確認）→ 正典 GPU fullenv 採取（tools/analysis/r004/main_run_capture_fullenv.ps1）
#   + PS2X_R013_TARGET_VBLANK=<TargetVblank>（壁 0x1e1a70 @ vblank≈98404 の先への長尺 run 上限）。
# run と観測のみ・実装変更なし。stall 検測（PS2X_R013_STALL_DUMP=1・20 サンプル無進捗）は安全網として機能する。
# 0x1e1a70 の静的登録は行わない（KI-20261204-25・graceful runtime handling が検証済み回避策）。
& "tools/analysis/r004/ninja_main_dev_noltcg.ps1" -Mode build
if ($LASTEXITCODE -ne 0) {
    Write-Output "wall_progress: build failed exit=$LASTEXITCODE"
    exit $LASTEXITCODE
}
$env:PS2X_R013_TARGET_VBLANK = $TargetVblank
& "tools/analysis/r004/main_run_capture_fullenv.ps1" -DumpDir $DumpDir
exit $LASTEXITCODE