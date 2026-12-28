# r15 gate 全体 FAIL 2 件の帰属切り分け（2026-12-29）

**Date**: 2026-12-29

## 1. seat1-rollback-log（条件不成立・gate 側の問題）

- 実測: live P2P の seat1 は r12 ref / r12 judge / r13 hold9 / r14 fd9 / r15 の全 5 run で rollback 0 件。seat2 は 457-497 件。
- seat1 はローカルホスト（.104・checkpoint exe）で、入力が即時確認されるため rollback が出ない。seat2（.114・リモート）側で遅延が起きる。seat 構成上の性質で、evidence の欠陥ではない。
- gate の `seat${seat}-rollback-log`（>=1 行）は loopback 前提で、P2P には適用できない。正しい条件は「少なくとも 1 seat に rollback 行がある」（既存の `any-seat-strict-bracket` と整合）。

## 2. capture-points-rollback-bracket（条件不成立・gate 側の問題）

- 固定ウィンドウ [6501, 6701] は r8 期の loopback で rollback が 6500-6700 に集まる前提。P2P では rollback は 8300-8500 に集まり、r15 はその範囲で密集 capture している。
- depth bracket チェック（実際の rollback event から評価）は両方 PASS。固定ウィンドウはシナリオ非依存の前提で、P2P には適用できない。正しい条件は max-depth event から bracket ウィンドウを導くこと。

## 判定

- 2 件とも条件不成立（gate 側の問題）であり、r15 evidence の本当の不合格ではない。新基準（depth 7 + depth>=4）では r15 は depth 条件 PASS。
- 取り直しは不要。既存 evidence で判定できる（depth 条件は PASS）。gate 全体 PASS には seat rollback 条件と bracket ウィンドウの修正が必要だが、これは gate 側の変更であり、本記録では実施しない。
- 既定化・性能主張更新は行わない。
