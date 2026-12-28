# DMA タグ qwc ヒストグラム計装の判定基準（2026-12-28）

**Date**: 2026-12-28
**状態**: 先行記録。nested repo commit `f723dcb`（既定 OFF）。

## 計装

- `PS2X_DMA_TAG_PROF=1`（既定 OFF）で DMA チェインのタグ qwc をバケット（0／1-15／16-255／256-4095／4096+）に集計し、1024 件ごとに `[dma-tag-prof]` 行を出力する。OFF 時は現行と同一挙動。

## 判定基準

- dev で qwc が小さい側（0／1-15）に寄っていれば guest 側のタグ書き込み分岐が要因。
- 分布が dev／LTCG 付きで同じで `gif_bytes` だけ小さいなら転送側（runtime）の問題。
