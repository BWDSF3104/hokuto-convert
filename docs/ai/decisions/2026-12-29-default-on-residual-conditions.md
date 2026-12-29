# 既定化・性能主張更新の残条件（2026-12-29・実施しない）

**Date**: 2026-12-29

## 現状

- gate PASS（タグ `gate-pass-20261229-vs2p-depth7`・commit `2e005ded`）は表示・rollback bracket・depth 7/>=4 の証跡であり、性能主張や既定化の根拠ではない。
- 既定化・性能主張更新は行わない（ユーザー指示）。以下は残条件の整理のみ。

## PS2X_LOAD_DELTA_PAGES の既定化に必要な残条件

1. 既定条件（BASE_INTERVAL 10・dirty_pages 実測）で ON/OFF を同一シナリオで測定し、load p50/p95 で ON が OFF を上回ること（現状 ON は遅い: seat1 4627/7894 vs OFF 3817/5620 µs）。100µs 改善基準は未達。
2. baseDiffLoad の適用率が実測で十分なこと（現状 load の約半分・seat1 load n=0 の run も存在）。
3. 決定論ゲート（rb-harness full/delta 両モード PASS）を既定条件で再確認すること。
4. 既定化は都度ユーザー判断。

## 性能主張更新に必要な残条件

1. saveState p50/p95 の改善を同一シナリオ・同一 exe で測定し、100µs 基準を満たすこと（現状 IOP restore・spu2.ram skip・dirty コピー削減はいずれも未達）。
2. 冗長率 74% 以上が確認され、値変化判定実装で saveState p50/p95 が 100µs 改善すること（測定中）。
3. dev 黒化の修正方式（yield 保護 vs checkpoint 粒度）は判断事項で未実施。性能測定は Release LTCG exe で行う。

## frame32 修正の統合に必要な残条件

- harness 1 行変更・checkpoint 影響なし・統合条件整理済み。統合は行わない（ユーザー指示）。
