# load の peer-wait 除外に関する訂正（2026-12-29）

**Date**: 2026-12-29

## 訂正

- `_loadTiming`（`ggpo_session.cpp:1919`）は `tLoad0`（:1719・findState 直後・chain walk 開始前）から load 終了までを計測する。peer-wait（`synchronize_input`・`advanceOneFrame`）は load の外にあるため、**load avg は既に peer-wait を除外している**。
- したがって「load avg 数 ms は peer-wait 支配」という前提は誤り。load avg は再シミュレーション（depth 分の step 実行）支配。
- 既存の `loadProfEnabled()`（semantic timing・:1903）も load 内の計測を提供する。

## 実測（save-profile run・seat1）

- `[ggpo:timing] load n=2 avg=3,827,535µs`（サンプル数 2 で不十分）。前回 baseline/probe では n=3-13・avg 数 ms。
- IOP restore は ramOnly 4-11µs・subsystem 未発生で、restore 本体は無視できる。

## 判定

- load の削減余地は再シミュレーション（step コスト）側にある。restore 本体の最適化余地はほぼない。
- 候補 3（peer-wait 除外）は計装追加不要で既に分離済み。次は step の内訳（候補 4・既存深掘り済み）に戻る。
- 既定化・性能主張更新は行わない。
