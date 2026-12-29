# NAT 外部テスト手順（2026-12-29・未実施・記録のみ）

> 1枚版は `docs/ai/reference/nat-stun-mqtt-external-test.md`（STUN+MQTT 前提・到達点記録様式・切り分け順序）。本ファイルは要約記録。

**Date**: 2026-12-29

## 前提

- loopback／LAN では MQTT retain 交換の成立を確認済み（`2026-12-29-nat-loopback-verification.md`）。
- STUN→MQTT 配線（`ggpo_session.cpp`・nested `1aa74b9`）は dev ビルドでコンパイル確認中。

## 外部テスト手順

1. 別ネットワークの 2 台（異なる NAT／ISP）で RoomId を交換する。
2. 両 seat を `PS2X_GGPO_NAT=stun-mqtt`・`PS2X_GGPO_MQTT_BROKER`・`PS2X_GGPO_ROOM` で起動する。
3. STUN 観測ポートが一致するか（ポート保存型判定）・MQTT 公告受信・パンチ成立（GGPO 1000）を確認する。
4. NAT 種別（full/restricted/port-restricted/symmetric）を記録する。symmetric の場合は UPnP フォールバックを試行する。
5. 実回線の latency・再接続を記録する。

## 未確認項目

- NAT 種別ごとのパンチ有効性、実回線 fallback／latency／再接続、公開 broker／Google STUN の到達性。
- 実施は相手と接続手段が決まってから。loopback／LAN の結果を実 NAT の証跡としない。
