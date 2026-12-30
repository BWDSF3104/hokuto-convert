# NAT 束の完了確認（2026-12-31・測定runと同時実行しない）

**Date**: 2026-12-31

## 完了項目

- secret 認証実装: HMAC-SHA256、単体確認全 PASS、交換テストで正しい secret は通って誤 secret は拒否（commit `6cca54fc`）。
- 公開 STUN/MQTT 経路: dry-run で env 形を確認（commit `3d89113e`）。
- 外部テスト 1 枚手順: secret 認証・env 経由配線・公開経路を反映して最終化（同 commit）。

## 未確認項目（分離）

- 実 NAT・公開 STUN/MQTT への実接続、UPnP フォールバックの成立、secret 認証の公開 broker での実証。
- LAN 実測（dev5）と loopback 成立は実 NAT 確認と書かない。

## 次手

- chunk64 測定の判定を優先する。NAT loopback・測定 run の同時実行はしない。
