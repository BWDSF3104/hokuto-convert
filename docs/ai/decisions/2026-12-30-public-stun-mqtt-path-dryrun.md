# 公開 STUN/MQTT 経路の実行可能化（2026-12-30・dry-run 範囲）

**Date**: 2026-12-30

## 接続コードから到達できる形

- ホストが `New-NatConnectionCode` で RoomId と secret を生成し、参加側へ接続コードを渡す。ランチャーは `-NatRoomCode` で `PS2X_GGPO_ROOM` と `PS2X_GGPO_ROOM_SECRET` を設定する。
- 公開経路 env（dry-run 確認済み）: `PS2X_GGPO_NAT_MODE=stun-mqtt`、`PS2X_GGPO_STUN_SERVERS=stun.l.google.com:19302,stun.cloudflare.com:3478`、`PS2X_GGPO_MQTT_BROKER=broker.hivemq.com:1883`、`PS2X_NAT_LOG=1`。
- `broker.hivemq.com:1883` は平文 TCP。現行クライアントは TLS 未対応のため `:8883` は使えない。

## UPnP フォールバック条件（dry-run 確認）

- STUN 正常かつ `dest_dependent=0` のとき試行しない。
- `dest_dependent=1` または STUN 到達不能のときのみ試行する。`-NatUpnp` 無効時は試行しない。
- runtime の UPnP 実装は未実装（`PS2X_GGPO_UPNP` は設定読み取りのみ）。発動条件は確認済みだが、フォールバック自体の成立は未確認。ルーター設定変更は自己判断で実施しない。

## 未確認

- 公開 STUN/MQTT への実接続（相手が要る確認）。
- secret 認証の公開 broker での実証、UPnP フォールバックの成立、実 NAT 種別ごとの有効性。
