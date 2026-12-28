# frame32 診断結果（2026-12-28）

**Date**: 2026-12-28
**Job**: `rb_harness_deltapages_full_diag`（buildExit=0・runExit=1・10:08:44 完了）。

## 結果

- frame 32 の再現は確認: `first_mismatch_frame=32`・`pass=false`・`load_failed=false`。delta モードの PASS と対比し、full モードの BaseDiff 本体不具合として確定（KI-20261228）。
- 診断計装（`PS2X_RB_HARNESS_DIAG`）は exe に含まれていませんでした: vendor-clean gate は HEAD e86cc0d で PASS したが、`PS2X_RB_HARNESS_DIAG` 文字列が exe に存在しない。unity ビルドキャッシュの陳腐化が疑い。診断ログによる restore 時／re-step 時分離は未実施。
- したがって原因候補（parity 汚染・union 意味ずれ・remainder・fallback）は未確定のまま。full モード修正までは `PS2X_LOAD_DELTA_PAGES` の既定化・full モード性能主張を停止する。
