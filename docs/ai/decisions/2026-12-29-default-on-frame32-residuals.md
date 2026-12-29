# 既定化・性能主張・frame32 統合の残条件（2026-12-29・実施しない）

**Date**: 2026-12-29

## 何を既定化するか

- `PS2X_LOAD_DELTA_PAGES` の既定 ON（現状既定 OFF）。既定化は都度ユーザー判断。

## 残条件（既定化）

1. 既定条件（BASE_INTERVAL 10・dirty_pages 実測）で ON/OFF を同一シナリオで測定し、load p50/p95 で ON が OFF を上回ること（現状 ON は遅い: seat1 4627/7894 vs OFF 3817/5620 µs）。100µs 改善基準は未達。
2. baseDiffLoad の適用率が実測で十分なこと（現状 load の約半分）。
3. 決定論ゲート（rb-harness full/delta 両モード PASS）を既定条件で再確認すること。
4. 既定化は都度ユーザー判断。

## 性能主張更新の残条件

1. saveState p50/p95 の改善を同一シナリオ・同一 exe で測定し、100µs 基準を満たすこと（現状 IOP restore・spu2.ram skip・dirty コピー削減はいずれも未達）。
2. 冗長率 74% 以上が確認され、値変化判定実装で saveState p50/p95 が 100µs 改善すること（測定中）。
3. dev 黒化は yield 保護で修正済み（タグ `dev-yield-protect-20261229`）。性能測定は Release LTCG exe で行う。

## frame32 統合条件

- harness 1 行変更（`main.cpp` の rbLoad チェーン分岐）・checkpoint 影響なし・統合条件整理済み。統合は行わない（ユーザー指示）。
- 統合時の検証項目: rb-harness full/delta 両モード PASS・既定条件での表示正常・checkpoint 影響なしの再確認。
