# frame32 修正の checkpoint exe への影響（2026-12-29）

**Date**: 2026-12-29

## 確認結果

- 修正は `ps2xRuntime/src/main.cpp` の rb-harness の 1 行変更（`if (!rbDelta || ...)` → `if (!slot->state.rdramDeltaEncoded && !slot->state.rdramBaseDiffEncoded)`）。nested repo commit `4d4b2b9`。
- `ps2_runtime.cpp` の `loadStateBaseDiff` は既存実装で、修正は harness の load 経路のみ。game exe の挙動には影響しない。
- checkpoint exe（`ea776c29`・SHA256 `703AD9AB...`）は修正より前だが、harness のみのため checkpoint 再ビルドは不要。

## 統合可否と残条件

- 統合可否: `vendor/new-ggpo` には rb harness がないため vendor 対応は不要。統合自体は実施しない。
- 残条件: なし（full/delta 両モード再検証済み・`528910a1`）。同期方向は scratch → vendor/new-ggpo（マイルストーン時）だが本修正は同期対象外。
