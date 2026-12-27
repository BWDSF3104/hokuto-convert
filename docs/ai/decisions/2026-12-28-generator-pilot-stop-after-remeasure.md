# generator pilot 停止判定（hot-cluster 現行再測定後・2026-12-28）

**Date**: 2026-12-28
**Decision**: hot-cluster 現行再測定（`hot_cluster_remeasure_current`・checkpoint 済み `ef3a601`・target 20000）で exclusive share ゲートが不成立となったため、generator pilot（構成 A/B/C）は停止する。A/B/C の設計と合格基準自体は維持し、再開条件を満たすまで着手しない。

## ゲート判定（実測）

- battle `pc_excl` 合計は約 106µs/frame（seat1 1,542,115,800 ns／14,499 frames）。
- exclusive share top 2（`sub_001014E8` 16.278%／`sub_00270150` 15.088%）合計は約 27µs/frame・top 3 合計は約 44µs/frame。
- ゲート基準（対象 2 関数の合計 exclusive time 400µs・step p50 −400〜500µs 目安）には届かない。guest 関数 exclusive 時間は step（約 4,183µs）の小部分であり、load（約 3,900µs）が支配的である load probe 結論と整合する。

## A/B/C 構成と合格基準（維持）

- A: 現行 ctx 型実行モデル（後段変換なし）。
- B: GPR 常駐＋PC ローカル（`shadow[32]`・`pc_local`・同期点でのみ materialize）。
- C: B＋ホット direct call 連結（SCC 循環を含む連結は対象外）。
- 合格基準: step p50 で 400〜500µs 以上削減（または 10% 以上）・p95 悪化なし・depth 4／8 burst 同方向・再測再現・同一 judge/harness/verify レシピ・dev exe で性能比較しない・B は 2 関数個別測定してから合成。
- 中止基準: 100µs 未満の改善・p95／burst 悪化・spill 相殺・harness/verify FAIL・決定論 mismatch・`generated_equiv_gate` ハードゲート違反。

## 再開条件

1. exclusive share ゲートを満たす battle 経路関数が再測定で確定すること（現行 top 3 は scalar アクセス top 30 に入らず GPR 密度も低い）。
2. 段 0（対象集合空での全量再生成差分 0 件・`generated_equiv_gate` PASS）が未通過の現状を解消すること（全量再生成 `rc=-1073741819`・等価性ゲート FAIL は既存記録どおり）。

## 次手

load 削減の代替案（save 側 dirty リスト＋sanity check＋全量フォールバック・`load-reduction-alternative-design.md`）の帰属分析へ移る。load probe 診断 `load_base_diff_probe_current`（checkpoint 済み exe・target 24000・probe ON のみ差し替え）が実行中。
