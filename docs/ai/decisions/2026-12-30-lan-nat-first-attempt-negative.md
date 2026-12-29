# LAN NAT 初回試行（2026-12-30・STUN/MQTT 未到達）

**Date**: 2026-12-30

## 実行

- seat1（.104）: checkpoint exe `ea776c29`（58,866,688 バイト、2026-12-28 05:52:37 JST）。
- seat2（.114）: Release exe `PS2Recomp_unified_release_ltcg_114`（同サイズ・同日時）。
- stub: .104 の `lan-nat-mqtt-stub`（18883）、`lan-nat-stun-stub`（19302）。両方 listening 確認。

## 到達点

- STUN: 未到達。stub ログは listening のみで応答なし。
- MQTT: 未到達。stub ログは接続なし。
- ホールパンチ: 未到達。`[nat:stun-mqtt]` 行なし。
- GGPO: 両 seat で `1000` → `1001` → `1002` → `1003`、`battle entry frame=5501`、`loop end frames=8000 inBattle=1`、exit 0。ただし `peer=192.168.2.114:25501` / `192.168.2.104:25500` の手動 peer 経路であり、NAT 交換を経ていない。

## 原因（実物で裏取れる範囲）

- 両 exe は 2026-12-28 ビルドで、stun-mqtt 配線（nested `1aa74b9`、2026-12-30）を含まない。`[nat:stun]` 行が出ないことと一致する。
- 性能不足・リソース競合とは認定しない。

## 次手

- .114 の dev exe を現行ソースで再ビルドし、両 seat で dev exe（配線入り）を使い直す。LAN 内実測であり、実 NAT と書かない。
