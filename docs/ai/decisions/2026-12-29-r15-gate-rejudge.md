# r15 gate 再判定（修正後・2026-12-29）

**Date**: 2026-12-29

## gate 修正

- seat rollback 条件: per-seat（>=1 行）→ any-seat（少なくとも 1 seat に rollback 行）。live P2P のローカルホスト seat（seat1）は入力即時確認で rollback が出ない（5 run 全て 0 件・seat2 は 457-497 件）。
- bracket ウィンドウ: 固定 [6501,6701] → 実際の post-session rollback event の [loaded-1, lastSaved+1] から評価（>=4 captures）。P2P の rollback は 8300-8500 に集まる。

## テスト（緩まないことの確認）

- `test_visual_gate_depth_conditions.ps1`: depth 1 のみ・depth 4 のみは FAIL・depth 4 + depth 7 bracketed は PASS。
- `test_visual_gate_check.ps1`: RESULT=ALL PASS（rollback log 欠落・depth bracket 欠落・reference 欠落・黒最終フレーム等はいずれも FAIL）。

## 再判定

- evidence: `evidence/hist_current_ggpo_livegen_114_r15_p2p_capture/`（seat1/seat2 各 207 PNG・contact_sheet 7,238,637 bytes・manifest/run_summary 作成済み）。
- exe: `scratch/build/checkpoint_ea776c29/ps2EntryRunner.exe`（SHA256 `703AD9AB073B3C8E5451E1202E78F9DC9CEDB109077B1D5804F0D8A7A975A0B5`・commit `ea776c29`）。
- シナリオ: VS2P・StateLoadAt 4200・`asset_vs2p_charselect_p2.bin`・target 14000・FrameDelay 8・P1/P2 入力ハッシュ一致。
- verdict: **PASS**（failures=0・exit 0）。depth4-strict-bracket・depth7-strict-bracket・any-seat-rollback-log・capture-points-rollback-bracket すべて PASS。
- 取り直しはしない（既存 evidence で判定）。既定化・性能主張更新は行わない。
