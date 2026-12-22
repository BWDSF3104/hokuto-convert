# ロールバック回帰ゲート

インプロセス harness（ネットワーク・GGPO セッション非依存）が日常の回帰ゲート、GGPO 実セッション確認は節目のみ（task §6.113 以降）。

## 構成

- `run_rb_harness_114.ps1`（.114・judge exe）: `PS2X_RB_HARNESS=1` で ps2EntryRunner を駆動する。exit code が合否（0=合格）。
- `rollback_gate_114.ps1` / `analyze_rollback_gate.py`: GGPO 実セッションの 2 arm 比較（ref=frame delay 8 参照／forced=delay 0 強制 rollback）・checksum 全フレーム比較・depth 分布・burst 見積り。

## harness の仕組み

`PS2X_RB_HARNESS=1`（main.cpp・既定 OFF・`PS2X_SCHED_DETERMINISTIC=1` 必須）:

1. 参照パス: 戦闘スナップショット（`PS2X_RB_HARNESS_ASSET`）から決定的入力列で N フレーム進め、毎フレーム rdram FNV-1a ハッシュを記録。
2. ロールバックパス: アセットを再ロードし、save リング（delta チェーン既定・`PS2X_RB_HARNESS_DELTA=0` で full save）に毎フレーム保存しながら進む。エラー位置（`PS2X_RB_HARNESS_EVERY` 間隔）で P2 入力を反転して `depth` フレーム進め、直前のリング状態へ load → 正しい入力で再実行。ハッシュを参照と比較。
3. JSON レポート（`PS2X_RB_HARNESS_OUT`）: pass・first_mismatch_frame・depth 別の count/p50/p95/p99/max（load＋再実行の壁時計）。

## 合格条件

- exit 0（pass=true・`first_mismatch_frame=-1`・`load_failed=false`・全 depth にサンプルあり）。
- depth は `PS2X_RB_HARNESS_DEPTHS`（既定 `1,2,4,8`）すべてをカバーすること。
- 既定ON項目の env 切り戻し二分は本 harness でそのまま使える（env 変更のみで再実行）。

## 実行

```text
# .114（judge exe・relay profile rb-harness-114・Frames 1200・Delta 1）
pwsh -NoProfile -File "S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build.ps1" start rb_harness -Command "pwsh -NoProfile -File S:\Documents\Kilo_Commons\Common_Operations\scripts\background_build_remote.ps1 -Slug rb_harness_114 -Profile rb-harness-114 -Detached" -Workdir "S:\Documents\Kilo_Commons\HokutoConvert" -OutputDir scratch
```

dev exe での動作確認のみ: `docs/ai/tmp/run_rb_harness_local.ps1`（性能判定には使わない）。
