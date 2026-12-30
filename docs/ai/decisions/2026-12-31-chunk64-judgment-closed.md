# コピー量削減（部分チャンク）判定（2026-12-31・基準未達で閉止）

**Date**: 2026-12-31

## 測定（同一シナリオ・同一 exe・計装混入なし）

- exe: dev `PS2Recomp_unified_dev_noltcg_ninja`（chunk64 ビルド、2026-12-30 11:46:08 JST）。
- 条件: VS2P 標準形（StateLoadAt 4200）、FrameDelay 8、TargetFrames 14000、loopback 2 seat、`PS2X_SAVE_PROFILE=1` のみ。
- ON（`PS2X_DIRTY_CHUNK_64=1`）: seat1 saveState p50/p95 = 196/572 µs、dirty_avg_us=126、load n=11。seat2 p50/p95 = 197/602 µs、dirty_avg_us=130、load n=19。
- OFF: seat1 saveState p50/p95 = 190/391 µs、dirty_avg_us=106、load n=67。seat2 p50/p95 = 196/410 µs、dirty_avg_us=106、load n=31。

## 判定: 基準未達で閉止

- p50 は同等、p95 は ON が約 180〜190µs 悪化。dirty 平均も ON が 20〜24µs 遅い。100µs 改善基準を満たさない。
- 原因候補: chunk bitmap の全走査（524,288 エントリ）が page bitmap（8,192 エントリ）より重い。性能不足・リソース競合とは認定しない（実測の差のみ）。
- 決定論: 両 arm とも load n>0 で rollback 復元あり。sanity fallback は発火記録なし。

## 並列化との設計比較

- 並列化は設計比較までとし実装しない。dirty コピーは append が直列化する構造で、並列化の効果は未確定。
- 既定化・性能主張更新は行わない（判断1）。
