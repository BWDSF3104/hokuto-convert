# frame32 修正の統合計画（全項目・2026-12-28）

**Date**: 2026-12-28
**状態**: 計画のみ。統合自体は実施しない。

## 統合対象 diff

- nested repo `scratch/vendor_unified/PS2Recomp` commit `4d4b2b9` の `ps2xRuntime/src/main.cpp` 1 行:
  - `if (!rbDelta || (!slot->state.rdramDeltaEncoded && !slot->state.rdramBaseDiffEncoded))` → `if (!slot->state.rdramDeltaEncoded && !slot->state.rdramBaseDiffEncoded)`
  - 効果: baseDiff 保存の slot も full base への連鎖再生（`loadStateBaseDiff`）に通る。

## vendor 側対応箇所

- `vendor/new-ggpo` の `main.cpp` には rb harness が存在しない（`rbLoad` / `rb-harness` の言及なし）。
- 適用先は harness 専用ツリー（nested repo）のみ。mainline への移植は不要。

## 適用順序

1. nested repo の commit `4d4b2b9` を保持する（既にコミット済み）。
2. 将来の harness 更新時に `!rbDelta` shortcut を復活させないこと。
3. Snapshot 診断（同 commit の `gs_pcsx2_backend.cpp`）は統合対象外。

## 分離確認項目

- 決定論: delta/full 両モード harness PASS（`first_mismatch_frame=-1`）。
- 表示: Release exe・同一シナリオ参照比較（VS2P・StateLoadAt 4200）。
- 性能: load p50 の変化を分離測定。既定 ON 判定とは分離する。

## 失敗時の戻し方

- nested repo で `git revert 4d4b2b9`（main.cpp のみ）で戻す。runtime 本体への影響はない。
