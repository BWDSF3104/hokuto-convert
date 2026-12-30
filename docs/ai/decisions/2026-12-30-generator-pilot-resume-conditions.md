# generator pilot 再開条件（2026-12-30・ユーザー決定・設計整理のみ）

**Date**: 2026-12-30 10:59 JST

## 決定

- generator 側ネイティブ化（レジスタ保持拡張・pc ローカル化等）は全面着手を後回しにする。設計整理までとし、generator 路線自体は閉じない。
- generator の実装・生成物切替・既定化は行わない。NAT 外部テストとコピー量削減の設計を先に進める。

## exclusive share ゲート不成立の理由

- hot-cluster 現行再測定（`hot_cluster_remeasure_current`・checkpoint `ef3a601`・target 20000）で、battle `pc_excl` 合計は約 106µs/frame。
- exclusive share top 2（`sub_001014E8` 16.278%／`sub_00270150` 15.088%）合計は約 27µs/frame、top 3 合計は約 44µs/frame。
- ゲート基準（対象 2 関数の合計 exclusive time 400µs・step p50 −400〜500µs 目安）には届かない。現行 top 3 は scalar アクセス top 30 に入らず GPR 密度も低い。

## 解消条件

1. exclusive share ゲートを満たす battle 経路関数が再測定で確定すること。
2. 段 0（対象集合空での全量再生成差分 0 件・`generated_equiv_gate` PASS）を解消すること。現状は全量再生成 `rc=-1073741819`・等価性ゲート FAIL。

## 再開時の合格基準

- step p50 で 400〜500µs 以上削減（または 10% 以上）、p95 悪化なし、depth 4/8 burst 同方向、再測再現。
- 100µs 未満の改善、p95/burst 悪化、spill 相殺、harness/verify FAIL、決定論 mismatch は中止。
- 構成 A（現行）／B（GPR 常駐＋PC ローカル）／C（B＋ホット direct call 連結）。B は 2 関数個別測定してから合成する。dev exe で性能比較しない。
