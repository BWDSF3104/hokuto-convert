# LTCG 単点切り分けと決定論 on/off テスト結果（2026-12-28）

**Date**: 2026-12-28

## LTCG 単点切り分け（結果）

- dev ツリーに `/GL` + `/LTCG` のみ適用したビルド（59,755,520 bytes・12:40:14）。同一シナリオ実行で vsyncs=1024 時点の `gif_bytes=158,462,656`＝Release と完全一致（dev は 168,784）。
- 描画分布: 描画 17/19、黒 2/19（f750, f2000）＝Release と完全一致。
- 結論: **LTCG 単独で提示欠陥は消える**。最適化フラグ群の中でも LTCG が決定的要因。

## 決定論 on/off テスト（実行不能）

- 決定論 OFF で実行すると `[step] deterministic scheduler mode required (PS2X_SCHED_DETERMINISTIC=1)` で frame=0 で失敗する。local play の `step()` は決定論モード前提のため、on/off 比較は env のみでは実施できない。
- 判定基準どおりの報告: テスト自体が成立しない（precondition）。pacing 分岐の効果は LTCG 結果で間接的に支持される（速度依存ではなく最適化由来）。
