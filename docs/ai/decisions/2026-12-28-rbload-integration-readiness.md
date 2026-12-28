# frame32 修正の統合準備確認（2026-12-28）

**Date**: 2026-12-28
**状態**: 準備確認のみ。統合自体は実施しない。

## 差分の切り出し

- nested repo commit `4d4b2b9` の `ps2xRuntime/src/main.cpp` 差分は 1 行のみ（`!rbDelta ||` の除去）。`git show 4d4b2b9 -- ps2xRuntime/src/main.cpp` で切り出せることを確認した。
- 同 commit の `gs_pcsx2_backend.cpp`（Snapshot 診断）は統合対象外。

## 適用先

- `vendor/new-ggpo` の `main.cpp` には rb harness が存在しないため、適用先は harness 専用ツリー（nested repo）のみ。

## 確認済みの材料

- 両モード PASS: full `first_mismatch_frame=-1`（dev exe・修正入り）、delta PASS（.114）。
- 影響範囲: harness 専用コード 1 行。runtime 本体・generator・transform への影響なし。
- リスク: 低（harness の load 経路のみ）。失敗時は nested repo で `git revert 4d4b2b9`（main.cpp のみ）で戻す。

## 分離確認項目

- 決定論: delta/full 両モード harness PASS。
- 表示: Release・同一シナリオ参照比較（VS2P）。
- 性能: load p50 の変化を分離測定。既定 ON 判定とは分離する。
