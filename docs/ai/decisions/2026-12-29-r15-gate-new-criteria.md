# r15 gate 判定（新基準・2026-12-29）

**Date**: 2026-12-29
**新基準**（ユーザー決定）: depth 7 bracket + depth>=4 充足。`GGPO_MAX_PREDICTION_FRAMES (8)` の構造的上限で depth は最大 7。予測上限は変更しない。

## 機械照合の更新

- `tools/run/visual_gate_check.ps1` の depth 条件を `@(4, 8)` → `@(4, 7)` に変更。`test_visual_gate_depth_conditions.ps1` と `test_visual_gate_check.ps1` の fixture を depth 7 に更新し、PASS を確認した。
- 旧 depth 8 条件が残る箇所は `tools/run/tests/` の 2 ファイルのみで、どちらも更新済み。

## r15 判定

- evidence: `evidence/hist_current_ggpo_livegen_114_r15_p2p_capture/`（seat1/seat2 各 207 PNG・contact_sheet 7,238,637 bytes）。
- exe: `scratch/build/checkpoint_ea776c29/ps2EntryRunner.exe`（SHA256 `703AD9AB073B3C8E5451E1202E78F9DC9CEDB109077B1D5804F0D8A7A975A0B5`・commit `ea776c29`）。
- シナリオ: VS2P・StateLoadAt 4200・`asset_vs2p_charselect_p2.bin`・target 14000・FrameDelay 8・P1/P2 入力ハッシュ一致。
- depth 条件: `depth4-strict-bracket` PASS・`depth7-strict-bracket` PASS（seat2 の depth 7 rollback 5 件・loaded と lastSaved の capture 全揃い）。
- 全体 verdict: **FAIL**。理由は depth 条件ではなく、(1) `seat1-rollback-log`（seat1 は rollback 0 件・ローカル seat の性質）、(2) `capture-points-rollback-bracket`（[6501,6701] の固定ウィンドウで、P2P の rollback は 8300-8500 密集範囲にある）。どちらも新基準の対象外。
- gate は全体 PASS しなかったため、タグは付けない。既定化・性能主張更新は行わない。
