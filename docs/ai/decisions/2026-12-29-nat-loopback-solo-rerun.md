# NAT loopback 単独再実行（2026-12-29・stun-mqtt）

**Date**: 2026-12-29

## 実行

- ジョブ `stun-mqtt-loopback-solo`: exit 0、両 seat `loop end frames=8000 inBattle=1`。
- stub: `mqtt-broker-stub-solo`（127.0.0.1:18883）、`stun-stub-solo`（127.0.0.1:19302）。shift10 測定終了後の単独実行。
- exe: dev ninja `PS2Recomp_unified_dev_noltcg_ninja`（56,180,736 バイト、2026-12-30 04:20:06 JST）。
- 条件: `PS2X_GGPO_NAT_MODE=stun-mqtt`、`PS2X_GGPO_STUN_SERVERS=127.0.0.1:19302`、`PS2X_GGPO_MQTT_BROKER=127.0.0.1:18883`、Room `loopback`、TargetFrames 8000、StateLoadAt 4200、FrameDelay 8。

## 到達点（分離記録）

- STUN: seat1 `ok=1 dest_dependent=0 server=127.0.0.1:19302:127.0.0.1:25500`、seat2 `ok=1 ...:127.0.0.1:25501`。stub ログは両応答あり。
- MQTT: broker ログで両 seat の SUBSCRIBE と retained 配信あり。seat1 は `peer announcement seat=2 -> 127.0.0.1:25501`、seat2 は `peer announcement seat=1 -> 127.0.0.1:25500`。
- ホールパンチ: 公告で `add_player` 宛先上書き後、両 seat で `[ggpo:event] code=1000`。
- GGPO 接続: 両 seat で `1001`（1/5-4/5）→ `1002` → `1003 (peer synchronized)`、`battle entry frame=5501`、`loop end frames=8000 inBattle=1`、exit 0。
- 備考: seat1 は `1006`/`1007` を 1 回ずつ記録したが、1004 には至らず完走した。原因は今回の到達点判定に含めない。

## 判定

- loopback での STUN→MQTT→パンチ→GGPO 接続は成立。
- 実 NAT・公開 STUN/MQTT・NAT 種別ごとの有効性は未確認。loopback の結果を実 NAT の証跡としない。
