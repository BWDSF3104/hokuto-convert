# guest 側最適化依存分岐の絞り込み（2026-12-28）

**Date**: 2026-12-28

## 読解結果

- GIF 送信の呼び出し元は DMA チャネル開始（`ps2_memory.cpp:1555-1593`）と `processPendingTransfers`（`ps2_memory.cpp:2262`）。runtime 側のゲートは全て無条件で、時間ゲートがない。
- native packed chain は `pcsx2gs::active()` のとき即 return（`ps2_memory.cpp:2856`）。pcsx2gs 使用時は pending 経路のみ。
- guest 側の分岐は recompiled guest コード（runner_sources／generated）側に残る。DMA チャネル開始自体は guest が `chcr` を書いたときに発火する。

## 候補（推測・根拠付き）

1. **guest pacing（推測）**: `EeScheduler::processDueDeadlines` の決定論分岐で、guest の vblank/GIF 開始が host 速度に依存する。dev（低速）では描画をスキップする。決定論 OFF では step() precondition で実行できないため直接検証は未実施。
2. **最適化依存の guest 分岐（推測）**: recompiled guest コードの浮動小数演算・分岐が最適化で変わり、GIF 送信量が崩れる。LTCG 単独で解消する事実と整合する。

## 計装

- `PS2X_SPU2_VSYNC_PROF`（既定 OFF、nested repo commit `8d95854`）: step() 末尾で frame／vsyncTick を出力し、dev と LTCG 付きで vsync 進行を比較できる。
