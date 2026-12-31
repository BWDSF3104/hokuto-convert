# VS2P 最新ソース gate 再判定の最終結果（2026-12-31・FAIL・タグ付けしない）

**Date**: 2026-12-31

## 過程

- 参照取り直し: 最新 exe（`94A14FF3…`、nested `ad41053`）・同一シナリオで `evidence/vs2p_latest_ref/` を取得（両 seat 対戦完走・capture 各 207）。
- 再判定 run 1 回目: gate FAIL 32 件（seat2-reference のみ）。
- 再判定 run 2 回目（同一 exe・同一シナリオ）: gate FAIL 62 件（seat2-reference のみ）。depth4/depth7 strict bracket、capture-points-rollback-bracket は PASS。

## 分類（実測）

- 残存失敗はすべて `seat2-reference`（色数乖離中心）。シナリオ・capture フレーム・StateLoadAt・入力スクリプト・seat 割当は同一。pre-battle フレームは統計完全一致。
- 直接確認: seat2 `capture_f8300.png`（Counter Hit!）・`capture_f13990.png`（タイマ 31）とも通常の対戦画面。表示欠陥は混ざっていない。
- 原因: capture は step() 境界で取るため、seat2 のローカル view が予測状態か確定状態かで戦闘フェーズが run 間でずれる（予測タイミングの変動）。gate 基準は緩めない。

## 判定

- 機械 gate: FAIL のためタグ付けしない。外部 NAT テストは gate PASS まで実施しない。
- ユーザー指示（03:52 JST）により、新たな runner run は入れない。指示待ちで止まる。
