# secret 認証の実装（2026-12-30・scratch 分離・既定 OFF）

**Date**: 2026-12-30

## 実装

- `ggpo_nat_mqtt.{h,cpp}`: HMAC-SHA256 署名・検証、per-seat トピック（`hokuto/room/<room>/<seat>/info`、購読は `+/info`）、nonce・±60 秒期限・nonce キャッシュ、retain 削除（`mqttRetainDelete`）。
- `ggpo_nat.cpp` `configFromEnv()`: `PS2X_GGPO_ROOM_SECRET` を読み取る。
- `ggpo_session.cpp`: secret を `mqttExchange` へ渡す。
- secret 空の場合は従来の無署名 payload を維持（loopback テスト互換）。secret がある場合は署名必須。
- secret 値はログ・記録・commit に出さない。

## 単体確認

- `mqtt_auth_test.exe`: 正しい secret で受理、誤 secret・改竄・期限切れ・nonce 重複・署名なしを拒否、secret なし時のみ無署名を受理。全 PASS。
- broker スタブ交換テスト: 正しい secret では後着 seat が retained 公告を受理。誤 secret の公告は拒否（`no peer announcement`）。
- broker スタブは wildcard 購読と retain 削除（空 payload）に対応済み。

## 保全

- `runner_sources/runner/ggpo_nat_mqtt.{h,cpp}` と `ggpo_nat.{h,cpp}` を保全済み。nested repo では `ggpo_nat_mqtt.*` は gitignore のため未追跡。

## 未確認

- 公開 broker / 公開 STUN での実接続、UPnP フォールバック、実 NAT 種別ごとの有効性。
