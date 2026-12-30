# レジスタ保持統合は generator 再開まで後回し（ユーザー決定・2026-12-31 02:02 JST）

**Date**: 2026-12-31

## 決定

- レジスタ保持統合（stage 1/2 `gpr_shadow`、judge ビルド成果物 commit `e03ad40f`）は generator 再開まで後回しとする。
- generator pilot 再開条件（exclusive-share ゲート成立＋ stage 0 `generated_equiv_gate` PASS）が満たされるまで再提案・実装しないこと。

## 現状

- stage 1 は judge 検証 PASS だが、現行 scratch ツリーには未統合。
- generator pilot は stage 0 未達で保留中（`2026-12-30-generator-pilot-resume-conditions.md`）。

## 継続中の判断不要範囲

- Release LTCG exe の .114 ビルド＋ `check_run_exe` 確認。
- E5 dump の read-only 拡張。
- ビルド時間内訳の測定。
