# 高速化計画の材料整理（2026-12-28）

**Date**: 2026-12-28
**状態**: 材料整理のみ。実装・既定化・性能主張更新は行わない。

## 現状の数値（実測）

- 60fps 予算: 16.67ms/フレーム。
- load p50（既定条件・OFF）: seat1 3,817 µs・seat2 3,931 µs。ON は 4,627/4,903 µs（遅い）。
- step p50: 約 7,641 µs（seat1/seat2）。save p50: 約 2,454 µs。
- hot-cluster top-2 exclusive: 約 27 µs/フレーム（400 µs ゲート不成立）。

## 判定済みの手（実施しない）

- load 削減（`PS2X_LOAD_DELTA_PAGES`）: 既定条件で ON が遅く、既定化しない（2026-12-28 測定）。
- generator pilot: exclusive share ゲート不成立で停止。

## 残る候補

| 候補 | 期待削減量 | 根拠 | リスク | 測定方法 |
|---|---|---|---|---|
| IOP restore 間隔計装 | 未測定 | 既存の未計測領域 | 低（診断のみ） | `PS2X_IOP_RESTORE_PROF` 診断で先行計装 |
| spu2.ram 省略 probe | 約 0.2ms/save | 既存推定（未実測） | IRQ 計装前提 | IRQ 計装付き probe で実測 |
| GS/DMA 削減 | クローズ済み | 過去判定 | - | - |

## 推奨順序（gate 通過後）

1. IOP restore 間隔計装（診断のみ・低リスク）。
2. spu2.ram 省略 probe（IRQ 計装前提）。
3. 測定結果に基づき本実装を判断する。
