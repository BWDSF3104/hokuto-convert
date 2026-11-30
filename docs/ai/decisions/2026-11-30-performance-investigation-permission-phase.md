# 2026-11-30 パフォーマンス調査の許可制とクラッシュ調査優先

**Date**: 2026-11-30  
**Origin**: user instruction  
**Status**: 有効だが一部 superseded  
**Superseded in part by**: `docs/ai/decisions/2026-11-30-fps-source-separation-external-review-v3.md` (分離 `scratch/vendor_fps` / `scratch/build/PS2Recomp_fps` での FPS 本命実験はユーザー指示で許可済み)  
**Scope**: FPS 改善調査、perf track、ビルド追加、candidate loop 優先順位

## 指示

- ビルド時間増幅は禁止事項ではない。
- 有力な修正候補、または他の有力な代替手段がある場合は、その旨を提示してユーザーの許可を求める。
- 許可が必要な Phase に入った場合、ユーザーの判断を受け取るまではクラッシュ candidate loop 調査を優先する。

## 判断

現時点で FPS 改善候補は複数あるが、「即実行すべき単独の有力修正候補」と断定できるものは未確定。したがって、クラッシュ candidate loop を継続しつつ、既存ログ解析や env variant 比較など既存 runner/build を壊さない準備だけを進める。

## 許可前に実施可

- 既存 runner log の `[perf]`, `[gsstats]`, `[frame:upload]` 解析
- 既存 build / 既存 exe での環境変数比較
- 窓別 FPS 集計、時間帯別集計、平均・min/max・percentile の整理
- 候補 rank と実測根拠の docs 化

## 許可を要る実験

- 新規 perf vendor 複製や新規 build tree の作成
- 新規 CMake target 追加や build 時間増幅を伴う実験環境の構築
- GS raster、hazard tracking、upload/CLUT hoist、primitive strip 化、texture cache locality、render submission worker、host GPU backend など source patch で挙動を変える実験
- 既存 candidate track の scratch vendor に対して perf 専用コードを混入させる変更

## クラッシュ側との関係

`diag83_fast_batch4_run` 完了まで current crash candidate loop を止めない。完了後に:

1. crash blocker 前進状況を評価する。
2. static batch candidate の runtime 有効性を評価する。
3. FPS 実測窓レポートが必要なら、低コストな既存 log 解析だけ先に行う。
4. その結果から FPS 修正の有力候補が特定できた場合のみ、実行候補とビルドコストを提示して許可を求める。

## 参考

- `docs/ai/reference/ps2-performance-baseline.md` §9・§10
- `docs/ai/tasks/2026-11-29-hokuto-research-shiteki.md`
