# frame32 修正の統合対象 diff（2026-12-28）

**Date**: 2026-12-28
**状態**: 整理のみ。統合自体は実施しない。

## 変更ファイル（1 件）

- `scratch/vendor_unified/PS2Recomp/ps2xRuntime/src/main.cpp`（harness 専用コード）
  - `rbLoad` の shortcut 条件から `!rbDelta ||` を除去（1 行）。
  - 効果: baseDiff 保存の slot も full base への連鎖再生（`loadStateBaseDiff`）に通る。
  - 変更行数: 1 行（条件式のみ）。検証済み: full `first_mismatch_frame=-1`、delta PASS。

## runtime 本体・generator・transform に触れていないことの確認

- `ps2_runtime.cpp`、`ps2_memory.cpp`、generator、transform への変更なし（本修正は `main.cpp` の harness ロジックのみ）。
- Snapshot 診断計装（`gs_pcsx2_backend.cpp`）は別途の診断コードで、本修正の統合対象には含めない。

## 統合時の確認（計画どおり）

- scratch → `vendor/new-ggpo` ミラー → コミット経路。scratch の未コミット改変を直接 mainline へコピーしない。
- 決定論ゲート（delta/full harness PASS）、表示確認（Release・同一シナリオ参照比較）、性能影響（load p50 変化）の分離確認。
