# ネイティブ化候補の現状評価（2026-12-29）

**Date**: 2026-12-29

## 実査結果

- レジスタ保持 stage 1（`gpr_shadow`・judge 検証 PASS・commit `e03ad40f`）は別 judge ビルドにあり、現行 scratch ツリーには未統合。現行ツリーの生成コードには shadow 実装がない。
- runtime 層の fast-write 経路は既に最適化済み（`Ps2FastDirectEnabled` は static キャッシュ・`Ps2FastRangeIsContiguous` は純粋関数）。
- pc ローカル化は生成コードの定型文（`ctx->pc = 0x...`）削減であり、generator 変更を要る。scratch 分離・generator 非混入の条件では実装できない。

## 判定

- 現行ツリーで「簡単に入る」runtime 層の候補は既に実装済みか、generator 変更必須のため、現時点で実装可能な新規候補はない。
- stage 1/2 パターンの現行ツリーへの持ち込みは別判断（judge ビルドの成果物統合）。pc ローカル化は generator 設計判断。
- 既定化・性能主張更新・mainline 統合は行わない。
