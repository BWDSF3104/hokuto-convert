# DMA 経路の冗長率計装の可否（2026-12-29・実施しない）

**Date**: 2026-12-29

## 静的確認結果

- dirty マーク箇所: write8（:1127）・write16（:1173）・write32（:1253）・write64（:1324）・write128（:1390）・DMA scratchpad（:1977）・IPU DMA（:2299）。DMA 経路は memcpy 後に `ps2MarkRdramDirty` を呼ぶため、memcpy 前に旧値との比較が可能。
- したがって DMA 経路を捕捉する計装は **可能**。write32/write64 のみでは DMA 転送（memcpy）が支配的なため冗長率を測れなかった。

## 測定計画（実施しない）

- 全マーク箇所に「旧値と異なる場合のみ並行 bitmap をマーク」する計装を追加し、saveStateDelta で dirty ページのうち並行 bitmap にないページ数を冗長率として報告する。
- 判定基準: 冗長率 74% 以上なら値変化判定の実装を scratch 分離で検証し、saveState p50/p95 を同一シナリオで測定して 100µs 基準で判定する。未満なら候補を閉じる。
- 計装は既定 OFF・既定挙動を変えない（ON/OFF で gif_bytes・capture が一致することを確認する）。
