# LAN NAT dev5 成立（2026-12-30・.104↔.114・LAN 内実測）

**Date**: 2026-12-30

## 実行

- seat1（.104）: dev exe、STUN/MQTT 照会は `192.168.2.104`。
- seat2（.114）: dev exe（08:26:54 JST 再ビルド）、STUN/MQTT 照会は `192.168.2.104`。
- stub: `lan-nat-mqtt-stub4`（18883）、`lan-nat-stun-stub4`（19302）、`0.0.0.0` bind。broker 再起動で retain をクリアした。

## 到達点（分離記録）

- STUN: seat1 `ok=1 dest_dependent=0 server=192.168.2.104:19302:192.168.2.104:25500`、seat2 `ok=1 ...:192.168.2.114:25501`。
- MQTT: 両 seat で公告 publish と相手公告受信（seat1 ← seat2 `192.168.2.114:25501`、seat2 ← seat1 `192.168.2.104:25500`）。
- ホールパンチ: 公告で `add_player` 宛先上書き後、両 seat で `[ggpo:event] code=1000`。
- GGPO 接続: 両 seat で `1001`（1/5-4/5）→ `1002` → `1003`、`battle entry frame=5501`、`loop end frames=8000 inBattle=1`、exit 0。
- 備考: seat2 は `1006`/`1007` を 1 回ずつ記録したが、1004 には至らず完走した。

## 判定

- .104↔.114 LAN 内で STUN→MQTT→パンチ→GGPO→対戦が成立。
- 実 NAT・公開 STUN/MQTT・UPnP・secret 認証は未確認。LAN 内実測であり、実 NAT 確認と書かない。
