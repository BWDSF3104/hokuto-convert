# dev 提示欠陥の機構絞り込み（2026-12-28）

**Date**: 2026-12-28

## 確定済みの事実

- LTCG 単独で `gif_bytes`（vsyncs=1024: 158,462,656）と描画分布（17/19）が Release と完全一致する。
- vsyncs=1024 で dev の `gif_bytes` は 168,784（Release の約 1/1000）。
- 提示ロジックと GS DLL は同一コード・同一 DLL。
- runtime 側の GIF 送信ゲート（`processPendingTransfers`、DMA チャネル開始、native packed chain）は全て無条件で、時間ゲートがない。

## 候補（根拠付き・断定しない）

1. **guest 側 pacing（候補・推測）**: `EeScheduler::processDueDeadlines` の決定論分岐（EE cycle 基準 vs `hostDeadline` 待ち）により、guest の GIF DMA 開始タイミングが host 速度に依存する。dev（低速）では描画をスキップする。決定論 OFF では step() precondition で実行できないため直接検証は未実施。
2. **最適化依存の guest 分岐（候補・推測）**: recompiled guest コードの浮動小数演算・分岐が最適化で変わり、GIF 送信量が崩れる。LTCG 単独で解消する事実と整合する。

## 扱い

- 断定できないものは候補として分ける。dev exe での表示判定は Release でのみ行う（既存方針）。
