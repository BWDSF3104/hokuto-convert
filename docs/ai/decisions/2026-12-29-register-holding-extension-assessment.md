# レジスタ保持拡張の評価（2026-12-29）

**Date**: 2026-12-29

## 実査結果

- stage 1（`gpr_shadow`・judge 検証 PASS・commit `e03ad40f`）と stage 2 は別 judge ビルドの成果物で、現行 scratch ツリーには未統合。
- 現行生成コードには shadow 実装がない（`shadow`/`SHADOW`/`gpr_shadow` の検索ヒットなし）。
- レジスタ保持は生成コードのレジスタ割当てであり、拡張は generator 変更を要る。scratch 分離・generator 非混入の条件では実装できない。

## 判定

- 現行ツリーで「簡単に入る」レジスタ保持拡張は存在しない。候補を閉じる。
- stage 1/2 の現行ツリーへの持ち込みは judge ビルド成果物の統合判断（mainline 統合は実施しない）。
- 既定化・性能主張更新・mainline 統合は行わない。
