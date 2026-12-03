# 長時間ジョブ投入時のターン保持禁止（その11）

**Date**: 2026-12-03  
**Status**: 採用

## 事象

2026-12-03 12:50:33 の `fps_v3_minimal_test_1` remote 投入で、`background_process` のツール実行が中継ラッパー `background_build_remote.ps1` の完了待ちになった。中継ラッパーは remote job の終端までポーリングするため、その turn 中に main 系統の並行作業、`bg-build-notify` 処理、msg-queue 受信が止まった。

## 判断

長時間ジョブの投入は「開始だけしてターンを手放す」形に限定する。ジョブ完了の取り込みは通知または status / 成果物から行う。

## 恒久運用

1. `.114` remote 中継ジョブ（`background_build_remote.ps1`）は、送信を開始したら turn を保持しない。
   - `background_process` の `start` で launch だけ行う。
   - `background_process` の `monitor` を長時間 remote job 投入に使わない。
   - `ready.pattern` などでジョブ終端を待たない。
   - ラッパーがジョブ終端までポーリングする設計であるため、tool 実行の中で完了を待たない。
2. local 長時間 build / run は `background_build.ps1 start` で開始し、`.status` と通知で完了を拾う。
3. 実行中の remote / local ジョブは、監視待ちが原因で turn を止めることがあっても、理由なく停止しない。
4. 完了取り込みの原則は local terminal `.status`、milestone status、`bg-build-notify`、remote run 完了ミラー、ntfy 通知。保険 wakeup は細かく置かず、通知未達に対する最大1本だけ。

## 影響

この決定は従来の「長時間ビルドは background で開始し監視で待機しない」正典と同じ方向だが、remote 中継ラッパー特有の完了待ちリスクを明示する。
