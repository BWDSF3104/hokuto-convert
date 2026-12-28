# dense capture 比較結果（2026-12-28）

**Date**: 2026-12-28
**ジョブ**: dense_capture_release_114（再投入）。`.status` done 11:35:02、buildExit=0、runExit=0。local-mirror `exit:0`（11:35:55）。

## 数値比較（同一シナリオ・条件差分ゼロ）

| | dev exe | Release LTCG (.114) |
|---|---|---|
| 描画フレーム | 4/21（f2500, f3750, f4750, f5000 のみ） | 17/19 |
| 黒フレーム | 17/21 | 2/19（f750, f2000） |
| black_ratio 閾値 | >0.95 を黒と判定 | 同一基準 |

Release の黒は f750（black_ratio 0.986）と f2000（0.988）のみで、他は 0.116-0.638 の描画フレーム。

## 判定

- 分布は決定的に異なる（dev 描画率 19% 対 Release 描画率 89%）。
- 先行記録の判定基準により **dev ビルド固有欠陥** と判定する（共通問題ではない）。
- dev exe の最適化フラグ差（Custom・LTO OFF・`/fp:fast` なし）が提示経路に影響している可能性が高い。提示欠陥は Release には現れない。
