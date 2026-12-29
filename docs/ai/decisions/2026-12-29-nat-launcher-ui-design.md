# ランチャー NAT 対戦 UI 設計（2026-12-29・設計のみ・実装は設計確定後）

**Date**: 2026-12-29

## 範囲

- 部屋作成／参加、接続コード交換、接続状態表示、失敗時の案内、UPnP フォールバック条件、NAT 実装側とのインターフェース、既存ランチャーとの統合。

## 設計

### 部屋作成／参加

- ホスト: RoomId と Room secret（16 バイト以上・ランダム）を生成し、接続コード（RoomId + secret の短縮表示）を表示する。secret はペイロードに平文で送らない（設計 2026-12-24 §3.1.1）。
- 参加: 接続コードを入力し、RoomId／secret を復元して参加する。既存の `-NatMode`/`-NatServer`/`-NatRoom` env 設定は維持し、UI は env を生成する形で統合する。

### 接続状態表示

- STUN 照会中 → MQTT 公告待ち → 相手受信 → パンチ中 → 接続成立（GGPO 1000）の段階を UI で表示する。既存の `online_seat_launch.ps1` ログ（`[ggpo-nat]` 行）を状態源とする。

### 失敗時の案内

- STUN 到達不能・MQTT 公告なし・パンチ timeout の各段階で原因を分けて案内する。UPnP フォールバック条件: STUN が宛先依存 mapping の疑い（`dest_dependent=1`）または到達不能のときのみ試行する。

### NAT 実装側とのインターフェース

- env: `PS2X_GGPO_NAT=stun-mqtt`・`PS2X_GGPO_STUN_SERVERS`・`PS2X_GGPO_MQTT_BROKER`・`PS2X_GGPO_ROOM`・`PS2X_GGPO_UPNP`。既存の `ggpoNat::configFromEnv()` が消費する。
- GGPO ソケット公開 accessor（`ggpo_get_local_address`）は DLL 改変の設計判断事項。UI 実装は accessor 着地後に分ける。

## 実装開始条件

- 設計確定（ユーザー判断）後に実装する。本記録では設計のみ。
