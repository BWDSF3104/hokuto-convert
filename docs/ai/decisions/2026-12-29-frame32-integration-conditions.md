# frame32 修正の統合条件と手順（2026-12-29・実施しない）

**Date**: 2026-12-29

## 修正の内容

- `ps2xRuntime/src/main.cpp` の rb-harness の `rbLoad` が、delta/baseDiff 状態でも plain `loadState` を呼ばないよう、`if (!rbDelta || ...)` → `if (!slot->state.rdramDeltaEncoded && !slot->state.rdramBaseDiffEncoded)` に変更（nested repo commit `4d4b2b9`）。
- `ps2_runtime.cpp` の `loadStateBaseDiff` は既存実装。修正は harness の load 経路のみ。

## 統合条件

- [x] full / delta 両モード再検証済み（`first_mismatch_frame=-1`・`528910a1`）。
- [x] checkpoint exe（`ea776c29`）への影響なし（harness のみ・`2026-12-29-frame32-checkpoint-impact.md`）。
- [x] `vendor/new-ggpo` には rb harness がないため vendor 対応は不要。
- [ ] 同期方向は scratch → vendor/new-ggpo（マイルストーン時）。本修正は同期対象外。

## 手順（実施しない）

1. nested repo の `main.cpp` 修正を維持（commit `4d4b2b9`）。
2. vendor/new-ggpo への反映は不要（harness が存在しない）。
3. checkpoint exe の再ビルドは不要。
4. 統合判断はユーザー判断（既定化・mainline 統合は実施しない）。
