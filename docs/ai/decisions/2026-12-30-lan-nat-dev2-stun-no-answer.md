# LAN NAT dev2 試行（2026-12-30・seat2 STUN no-answer）

**Date**: 2026-12-30

## 実行

- 両 seat dev exe、env 経由の session 配線（`-NatMode` なし）。
- stub は .104 の `lan-nat-mqtt-stub2`（18883）、`lan-nat-stun-stub2`（19302）。

## 到達点

- seat1（.104）: `[nat:stun] ok=1 dest_dependent=0 server=127.0.0.1:19302:127.0.0.1:25500`、公告 publish 後 `no peer announcement within 15000ms`。手動 peer で `1000` → `1003`、battle entry、loop end 8000、exit 0。
- seat2（.114）: `[nat:stun] ok=0 dest_dependent=0 server=192.168.2.104:19302:no-answer`。MQTT 行なし。手動 peer で `1000` → `1003`、battle entry、loop end 8000。
- 対戦到達は両 seat で成立したが、NAT 交換を経ていない。

## 原因（実物で裏取れる範囲）

- stub スクリプトが `127.0.0.1` 専用 bind（`stun_stub.py:14`、`mqtt_broker_stub.py:114`）。LAN IP からの照会に応答しない。
- 性能不足・リソース競合とは認定しない。

## 次手

- stub を `0.0.0.0` bind に変更し、LAN IP で再試行する。LAN 内実測であり、実 NAT と書かない。
