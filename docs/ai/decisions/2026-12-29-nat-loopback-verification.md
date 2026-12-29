# NAT loopback 検証結果（2026-12-29）

**Date**: 2026-12-29

## 検証

- MQTT クライアント（`ggpo_nat_mqtt.cpp`・nested `b1f498b`）を Python broker スタブ（`docs/ai/tmp/mqtt_broker_stub.py`・retain 対応）に対して loopback で検証した。
- seat 1 が retain publish → seat 2 が後から subscribe し、retain 配信で seat 1 の公告（`seat=1 ip=127.0.0.1:25500 ggpo=25500`）を受信した。exit 0。
- 修正した不具合: 固定ヘッダのバイト誤り（CONNECT/SUBSCRIBE/PUBLISH）、broker スタブの SUBSCRIBE 判定。

## 未確認

- STUN は GGPO 共有ソケット経由（`ggpoStun::query`）が必要で、DLL のソケット公開 accessor が未実装のため stun-mqtt 接続全体は未検証。
- 実 NAT 種別ごとのパンチ有効性・実回線 fallback／latency／再接続・公開 broker／Google STUN の到達性は未確認。
