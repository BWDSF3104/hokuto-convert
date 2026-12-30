# NAT 外部テスト即実施状態の最終確認（2026-12-31）

**Date**: 2026-12-31

## 確認結果（すべて揃っている）

| 項目 | 状態 | 根拠 |
|---|---|---|
| Release LTCG exe | 完了 | `45d412f7`（58,056,192 bytes・SHA256 `00B2E113…`・`check_run_exe` RELEASE_OK） |
| secret 認証 | 完了 | `6cca54fc`（HMAC-SHA256・単体 PASS・`runner_sources/runner/ggpo_nat_mqtt.*` に保全） |
| 公開経路 dry-run | 完了 | `3d89113e`（env 形・UPnP 発動条件） |
| 外部テスト 1 枚手順 | 完了 | `docs/ai/reference/nat-stun-mqtt-external-test.md`（§7 firewall preflight 追記 `6de814b3`） |
| firewall preflight | 完了 | `tools/run/check_ggpo_firewall.ps1`（read-only・不足時 exit 3・コマンド表示） |

## 分離される残項目（ユーザー側）

- 相手確保（別ネットワーク・別 ISP）。
- 両側 firewall preflight の実行と不足 rule の追加（管理者権限・ユーザー承認後）。
- 外部相手の公開 IP に対する RemoteAddress スコープの最終形（ユーザー判断）。firewall 設定変更自体は自己判断で実施しない。

## 結論

- 上記ユーザー側項目が揃えば即実施できる状態。実 NAT・公開 STUN/MQTT 実接続・secret 認証の公開 broker での実証は未確認のまま分離する。
