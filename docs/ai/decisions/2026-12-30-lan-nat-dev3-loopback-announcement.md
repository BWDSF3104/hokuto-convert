# LAN NAT dev3 試行（2026-12-30・seat1 公告が loopback）

**Date**: 2026-12-30

## 実行

- stub を `0.0.0.0` bind に変更して再投入。両 seat dev exe、env 経由の session 配線。

## 到達点

- seat1（.104）: `[nat:stun] ok=1 ... server=127.0.0.1:19302:127.0.0.1:25500`、相手公告 `seat=2 ip=192.168.2.114:25501` 受信。session 開始後 `peer sync failed at battle entry frame=5501`。
- seat2（.114）: `[nat:stun] ok=1 ... server=192.168.2.104:19302:192.168.2.114:25501`、相手公告 `seat=1 ip=127.0.0.1:25500` 受信。`add_player` は公告の `127.0.0.1:25500` を使い、`waitForPeerSync: timeout after 120000ms`。
- 対戦到達は両 seat で失敗（loop end frames=5501 inBattle=0）。

## 原因（実物で裏取れる範囲）

- seat1 が STUN を `127.0.0.1` 経由で照会したため、観測 IP が loopback になった。seat2 はその loopback 公告を宛先にした。
- 性能不足・リソース競合とは認定しない。

## 次手

- seat1 の STUN/MQTT 照会を `192.168.2.104` に変更し、観測 IP が LAN IP になるよう再試行する。LAN 内実測であり、実 NAT と書かない。
