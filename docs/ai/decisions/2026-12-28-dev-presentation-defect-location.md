# dev ビルド固有の提示欠陥の発生箇所（2026-12-28）

**Date**: 2026-12-28

## 事実（実測）

- dev 実行（Snapshot 診断入り）: vsyncs=1024 で `gif_calls=700, gif_bytes=168784`。Release は同地点 `gif_calls=698, gif_bytes=158462656`。
- gif_calls はほぼ同一なのに gif_bytes が約 1000 倍違う。worker は描画に追いついている（lag_us 8-15 µs、vsyncs_at_process 一致）。
- 欠陥は GS worker／Snapshot ではなく、guest 側の GIF データ送信量に現れる。黒フレームは GIF データがほぼ送られていないフレーム。

## 推測（未確定）

- 送信ゲートは DMA/VIF 経路（`tryProcessNativeGifPackedChain` 等）にある可能性が高い。最適化差（LTO OFF・`/fp:fast` なし）が時間依存のスキップ分岐を変えている可能性が推測されるが、特定のフラグ／分岐は未確定。
- 単点切り分け案: dev ツリーに Release の最適化フラグ（LTCG）のみを適用して gif_bytes を比較する。フラグ単独で gif_bytes が Release 相当になれば最適化由来と確定する。

## 扱い

- 提示ロジックは同一コード、GS DLL も同一（既存所見）。dev exe での表示判定は Release でのみ行う（既存方針）。
