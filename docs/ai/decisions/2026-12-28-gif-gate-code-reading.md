# guest 側 GIF 送信ゲートのコード読解（2026-12-28）

**Date**: 2026-12-28

## 事実（コード実物）

- `tryProcessNativeGifPackedChain` / `tryProcessNativeGifImageUploadChain` は `pcsx2gs::active()` のとき即 return（`ps2_memory.cpp:2856`）。pcsx2gs 使用時はネイティブ経路は使われない。
- `processPendingTransfers`（`ps2_memory.cpp:2262`）は pending GIF を無条件で `submitGifPacket` する。時間ゲートなし。
- DMA チャネル開始（`ps2_memory.cpp:1576-1593`）も dmacEnabled のみで pending に積む。時間ゲートなし。
- runtime 側の送信ゲートは全て無条件。送信量の差は runtime の分岐では説明できない。

## 推測（未確定）

- 差は guest 側の挙動に由来する可能性が高い: dev（最適化なし・低速）では guest の wall-clock 依存 pacing が描画をスキップし、GIF DMA 開始自体が減る。Release（高速）では追いつく。
- LTCG 単点切り分けで gif_bytes が Release 相当になれば「速度依存」仮説が支持される。ならなければフラグ自体（浮動小数演算など）の影響を疑う。

## 扱い

- 提示ロジックは同一コード、GS DLL も同一。dev exe での表示判定は Release でのみ行う（既存方針）。
