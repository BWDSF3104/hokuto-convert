# NAT 接続コード単体確認（2026-12-29・実 NAT なし）

**Date**: 2026-12-29

## 対象

- `tools/run/nat_connection_code.ps1`（純関数・ネットワークなし）
- `tools/run/online_seat_launch.ps1`（`-NatRoomCode` 解析を共有関数へ移行）
- `tools/run/tests/test_nat_connection_code.ps1`

## 確認済み

- ホスト生成コードの往復: `RoomId:secret`（secret 16 バイト hex）を生成し、参加側で復元できる。
- 不正コード: 空・`:` 不在・RoomId 空・secret 空・短すぎ・非 hex・奇数長・secret 内 `:` を拒否し、理由を返す。ランチャーは警告して無視する。
- UPnP フォールバック条件: `-NatUpnp` 有効かつ STUN 到達不能、または `dest_dependent=1` の場合のみ試行。STUN 正常時は試行しない。
- 接続状態表示: `[nat:stun]`、`[nat:stun-mqtt]`、`[ggpo:event] code=1000-1004` から `stun_failed` / `mqtt_wait` / `mqtt_wait_failed` / `punching` / `connected` / `synchronizing` / `synchronized` / `running` / `disconnected` を判定できる。

## 検証

- `pwsh -NoProfile -File tools/run/tests/test_nat_connection_code.ps1` → PASS。
- `online_seat_launch.ps1` 構文確認 → PASS。

## 未確認・注意

- `PS2X_GGPO_ROOM_SECRET` はランチャーが env へ設定するが、現行 runtime の `configFromEnv()` は `PS2X_GGPO_ROOM` のみを消費する。secret による認証は未実装であり、接続コード単体確認を認証成立の証跡としない。
- 実 NAT での STUN/MQTT/パンチ/GGPO 接続は未確認。loopback/LAN の結果を実 NAT の証跡としない。
