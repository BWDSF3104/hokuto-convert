# NAT 超え: STUN+MQTT 方式の設計（2026-12-29・並行作業・実装は scratch 分離・既定 OFF）

**Date**: 2026-12-29

## 方式（決定前提どおり）

1. **外部アドレス取得**: Google STUN（`stun.l.google.com:19302`）へ Binding Request を送り、XOR-MAPPED-ADDRESS から外部 ip:port を取得する。GGPO bind port とは別ソケットで取得するが、NAT のポート保存型では GGPO bind port と STUN 応答 port が一致する前提で使う（不一致時はパンチ失敗扱い）。
2. **交換**: MQTT broker へ `hokuto/room/<RoomId>` トピックへ retain=true で `{seat, ggpo_port, external_ip, external_port}` を publish し、同一トピックを subscribe する。retain により後から参加した seat も相手の情報を受け取れる。
3. **受信時ホールパンチ**: 相手の情報が届いた時点で即座に GGPO session を開始し、add_player に相手の外部アドレスを指定する。GGPO の SyncRequest 再送（0.5s/2s）がパンチを肩代わりし、SyncReply 到達で接続成立（既存設計の実績どおり）。
4. **フォールバック**: UPnP（SSDP 発見＋ポートマッピング）のみ。リレーサーバは用意しない。Tailscale は使わない。

## env（既定 OFF）

| env | 既定 | 意味 |
|---|---|---|
| `PS2X_GGPO_NAT` | `off` | `stun-mqtt` を追加（既存 off/punch/relay/auto は維持） |
| `PS2X_GGPO_STUN_SERVER` | `stun.l.google.com:19302` | STUN サーバ |
| `PS2X_GGPO_MQTT_BROKER` | なし | `host:port`（stun-mqtt 必須） |
| `PS2X_GGPO_ROOM` | なし | RoomId（両側同値） |
| `PS2X_GGPO_NAT_RESOLVE_TIMEOUT_MS` | 15000 | STUN+MQTT 解決 deadline |
| `PS2X_GGPO_UPNP` | `off` | `on` で UPnP フォールバックを試行（設計段階） |

## GGPO ライブラリ改変（最小パッチ・設計判断事項）

- 決定前提は「GGPO ライブラリ改変でソケット公開＋STUN 共有が前提」。現行 DLL は bind ソケットの accessor を持たない（`network/udp.cpp:CreateSocket`・`_socket` は内部のみ）。
- 最小パッチ案（additive・既定挙動不変）: `ggpo_get_local_address()` accessor を追加し、bind 済みソケットの実際の port を公開する。STUN 共有はクライアント側で GGPO port を MQTT 公告に含める形で済ませる（DLL 側の STUN 実装は不要）。
- DLL 再ビルドは別判断。本設計では accessor の追加設計までとし、実装は判断後。

## 実装範囲（本並行作業）

- `ggpo_nat_stun.cpp/h`（STUN クライアント・Winsock UDP・既定 OFF）。
- `ggpo_nat_mqtt.cpp/h`（MQTT 3.1.1 最小クライアント・Winsock TCP・既定 OFF）。
- `ggpo_nat.cpp` に `stun-mqtt` モードを追加（既存モード・既定 off は不変）。
- UPnP は設計のみ（SSDP 発見＋IGD ポートマッピング手順を記録）。

## 検証範囲

- loopback／LAN で実証可能: STUN クライアントのローカルスタブ応答、MQTT retain 交換、受信時パンチの到達（loopback 2 seat）。
- 未確認（実 NAT のみ）: NAT 種別ごとのパンチ有効性、実回線 fallback／latency／再接続、公開 broker／STUN の到達性。外部テスト手順として記録する。
