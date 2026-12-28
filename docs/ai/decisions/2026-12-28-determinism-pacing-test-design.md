# 決定論 on/off 単点テストの設計と判定基準（2026-12-28）

**Date**: 2026-12-28
**状態**: 設計のみ。実行は LTCG ビルド完了後（dev exe で同一シナリオ）。

## 検証対象の推測

「dev の提示欠陥は guest の wall-clock 依存 pacing が描画をスキップする」。

## テスト

- 同一シナリオ（local play・target 5000・capture 500-5000 step 250・入力 `vs2p_mash_p1.txt`・StateLoadAt/asset/nav なし）で dev exe を 2 回回す:
  - A: `PS2X_SCHED_DETERMINISTIC=1`（既存 dev 診断と同じ）
  - B: `PS2X_SCHED_DETERMINISTIC` 未設定（wall-clock pacing 有効）
- 比較指標: vsyncs=1024 時点の `gif_bytes`、描画フレーム数（black_ratio>0.95 を黒）。

## 判定基準（先行記録）

- 仮説が支持される: B の gif_bytes が A より大きく、描画フレーム数が増える（wall-clock pacing が描画を抑制している）。
- 仮説が不成立: A と B で gif_bytes・描画分布がほぼ同一（決定論設定が pacing に影響しない）。
