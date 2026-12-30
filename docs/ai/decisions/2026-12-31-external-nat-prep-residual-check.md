# 外部 NAT テストの実施準備・残項目確認（2026-12-31・準備作業の洗い出しのみ）

**Date**: 2026-12-31

## 到達点（前提として完了済み）

- secret 認証実装: HMAC-SHA256、単体確認全 PASS、交換テストで正しい secret は通って誤 secret は拒否（commit `6cca54fc`）。
- 公開 STUN/MQTT 経路 dry-run: env 形を確認（commit `3d89113e`）。公開 broker は平文 TCP（`broker.hivemq.com:1883`）、TLS 未対応のため `:8883` 不可。
- 外部テスト 1 枚手順最終化: `docs/ai/reference/nat-stun-mqtt-external-test.md`（到達点記録様式・失敗時切り分け・未確認の分離）。
- 接続コード単体確認: `tools/run/nat_connection_code.ps1` と `tools/run/tests/test_nat_connection_code.ps1` PASS（commit `73ed3888`）。
- LAN dev5 成功は LAN のみ。実 NAT 確認と書かない。

## 残っている準備作業（外部公開・ルーター設定変更は自己判断で実施しない）

| # | 残項目 | 種別 | 状態 |
|---|---|---|---|
| 1 | Release LTCG exe（stun-mqtt 配線＋secret 認証入り）を .114 でビルドし `check_run_exe` 通過を確認 | 判断不要な範囲（ビルドのみ） | 未実施。dev exe は判定に使わないため、外部相手が揃う前に用意すべき残作業 |
| 2 | 両側の firewall preflight（PortBase 25500・peer 対） | ユーザー／管理者操作 | 残。rule 追加はユーザー承認事項 |
| 3 | 別ネットワーク・別 ISP の相手確保とタイミング | ユーザー判断 | 残。エージェントは勝手に外部へ接続しない |
| 4 | UPnP フォールバックの実装 | 判断事項 | runtime 未実装（`PS2X_GGPO_UPNP` は設定読み取りのみ）。発動条件のみ確認済み。パンチのみで実施するか、実装するかを判断 |

## 判定

- 項目 1 が残っているため、現状では「外部相手が揃った時点で即実施できる」状態ではない。
- 項目 1 は判断不要な範囲（.114 優先のビルド）。項目 2・3 はユーザー側、項目 4 は判断事項。
- 外部公開を伴う設定変更とルーター設定変更は自己判断で実施しない。
