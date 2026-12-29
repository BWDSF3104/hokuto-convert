# NAT 検証手順（loopback／LAN 実証可能範囲・実 NAT は未確認）

**Date**: 2026-12-29

## loopback／LAN で実証可能な範囲

1. **STUN クライアント**: `ggpoStun::query` は GGPO ソケット経由で実装済み（shared-socket）。ローカル STUN スタブへの Binding Request 応答（XOR-MAPPED-ADDRESS 解析）を検証する。
2. **MQTT 交換**: `ggpo_nat_mqtt.cpp` の retain publish/subscribe をローカル broker スタブで検証する（後着 seat が retain で相手情報を即取得）。
3. **受信時パンチ**: loopback 2 seat で `PS2X_GGPO_NAT=stun-mqtt` + ローカル STUN/MQTT スタブを使い、相手受信直後の session 開始と SyncRequest 到達を確認する。

## 未確認（実 NAT のみ・外部テスト手順）

- NAT 種別ごとのパンチ有効性（full/restricted/port-restricted cone・symmetric）。
- 実回線での fallback／latency／再接続。
- 公開 broker／Google STUN の到達性（firewall／ISP 挙動）。
- 外部テスト手順: 別ネットワークの 2 台で RoomId 交換 → stun-mqtt 接続 → 対戦成立を確認し、NAT 種別を記録する。実施は相手と接続手段が決まってから。

## 実証できない項目を実証済みにしない

- 上記の実 NAT 項目は未確認として記録する。loopback／LAN での検証結果を実 NAT の証跡としない。
