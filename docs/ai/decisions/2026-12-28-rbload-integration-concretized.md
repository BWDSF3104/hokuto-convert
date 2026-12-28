# rbLoad 修正の統合計画（具体化・2026-12-28）

**Date**: 2026-12-28
**状態**: 手順のみ。統合自体は実施しない。

## 確認結果

- `vendor/new-ggpo` の `main.cpp` には rb harness が存在しない（`rbLoad` / `rb-harness` の言及なし）。修正対象は harness 専用ツリー（`scratch/vendor_unified/PS2Recomp`）のみ。
- nested repo の commit `4d4b2b9`（`main.cpp` 1 行）で両モード確認済み（full `first_mismatch_frame=-1`、delta PASS）。

## 手順（具体化）

1. 適用先は harness 専用ツリー（nested repo）のみ。mainline（`vendor/new-ggpo`）への移植は不要（harness が存在しないため）。
2. nested repo の commit `4d4b2b9` を保持し、将来の harness 更新時に `rbLoad` の `!rbDelta` shortcut を復活させないこと。
3. 必要な確認: 決定論ゲート（delta/full 両モード harness PASS）・表示確認（Release・同一シナリオ参照比較）・性能影響（load p50 変化を分離測定）。いずれも既定 ON 判定とは分離する。

## 備考

- Snapshot 診断（同 commit の `gs_pcsx2_backend.cpp`）は統合対象外（診断用で捨てる候補）。
